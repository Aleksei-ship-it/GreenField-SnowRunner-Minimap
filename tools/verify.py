#!/usr/bin/env python3
"""Static quality gate for the offline SnowRunner MiniMap.

Runs without MSVC: python tools/verify.py
Checks sources, build artifacts, the ready archive and the installer layout.
"""

from __future__ import annotations

import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
BUILD = ROOT / "build" / "dist"
PAYLOAD = ROOT / "dist" / "SnowRunnerMiniMap-1.0.0"
ARCHIVE = ROOT / "dist" / "SnowRunnerMiniMap-1.0.0.zip"

passed: list[str] = []
warnings: list[str] = []
errors: list[str] = []


def check(condition: bool, message: str) -> None:
    (passed if condition else errors).append(message)


# --- sources -----------------------------------------------------------------
expected_sources = [
    "launcher.cpp",
    "minimap_host.cpp",
    "MemoryScan.h",
    "MemoryScan.cpp",
    "OffsetScanner.h",
    "OffsetScanner.cpp",
    "TextureLoader.h",
    "TextureLoader.cpp",
    "sm_log.h",
]
for name in expected_sources:
    check((SRC / name).is_file() and (SRC / name).stat().st_size > 100,
          f"source present: {name}")

runtime_files = [SRC / name for name in expected_sources if (SRC / name).is_file()]
runtime_text = "\n".join(
    path.read_text(encoding="utf-8", errors="replace") for path in runtime_files
)

network_tokens = (
    "WinHttp", "URLDownloadToFile", "HttpClient", "curl_easy",
    "WSAStartup", "socket(", "InternetOpen", "maprunner.info", "cdn2.",
)
hits = [token for token in network_tokens if token in runtime_text]
check(not hits, f"no runtime network code (found: {hits})")

hook_tokens = ("SetWindowsHookEx", "global.ini", "dxgi.dll", "dinput8.dll")
hits = [token for token in hook_tokens if token in runtime_text]
check(not hits, f"no legacy DLL proxies or global input hooks (found: {hits})")

check("MH_CreateHook" in runtime_text and "MH_EnableHook" in runtime_text,
      "embedded overlay uses MinHook for DXGI hooks")
check("HookedPresent" in runtime_text and "HookedResizeBuffers" in runtime_text,
      "DXGI Present and ResizeBuffers are hooked in-process")
check("OMGetRenderTargets" in runtime_text and "OMSetRenderTargets" in runtime_text,
      "game render targets are saved and restored around the overlay")
check("NoMouseCursorChange" in runtime_text and "GetGlyphRangesCyrillic" in runtime_text,
      "overlay keeps game input and enables Cyrillic font glyphs")
check("kSessionName" in runtime_text and "kTruckSimNode" in runtime_text,
      "dynamic RAM layout constants used")
check("ReportSessionResult" in runtime_text and "ReportTruckResult" in runtime_text,
      "offset scanner reports discovery results")
check("MiniMapLauncher.exe" in runtime_text, "launcher artifact name referenced")
check("SnowLoader.asi" in runtime_text, "injected module name referenced")
launcher_source = (SRC / "launcher.cpp").read_text(encoding="utf-8", errors="replace")
check("ERROR_ELEVATION_REQUIRED" in launcher_source and "ShellExecuteW" in launcher_source,
      "launcher re-runs elevated when the game requires admin rights")
check("LOAD_WITH_ALTERED_SEARCH_PATH" in runtime_text,
      "imgui.dll is loaded from the mod's own runtime folder")
check("create_directories" in runtime_text, "runtime folder is created if missing")

launcher = (SRC / "launcher.cpp").read_text(encoding="utf-8", errors="replace")
check("CREATE_SUSPENDED" in launcher and "CreateRemoteThread" in launcher,
      "launcher injects before the game starts rendering")
for phrase in ("не найден", "Миникарта SnowRunner", "внедрить миникарту"):
    check(phrase in launcher, f"launcher has Russian message: {phrase!r}")

host = (SRC / "minimap_host.cpp").read_text(encoding="utf-8", errors="replace")
check("Truck acquired:" in host, "truck coordinates are logged once when acquired")
check("kWorldSpan = 2016.0f" in host,
      "map projection uses the real 2016-unit SnowRunner world span")
check("movementHeading = std::atan2f(dz, dx)" in host,
      "truck course is taken from actual movement, not a signed rotation vector")
check("g_Zoom = 1.0f" in host and "if (g_Zoom > 1.0f)" in host,
      "overlay shows the whole level by default and follows the truck when zoomed")
check("WS_EX_TOPMOST" not in host and "CreateWindowExW(WS_EX_TOPMOST" not in host,
      "no separate topmost minimap window is created")
check("Embedded DXGI overlay installed" in host,
      "overlay is integrated into the game's own frame")
scanner_source = (SRC / "OffsetScanner.cpp").read_text(encoding="utf-8", errors="replace")
check("SnowLoader\\\\offsets.cache" in scanner_source, "offset cache lives in the runtime folder")
check("THREAD_PRIORITY_LOWEST" in scanner_source, "RAM scanner runs at lowest priority")
check("Sleep(20000)" in host and "std::thread" in host,
      "RAM scanning is delayed until the game finishes loading")
for phrase in ("Ожидание загрузки уровня", "Грузовик не найден", "Уровень:",
               "Ё/~ — скрыть", "VK_OEM_3", "VK_F9", "Масштаб"):
    check(phrase in host, f"minimap UI has Russian text: {phrase!r}")
check("maps\\\\" in host and ".jpg" in host, "maps are loaded from local JPEG files")
check("ImGui::Image" in host and "DrawArrow" in host,
      "map and truck marker are both drawn")

cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8", errors="replace")
check("add_library(minimap_asi SHARED" in cmake, "CMake builds minimap_asi")
check("add_executable(minimap_launcher WIN32" in cmake, "CMake builds minimap_launcher")
check("windowscodecs" in cmake and "Psapi" in cmake, "WIC + RAM scanner libs linked")
check("minhook" in cmake, "MinHook is linked for the in-game overlay")
check("shell32" in cmake, "launcher links shell32 for elevation")
check("/DELAYLOAD:imgui.dll" in cmake, "imgui.dll is delay-loaded")

fetcher = (ROOT / "tools" / "fetch_maps.py").read_text(encoding="utf-8", errors="replace")
check("build-time" in fetcher, "map fetcher is documented as build-time only")
check("LEVELS" in fetcher and "thumbnail((2048, 2048)" in fetcher,
      "map fetcher knows all levels and downscales images")

# --- maps --------------------------------------------------------------------
assets = ROOT / "assets" / "SnowLoader" / "maps"
maps = sorted(assets.glob("*.jpg")) if assets.is_dir() else []
check(len(maps) == 56, f"56 offline map images in assets (found {len(maps)})")
valid_maps = [path for path in maps
              if path.stat().st_size > 100_000
              and path.read_bytes()[:3] == b"\xff\xd8\xff"]
check(len(valid_maps) == 56, f"all 56 maps are valid JPEGs (found {len(valid_maps)})")

# --- build artifacts ---------------------------------------------------------
for rel in ("Release/MiniMapLauncher.exe", "Release/SnowLoader.asi",
            "SnowLoader/imgui.dll", "SnowLoader/DejaVuSans.ttf"):
    path = BUILD / rel
    check(path.is_file() and path.stat().st_size > 10_000,
          f"built artifact: {rel} ({path.stat().st_size if path.is_file() else 0} bytes)")
check((BUILD / "Release" / "dxgi.dll").exists() is False, "no dxgi.dll produced")
check((BUILD / "Release" / "dinput8.dll").exists() is False, "no dinput8.dll produced")

# --- payload and installer ---------------------------------------------------
for rel in ("MiniMapLauncher.exe", "SnowLoader.asi", "SnowLoader/imgui.dll",
            "SnowLoader/DejaVuSans.ttf", "tools/install.ps1", "tools/install.bat",
            "tools/uninstall.ps1", "tools/uninstall.bat", "INSTALL.txt", "CREDITS.txt"):
    check((PAYLOAD / rel).is_file(), f"payload file: {rel}")

payload_maps = sorted((PAYLOAD / "SnowLoader" / "maps").glob("*.jpg"))
check(len(payload_maps) == 56, f"payload contains 56 maps (found {len(payload_maps)})")

installer = (ROOT / "tools" / "install.ps1").read_text(encoding="utf-8", errors="replace")
uninstaller = (ROOT / "tools" / "uninstall.ps1").read_text(encoding="utf-8", errors="replace")
check("GreenField\\SnowRunnerMiniMap" in installer, "installer uses its own state folder")
check("GreenField\\SnowRunnerMiniMap" in uninstaller, "uninstaller uses the same state folder")
check("MiniMapLauncher.exe" in installer, "installer deploys the launcher")
check("SnowLoader\\maps" in installer, "installer deploys map images")
check("Backups" in installer and "Copy-Item -LiteralPath $backup" in installer,
      "installer keeps a backup of overwritten files")
check("Restore-PreviousInstall" in installer, "installer cleans a previous install")
check("SnowLoader\\maps" in uninstaller, "uninstaller removes map images")
check("restored" in uninstaller, "uninstaller restores backups")
check("legacy__" in installer and "dxgi.dll" in installer and "dinput8.dll" in installer,
      "installer quarantines old DLL proxies")
check("Legacy" in installer, "install state records quarantined legacy files")
check("dinput8.dll" not in [
    path.name for path in PAYLOAD.rglob("*") if path.is_file()],
      "archive payload ships no dinput8.dll")

docs = (ROOT / "INSTALL.md").read_text(encoding="utf-8", errors="replace")
for phrase in ("Миникарта SnowRunner", "MiniMapLauncher.exe", "Backtick",
               "F9", "UAC", "удаление", "бэкап", "legacy__", "uninstall.bat"):
    check(phrase in docs, f"Russian manual covers: {phrase!r}")
check((ROOT / "CREDITS.txt").is_file(), "attribution file present")

# --- ready archive -----------------------------------------------------------
if ARCHIVE.is_file():
    passed.append(f"ready archive present ({ARCHIVE.stat().st_size} bytes)")
    with zipfile.ZipFile(ARCHIVE) as archive:
        names = set(archive.namelist())
        for rel in ("MiniMapLauncher.exe", "SnowLoader.asi", "SnowLoader/imgui.dll",
                    "SnowLoader/DejaVuSans.ttf", "INSTALL.txt", "CREDITS.txt",
                    "tools/install.bat", "tools/uninstall.bat"):
            check(rel in names, f"archive contains {rel}")
        archived_maps = [name for name in names if name.startswith("SnowLoader/maps/")]
        check(len(archived_maps) == 56,
              f"archive contains 56 maps (found {len(archived_maps)})")
        check("dxgi.dll" not in names and "dinput8.dll" not in names,
              "archive has no DLL proxies")
else:
    warnings.append("ready archive not built yet")

for message in passed:
    print(f"  OK   {message}")
for message in warnings:
    print(f"  WARN {message}")
for message in errors:
    print(f"  ERR  {message}")

print(f"\n{len(passed)} passed, {len(warnings)} warnings, {len(errors)} failed")
sys.exit(1 if errors else 0)
