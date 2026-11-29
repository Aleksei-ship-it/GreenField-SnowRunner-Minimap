#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <MinHook.h>
#include <d3d11.h>
#include <dxgi.h>

#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
#include <imgui_impl_dx11.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#include <core/logger.h>

#include "MemoryScan.h"
#include "OffsetScanner.h"
#include "TextureLoader.h"

namespace
{
    using snowmap::game::scan::SafeRead;
    using snowmap::render::LoadedTexture;

    constexpr float kPi = 3.14159265358979323846f;

    // level_*.pak -> [scene]/data_for_ssl.bin stores the map bounds as
    // 2016.0 x 2016.0 with origin at -1008.0, and the native map texture is
    // 4032 px, i.e. exactly 2 pixels per world unit.  The bundled JPEGs are
    // downscaled from that native texture and still cover 2016 world units.
    constexpr float kWorldSpan = 2016.0f;

    ID3D11Device*            g_Device   = nullptr;
    ID3D11DeviceContext*     g_Context  = nullptr;
    IDXGISwapChain*          g_SwapChain = nullptr;
    ID3D11RenderTargetView*  g_Rtv      = nullptr;
    HWND                     g_GameWindow = nullptr;
    HMODULE                  g_ImguiModule = nullptr;
    std::string              g_RuntimeDir;

    std::atomic<bool>        g_Running{ true };
    std::atomic<bool>        g_Visible{ true };
    bool                     g_ImGuiReady = false;
    float                    g_Zoom = 1.0f;

    LoadedTexture            g_MapTexture;
    std::string              g_LevelId;
    std::string              g_MapError;

    std::mutex               g_StateMutex;
    float                    g_Pos[3] = { 0.f, 0.f, 0.f };
    float                    g_Heading = 0.f;
    bool                     g_TruckValid = false;
    bool                     g_OffsetsReady = false;

