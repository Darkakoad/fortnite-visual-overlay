#include <Windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <string>

#include "app_controller.hpp"

namespace {

fn_overlay::AppOptions ParseCommandLine(int argc, wchar_t** argv) {
  fn_overlay::AppOptions opts;
  for (int i = 1; i < argc; ++i) {
    const std::wstring arg = argv[i];
    if (arg == L"--demo") {
      opts.demoMode = true;
    } else if (arg == L"--no-tray") {
      opts.enableTray = false;
    } else if (arg == L"--target-process" && i + 1 < argc) {
      opts.targetSpec.processName = argv[++i];
    } else if (arg == L"--target-title" && i + 1 < argc) {
      opts.targetSpec.optionalTitleFilter = argv[++i];
      if (opts.targetSpec.processName == L"FortniteClient-Win64-Shipping.exe") {
        opts.targetSpec.processName.clear();
      }
    }
  }
  return opts;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
  // Enable Per-Monitor V2 DPI awareness before creating any windows
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  fn_overlay::AppOptions options = ParseCommandLine(argc, argv);
  if (argv) {
    LocalFree(argv);
  }

  HANDLE singleInstanceMutex = nullptr;
  if (!options.demoMode) {
    singleInstanceMutex = CreateMutexW(nullptr, TRUE, L"Local\\FortniteVisualOverlay_Instance_v1");
    if (singleInstanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
      CloseHandle(singleInstanceMutex);
      return 0;
    }
  }

  const HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  fn_overlay::AppController controller;
  int exitCode = 0;
  if (controller.Initialize(hInstance, options)) {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    exitCode = static_cast<int>(msg.wParam);
  } else {
    MessageBoxW(
        nullptr,
        L"Failed to initialize Fortnite Visual Overlay (ensure Microsoft Edge WebView2 Runtime is installed).",
        L"Fortnite Visual Overlay",
        MB_OK | MB_ICONERROR);
    exitCode = 1;
  }

  controller.Shutdown();
  if (SUCCEEDED(hrCom)) {
    CoUninitialize();
  }
  if (singleInstanceMutex) {
    CloseHandle(singleInstanceMutex);
  }
  return exitCode;
}
