#include <Windows.h>
#include <shellapi.h>

#include <filesystem>
#include <string>

namespace
{
    // Source literals are stored as UTF-8 bytes; convert them explicitly so the
    // Russian messages render identically on any Windows locale.
    std::wstring FromUtf8(const char* text)
    {
        const int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
        if (length <= 0) return {};
        std::wstring result(static_cast<size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), length);
        result.resize(static_cast<size_t>(length) - 1);
        return result;
    }

    std::wstring GetLauncherPath()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        return std::wstring(path);
    }

    std::wstring GetLauncherDirectory(const std::wstring& launcherPath)
    {
        const size_t sep = launcherPath.find_last_of(L"\\/");
        return sep == std::wstring::npos ? L"." : launcherPath.substr(0, sep);
    }

    std::wstring FindGameExe(const std::wstring& launcherDir)
    {
        const std::wstring local = launcherDir + L"\\SnowRunner.exe";
        if (std::filesystem::exists(local)) return local;

        const wchar_t* candidates[] = {
            L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\SnowRunner\\Sources\\Bin\\SnowRunner.exe",
            L"C:\\Program Files\\Steam\\steamapps\\common\\SnowRunner\\Sources\\Bin\\SnowRunner.exe",
            L"C:\\Program Files\\Epic Games\\SnowRunner\\en_us\\Sources\\Bin\\SnowRunner.exe",
            L"C:\\Program Files (x86)\\Epic Games\\SnowRunner\\en_us\\Sources\\Bin\\SnowRunner.exe",
        };
        for (const wchar_t* candidate : candidates)
        {
            if (std::filesystem::exists(candidate)) return candidate;
        }
        return {};
    }

    void ShowError(const std::wstring& message)
    {
        MessageBoxW(nullptr, message.c_str(), FromUtf8("Миникарта SnowRunner").c_str(), MB_OK | MB_ICONERROR);
    }
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR commandLine, int)
{
    const std::wstring launcherPath = GetLauncherPath();
    const std::wstring launcherDir = GetLauncherDirectory(launcherPath);
    std::wstring exePath;
    if (commandLine && commandLine[0] != L'\0')
    {
        std::wstring argument(commandLine);
        if (argument.front() == L'"' && argument.back() == L'"')
        {
            argument = argument.substr(1, argument.size() - 2);
        }
        exePath = argument;
    }
    if (exePath.empty())
    {
        exePath = FindGameExe(launcherDir);
    }
    if (exePath.empty())
    {
        ShowError(FromUtf8("SnowRunner.exe не найден. Положите MiniMapLauncher.exe в папку с SnowRunner.exe или сначала запустите игру обычным способом.").c_str());
        return 1;
    }

    std::wstring dllPath = launcherDir + L"\\SnowLoader.asi";
    wchar_t fullDll[MAX_PATH]{};
    if (!GetFullPathNameW(dllPath.c_str(), MAX_PATH, fullDll, nullptr))
    {
        ShowError(FromUtf8("Не удалось определить путь к SnowLoader.asi.").c_str());
        return 1;
    }
    dllPath = fullDll;

    if (!std::filesystem::exists(dllPath))
    {
        ShowError(FromUtf8("Рядом с лаунчером нет SnowLoader.asi. Распакуйте архив целиком.").c_str());
        return 1;
    }

    if (!std::filesystem::exists(exePath))
    {
        ShowError(FromUtf8("Не найден исполняемый файл игры: ").c_str() + exePath);
        return 1;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring command = L"\"" + exePath + L"\"";

    if (!CreateProcessW(exePath.c_str(), command.data(), nullptr, nullptr, FALSE,
                       CREATE_SUSPENDED, nullptr, nullptr, &si, &pi))
    {
        const DWORD error = GetLastError();
        if (error == ERROR_ELEVATION_REQUIRED)
        {
            // Repacks often mark SnowRunner.exe as requiring admin rights.
            // Restart ourselves elevated and let that instance do the work.
            std::wstring params = L"\"" + launcherPath + L"\"";
            if (commandLine && commandLine[0] != L'\0')
            {
                params += L" ";
                params += commandLine;
            }
            const HINSTANCE result = ShellExecuteW(nullptr, L"runas", launcherPath.c_str(),
                                              params.c_str(), launcherDir.c_str(), SW_SHOWNORMAL);
            if (reinterpret_cast<INT_PTR>(result) > 32) return 0;

            ShowError(FromUtf8("Нужны права администратора, но запрос не прошёл (код ").c_str() +
                      std::to_wstring(reinterpret_cast<INT_PTR>(result)) + L").");
            return 1;
        }
        ShowError(FromUtf8("Не удалось запустить SnowRunner.exe (код ошибки ").c_str() +
                  std::to_wstring(error) + L").");
        return 1;
    }

    // Let the game initialize its own runtime before we load the minimap host.
    // The host does not hook or modify the game's rendering at all.
    Sleep(1500);
    ResumeThread(pi.hThread);

    const HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    const LPTHREAD_START_ROUTINE loadLibraryW =
        reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(kernel32, "LoadLibraryW"));
    if (!loadLibraryW)
    {
        ShowError(FromUtf8("Не удалось получить адрес LoadLibraryW.").c_str());
        TerminateProcess(pi.hProcess, 1);
        return 1;
    }

    const SIZE_T pathBytes = (dllPath.size() + 1) * sizeof(wchar_t);
    LPVOID remotePath = VirtualAllocEx(pi.hProcess, nullptr, pathBytes,
                                       MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remotePath || !WriteProcessMemory(pi.hProcess, remotePath,
                                           dllPath.c_str(), pathBytes, nullptr))
    {
        ShowError(FromUtf8("Не удалось записать путь DLL в процесс игры (код ошибки ").c_str() + std::to_wstring(GetLastError()) + L").");
        TerminateProcess(pi.hProcess, 1);
        return 1;
    }

    const HANDLE injection = CreateRemoteThread(pi.hProcess, nullptr, 0,
        loadLibraryW, remotePath, 0, nullptr);
    if (!injection)
    {
        ShowError(FromUtf8("Не удалось внедрить миникарту (код ошибки ").c_str() + std::to_wstring(GetLastError()) + L").");
        VirtualFreeEx(pi.hProcess, remotePath, 0, MEM_RELEASE);
        TerminateProcess(pi.hProcess, 1);
        return 1;
    }

    WaitForSingleObject(injection, INFINITE);
    CloseHandle(injection);
    VirtualFreeEx(pi.hProcess, remotePath, 0, MEM_RELEASE);

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