    using PresentFn = HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
    using ResizeFn  = HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);

    PresentFn g_OrigPresent = nullptr;
    ResizeFn  g_OrigResize  = nullptr;

    float WrapAngle(float angle)
    {
        while (angle > kPi) angle -= 2.0f * kPi;
        while (angle < -kPi) angle += 2.0f * kPi;
        return angle;
    }

    void DrawOverlay();

    void CreateRenderTarget(IDXGISwapChain* swap)
    {
        if (!g_Device || !swap) return;
        if (g_Rtv) { g_Rtv->Release(); g_Rtv = nullptr; }

        ID3D11Texture2D* backBuffer = nullptr;
        if (FAILED(swap->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) return;
        g_Device->CreateRenderTargetView(backBuffer, nullptr, &g_Rtv);
        backBuffer->Release();
    }

    // The DX11 backend restores most pipeline state itself, but it deliberately
    // clears HS/DS/CS.  Save and restore those explicitly so the game never sees
    // our overlay's shaders on the next draw call.
    void RenderDrawData()
    {
        ID3D11GeometryShader* gs = nullptr;
        ID3D11HullShader*     hs = nullptr;
        ID3D11DomainShader*   ds = nullptr;
        ID3D11ComputeShader*  cs = nullptr;
        ID3D11ClassInstance*  gsi[256]{};
        ID3D11ClassInstance*  hsi[256]{};
        ID3D11ClassInstance*  dsi[256]{};
        ID3D11ClassInstance*  csi[256]{};
        UINT gsCount = 256, hsCount = 256, dsCount = 256, csCount = 256;

        g_Context->GSGetShader(&gs, gsi, &gsCount);
        g_Context->HSGetShader(&hs, hsi, &hsCount);
        g_Context->DSGetShader(&ds, dsi, &dsCount);
        g_Context->CSGetShader(&cs, csi, &csCount);

        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_Context->GSSetShader(gs, gsi, gsCount);
        g_Context->HSSetShader(hs, hsi, hsCount);
        g_Context->DSSetShader(ds, dsi, dsCount);
        g_Context->CSSetShader(cs, csi, csCount);

        if (gs) gs->Release();
        if (hs) hs->Release();
        if (ds) ds->Release();
        if (cs) cs->Release();
    }

    bool EnsureImGui(IDXGISwapChain* swap)
    {
        if (g_ImGuiReady) return true;
        if (!swap) return false;

        ID3D11Device* device = nullptr;
        if (FAILED(swap->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&device))) || !device)
            return false;

        device->GetImmediateContext(&g_Context);
        if (!g_Context)
        {
            device->Release();
            return false;
        }

        g_Device = device;
        g_SwapChain = swap;

        DXGI_SWAP_CHAIN_DESC desc{};
        if (SUCCEEDED(swap->GetDesc(&desc))) g_GameWindow = desc.OutputWindow;

        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

        const std::string fontPath = g_RuntimeDir + "\\DejaVuSans.ttf";
        io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f, nullptr,
                                     io.Fonts->GetGlyphRangesCyrillic());
        io.Fonts->Build();

        if (!ImGui_ImplDX11_Init(g_Device, g_Context))
        {
            ImGui::DestroyContext();
            g_Device->Release(); g_Device = nullptr;
            g_Context->Release(); g_Context = nullptr;
            return false;
        }
        ImGui_ImplDX11_CreateDeviceObjects();
        g_ImGuiReady = true;

        CreateRenderTarget(swap);
        Logger::Info("Embedded overlay ready: device={} ctx={} hwnd={}",
                     static_cast<void*>(g_Device), static_cast<void*>(g_Context),
                     static_cast<void*>(g_GameWindow));
        return true;
    }

    void RenderOverlayFrame(IDXGISwapChain* swap)
    {
        if (!g_Context || !swap) return;

        ID3D11Texture2D* backBuffer = nullptr;
        if (FAILED(swap->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) || !backBuffer) return;

        D3D11_TEXTURE2D_DESC backDesc{};
        backBuffer->GetDesc(&backDesc);
        const float width = static_cast<float>(backDesc.Width);
        const float height = static_cast<float>(backDesc.Height);
        backBuffer->Release();

        if (width <= 1.0f || height <= 1.0f) return;
        if (!g_Rtv) CreateRenderTarget(swap);
        if (!g_Rtv) return;

        ID3D11RenderTargetView* oldTargets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
        ID3D11DepthStencilView* oldDepth = nullptr;
        g_Context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldTargets, &oldDepth);

        D3D11_VIEWPORT oldViewport{};
        UINT oldViewportCount = 1;
        g_Context->RSGetViewports(&oldViewportCount, &oldViewport);

        g_Context->OMSetRenderTargets(1, &g_Rtv, nullptr);
        D3D11_VIEWPORT viewport{ 0.0f, 0.0f, width, height, 0.0f, 1.0f };
        g_Context->RSSetViewports(1, &viewport);

        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(width, height);
        io.DeltaTime = 1.0f / 60.0f;

        ImGui_ImplDX11_NewFrame();
        ImGui::NewFrame();
        DrawOverlay();
        ImGui::Render();
        RenderDrawData();

        g_Context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldTargets, oldDepth);
        g_Context->RSSetViewports(oldViewportCount, &oldViewport);

        for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
        {
            if (oldTargets[i]) oldTargets[i]->Release();
        }
        if (oldDepth) oldDepth->Release();
    }

    HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* swap, UINT syncInterval, UINT flags)
    {
        if (g_Running.load(std::memory_order_acquire))
        {
            if (EnsureImGui(swap) && g_Visible.load(std::memory_order_acquire))
                RenderOverlayFrame(swap);
        }
        return g_OrigPresent(swap, syncInterval, flags);
    }

    HRESULT STDMETHODCALLTYPE HookedResizeBuffers(IDXGISwapChain* swap, UINT count,
                                                  UINT width, UINT height,
                                                  DXGI_FORMAT format, UINT flags)
    {
        if (g_Rtv) { g_Rtv->Release(); g_Rtv = nullptr; }
        return g_OrigResize(swap, count, width, height, format, flags);
    }

    bool ProbeVTable(void** outPresent, void** outResize)
    {
        WNDCLASSEXW wc{ sizeof(wc) };
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"SnowRunnerMiniMapProbe";
        RegisterClassExW(&wc);

        HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW,
                                    0, 0, 1, 1, nullptr, nullptr, wc.hInstance, nullptr);
        if (!hwnd)
        {
            UnregisterClassW(wc.lpszClassName, wc.hInstance);
            return false;
        }

        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferCount = 1;
        desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.OutputWindow = hwnd;
        desc.SampleDesc.Count = 1;
        desc.Windowed = TRUE;
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        IDXGISwapChain* swap = nullptr;

        HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            &level, 1, D3D11_SDK_VERSION, &desc, &swap, &device, nullptr, &context);
        if (FAILED(hr))
        {
            hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                &level, 1, D3D11_SDK_VERSION, &desc, &swap, &device, nullptr, &context);
        }

        bool ok = false;
        if (SUCCEEDED(hr) && swap)
        {
            void** vtable = *reinterpret_cast<void***>(swap);
            *outPresent = vtable[8];   // IDXGISwapChain::Present
            *outResize  = vtable[13];  // IDXGISwapChain::ResizeBuffers
            ok = true;
        }
        else
        {
            Logger::Error("Probe swap chain failed (0x{:X})", static_cast<unsigned long>(hr));
        }

        if (swap) swap->Release();
        if (context) context->Release();
        if (device) device->Release();
        DestroyWindow(hwnd);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return ok;
    }

    bool InstallOverlayHooks()
    {
        const MH_STATUS status = MH_Initialize();
        if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED)
        {
            Logger::Error("MH_Initialize failed: {}", static_cast<int>(status));
            return false;
        }

        void* present = nullptr;
        void* resize = nullptr;
        if (!ProbeVTable(&present, &resize)) return false;

        if (MH_CreateHook(present, reinterpret_cast<LPVOID>(&HookedPresent),
                          reinterpret_cast<LPVOID*>(&g_OrigPresent)) != MH_OK)
        {
            Logger::Error("MH_CreateHook(Present) failed");
            return false;
        }
        if (MH_CreateHook(resize, reinterpret_cast<LPVOID>(&HookedResizeBuffers),
                          reinterpret_cast<LPVOID*>(&g_OrigResize)) != MH_OK)
        {
            Logger::Error("MH_CreateHook(ResizeBuffers) failed");
            return false;
        }
        if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK)
        {
            Logger::Error("MH_EnableHook failed");
            return false;
        }

        Logger::Info("Embedded DXGI overlay installed (Present={}, Resize={})",
                     present, resize);
        return true;
    }

    bool ReadLevelId(uintptr_t session, char* out, size_t cap)
    {
        uint32_t length = 0;
        if (!SafeRead(session + snowmap::game::layout::kSessionNameLength, &length, sizeof(length))) return false;
        if (length < 6 || static_cast<size_t>(length) + 1 > cap) return false;

        if (length <= snowmap::game::layout::kMaxInlineNameLength)
        {
            if (!SafeRead(session + snowmap::game::layout::kSessionName, out, length + 1)) return false;
        }
        else
        {
            uintptr_t heap = 0;
            if (!SafeRead(session + snowmap::game::layout::kSessionName, &heap, sizeof(heap)) || !heap) return false;
            if (!SafeRead(heap, out, length + 1)) return false;
        }

        out[cap - 1] = '\0';
        return out[length] == '\0' && std::strncmp(out, "level_", 6) == 0;
    }

    void PollLevel()
    {
        const uintptr_t global = snowmap::game::OffsetScanner::SessionGlobal();
        if (!global) return;

        uintptr_t session = 0;
        if (!SafeRead(global, &session, sizeof(session)) || !session)
        {
            snowmap::game::OffsetScanner::ReportSessionResult(false);
            return;
        }

        char levelId[64] = {};
        if (!ReadLevelId(session, levelId, sizeof(levelId)))
        {
            snowmap::game::OffsetScanner::ReportSessionResult(false);
            return;
        }
        snowmap::game::OffsetScanner::ReportSessionResult(true);

        std::string activeLevel;
        bool textureValid = false;
        {
            std::lock_guard<std::mutex> lock(g_StateMutex);
            activeLevel = g_LevelId;
            textureValid = g_MapTexture.Valid();
        }

        const bool levelChanged = (activeLevel != levelId);
        if (levelChanged)
        {
            std::lock_guard<std::mutex> lock(g_StateMutex);
            g_LevelId = levelId;
            g_MapTexture.Release();
            g_MapError.clear();
        }
        else if (textureValid)
        {
            return;
        }

        // Retry every two seconds while a map is missing; the D3D device may
        // still be unavailable during the first frames of the game.
        static unsigned int attempts = 0;
        if (!levelChanged && ++attempts % 40 != 0) return;

        if (!g_Device) return;

        const std::string path = g_RuntimeDir + "\\maps\\" + levelId + ".jpg";
        LoadedTexture texture = snowmap::render::LoadImageFromDisk(g_Device, path, true);
        {
            std::lock_guard<std::mutex> lock(g_StateMutex);
            if (g_LevelId != levelId)
            {
                texture.Release();
                return;
            }
            g_MapTexture.Release();
            g_MapTexture = texture;
            if (!g_MapTexture.Valid())
            {
                g_MapError = std::string("Карта для уровня ") + levelId +
                             " не найдена (maps\\" + levelId + ".jpg)";
                Logger::Warning("Map not found: {}", path);
            }
            else
            {
                g_MapError.clear();
                Logger::Info("Map loaded: {} ({}x{})", levelId,
                             g_MapTexture.width, g_MapTexture.height);
            }
        }
    }

    void PollTruck()
    {
        const uintptr_t global = snowmap::game::OffsetScanner::TruckControlGlobal();
        if (!global) return;

        uintptr_t truckControl = 0;
        if (!SafeRead(global, &truckControl, sizeof(truckControl)) || !truckControl)
        {
            snowmap::game::OffsetScanner::ReportTruckResult(false, !g_LevelId.empty());
            return;
        }

        uintptr_t simNode = 0;
        if (!SafeRead(truckControl + snowmap::game::layout::kTruckSimNode, &simNode, sizeof(simNode)) || !simNode) return;

        uintptr_t middle = 0;
        if (!SafeRead(simNode + snowmap::game::layout::kSimNodeChild, &middle, sizeof(middle)) || !middle) return;

        uintptr_t body = 0;
        if (!SafeRead(middle + snowmap::game::layout::kChildChassisBody, &body, sizeof(body)) || !body) return;

        float right[3] = {};
        float position[3] = {};
        if (!SafeRead(body + snowmap::game::layout::kBodyRightVector, right, sizeof(right))) return;
        if (!SafeRead(body + snowmap::game::layout::kBodyWorldPosition, position, sizeof(position))) return;
        if (!std::isfinite(position[0]) || !std::isfinite(position[2])) return;

        snowmap::game::OffsetScanner::ReportTruckResult(true, true);

        // The rotation field can be a left vector in some game builds.  Derive
        // the displayed course from actual movement instead, so the arrow can
        // never point backwards while the truck is driving.
        static float lastX = 0.0f, lastZ = 0.0f;
        static bool hasLast = false;
        static bool logged = false;

        const float dx = position[0] - lastX;
        const float dz = position[2] - lastZ;
        const float distanceSq = dx * dx + dz * dz;

        float heading = g_Heading;
        if (hasLast && distanceSq > 0.0025f && distanceSq < 10000.0f)
        {
            const float movementHeading = std::atan2f(dz, dx);
            heading = WrapAngle(heading + WrapAngle(movementHeading - heading) * 0.35f);
        }
        else if (!g_TruckValid)
        {
            heading = std::atan2f(right[2], right[0]) + kPi * 0.5f;
        }
        else if (distanceSq >= 10000.0f)
        {
            hasLast = false;
        }

        lastX = position[0];
        lastZ = position[2];
        hasLast = true;

        {
            std::lock_guard<std::mutex> lock(g_StateMutex);
            g_Pos[0] = position[0];
            g_Pos[1] = position[1];
            g_Pos[2] = position[2];
            g_Heading = heading;
            g_TruckValid = true;
        }

        if (!logged)
        {
            logged = true;
            char truckMessage[160] = {};
            std::snprintf(truckMessage, sizeof(truckMessage),
                          "Truck acquired: X=%.1f Z=%.1f course=%.0f deg",
                          position[0], position[2], heading * 180.0f / kPi);
            Logger::Info(std::string(truckMessage));
        }
    }

    void PollInput()
    {
        static bool toggleHeld = false;
        static bool plusHeld = false;
        static bool minusHeld = false;

        const bool togglePressed =
            (GetAsyncKeyState(VK_OEM_3) & 0x8000) != 0 ||
            (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
        if (togglePressed && !toggleHeld) g_Visible = !g_Visible;
        toggleHeld = togglePressed;

        const bool plusPressed =
            (GetAsyncKeyState(VK_OEM_PLUS) & 0x8000) != 0 ||
            (GetAsyncKeyState(VK_ADD) & 0x8000) != 0;
        if (plusPressed && !plusHeld) g_Zoom = std::min(g_Zoom + 0.2f, 12.0f);
        plusHeld = plusPressed;

        const bool minusPressed =
            (GetAsyncKeyState(VK_OEM_MINUS) & 0x8000) != 0 ||
            (GetAsyncKeyState(VK_SUBTRACT) & 0x8000) != 0;
        if (minusPressed && !minusHeld) g_Zoom = std::max(g_Zoom - 0.2f, 1.0f);
        minusHeld = minusPressed;
    }

    void DrawArrow(ImDrawList* drawList, const ImVec2& center, float heading, float size)
    {
        // Screen up is world +Z and screen right is world +X, so the screen
        // rotation for a world angle h is -h.
        const float a = -heading;
        const ImVec2 forward(std::cos(a) * size, std::sin(a) * size);
        const ImVec2 side(-forward.y * 0.55f, forward.x * 0.55f);

        const ImVec2 tip = center + forward * 1.15f;
        const ImVec2 back = center - forward * 0.7f;
        const ImVec2 left = back + side;
        const ImVec2 right = back - side;

        drawList->AddTriangleFilled(tip, left, right, IM_COL32(255, 72, 48, 255));
        drawList->AddTriangle(tip, left, right, IM_COL32(20, 20, 20, 255), 2.0f);
        drawList->AddCircleFilled(center, 3.0f, IM_COL32(255, 255, 255, 255));
    }

    void DrawOverlay()
    {
        std::lock_guard<std::mutex> lock(g_StateMutex);

        const ImVec2 overlaySize(420.0f, 420.0f);
        ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(overlaySize, ImGuiCond_Always);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("##MiniMap", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoInputs);

        const ImVec2 content = ImGui::GetContentRegionAvail();
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImVec2 origin = ImGui::GetCursorScreenPos();

        if (g_MapTexture.Valid())
        {
            float u = 0.5f;
            float v = 0.5f;
            if (g_TruckValid)
            {
                u = g_Pos[0] / kWorldSpan + 0.5f;
                v = 0.5f - g_Pos[2] / kWorldSpan;
            }

            ImVec2 uv0(0.0f, 0.0f);
            ImVec2 uv1(1.0f, 1.0f);
            if (g_Zoom > 1.0f)
            {
                // Zoomed in: follow the truck, keeping it in the centre.
                const float halfUv = 0.5f / g_Zoom;
                uv0 = ImVec2(std::clamp(u - halfUv, 0.0f, 1.0f),
                             std::clamp(v - halfUv, 0.0f, 1.0f));
                uv1 = ImVec2(std::clamp(u + halfUv, 0.0f, 1.0f),
                             std::clamp(v + halfUv, 0.0f, 1.0f));
            }

            ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(g_MapTexture.srv)),
                         content, uv0, uv1);

            if (g_TruckValid)
            {
                const float spanU = std::max(uv1.x - uv0.x, 0.0001f);
                const float spanV = std::max(uv1.y - uv0.y, 0.0001f);
                const float markerX = (u - uv0.x) / spanU;
                const float markerY = (v - uv0.y) / spanV;
                DrawArrow(drawList,
                    ImVec2(origin.x + markerX * content.x, origin.y + markerY * content.y),
                    g_Heading, 16.0f);
            }
        }
        else
        {
            drawList->AddRectFilled(origin, origin + content, IM_COL32(24, 26, 30, 230));
            const char* text = g_MapError.empty()
                ? "Ожидание загрузки уровня..."
                : g_MapError.c_str();
            const ImVec2 size = ImGui::CalcTextSize(text);
            drawList->AddText(ImVec2(origin.x + (content.x - size.x) * 0.5f,
                                     origin.y + (content.y - size.y) * 0.5f),
                              IM_COL32(220, 220, 220, 255), text);
        }

        const float stripHeight = 46.0f;
        const ImVec2 strip0(origin.x, origin.y + content.y - stripHeight);
        const ImVec2 strip1(origin.x + content.x, origin.y + content.y);
        drawList->AddRectFilled(strip0, strip1, IM_COL32(12, 14, 18, 210));

        const std::string levelLine = "Уровень: " + (g_LevelId.empty() ? "меню" : g_LevelId);
        char infoLine[160] = {};
        if (g_TruckValid)
        {
            std::snprintf(infoLine, sizeof(infoLine),
                          "X %.1f  Z %.1f  |  Масштаб %.1f  |  Ё/~ — скрыть",
                          g_Pos[0], g_Pos[2], g_Zoom);
        }
        else
        {
            std::snprintf(infoLine, sizeof(infoLine),
                          "Грузовик не найден  |  Масштаб %.1f  |  Ё/~ — скрыть", g_Zoom);
        }
        drawList->AddText(ImVec2(strip0.x + 8.0f, strip0.y + 5.0f),
                          IM_COL32(235, 235, 235, 255), levelLine.c_str());
        drawList->AddText(ImVec2(strip0.x + 8.0f, strip0.y + 25.0f),
                          IM_COL32(210, 215, 220, 255), infoLine);

        ImGui::End();
        ImGui::PopStyleVar();
    }

    void Shutdown()
    {
        MH_DisableHook(MH_ALL_HOOKS);
        MH_Uninitialize();

        snowmap::game::OffsetScanner::Shutdown();
        {
            std::lock_guard<std::mutex> lock(g_StateMutex);
            g_MapTexture.Release();
        }
        if (g_ImGuiReady)
        {
            ImGui_ImplDX11_Shutdown();
            ImGui::DestroyContext();
            g_ImGuiReady = false;
        }
        if (g_Rtv) { g_Rtv->Release(); g_Rtv = nullptr; }
        if (g_Context) { g_Context->Release(); g_Context = nullptr; }
        if (g_Device) { g_Device->Release(); g_Device = nullptr; }
        Logger::Info("MiniMap host stopped");
        Logger::Shutdown();
    }

    DWORD WINAPI WorkerThread(LPVOID)
    {
        InstallOverlayHooks();

        // Let the game finish loading its level before touching process memory.
        std::thread([] {
            Sleep(20000);
            snowmap::game::OffsetScanner::Start();
        }).detach();

        Logger::Info("MiniMap ready (embedded in game frame)");

        while (g_Running.load(std::memory_order_acquire))
        {
            PollLevel();
            PollTruck();
            PollInput();

            {
                std::lock_guard<std::mutex> lock(g_StateMutex);
                g_OffsetsReady = snowmap::game::OffsetScanner::Current().Complete();
            }
            Sleep(50);
        }

        Shutdown();
        return 0;
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(module);

        char dllPath[MAX_PATH] = {};
        GetModuleFileNameA(module, dllPath, MAX_PATH);
        std::string fullPath(dllPath);
        const size_t sep = fullPath.find_last_of("\\/");
        const std::string dllDir = (sep != std::string::npos) ? fullPath.substr(0, sep) : ".";
        g_RuntimeDir = dllDir + "\\SnowLoader";

        std::error_code ec;
        std::filesystem::create_directories(g_RuntimeDir, ec);

        SetDllDirectoryA(g_RuntimeDir.c_str());
        const std::string imguiPath = g_RuntimeDir + "\\imgui.dll";
        g_ImguiModule = LoadLibraryExA(imguiPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!g_ImguiModule)
        {
            Logger::Initialize(g_RuntimeDir + "\\SnowLoader.log");
            Logger::Error("Failed to load imgui.dll ({})", GetLastError());
            return FALSE;
        }

        Logger::Initialize(g_RuntimeDir + "\\SnowLoader.log");
        Logger::Info("=== Offline MiniMap Host v1.1 ===");
        Logger::Info("Runtime: {}", g_RuntimeDir);

        const HANDLE thread = CreateThread(nullptr, 0, &WorkerThread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        g_Running.store(false, std::memory_order_release);
    }

    return TRUE;
}
