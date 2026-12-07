#include "app_controller.hpp"

#include <ShlObj.h>
#include <cstdio>

namespace fn_overlay {

AppController::~AppController() {
  Shutdown();
}

std::wstring AppController::ResolveUserDataFolder() const {
  PWSTR rawPath = nullptr;
  std::wstring folder;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &rawPath)) && rawPath) {
    folder = rawPath;
    CoTaskMemFree(rawPath);
    folder += L"\\FortniteVisualOverlay";
    CreateDirectoryW(folder.c_str(), nullptr);
    folder += L"\\WebView2";
    CreateDirectoryW(folder.c_str(), nullptr);
  }
  return folder;
}

bool AppController::Initialize(HINSTANCE hInstance, const AppOptions& options) {
  options_ = options;

  if (options_.demoMode) {
    if (!demo_.Create(hInstance)) {
      return false;
    }
    options_.targetSpec.explicitHwnd = demo_.Hwnd();
    options_.targetSpec.processName.clear();
  }

  const bool created = overlay_.Create(
      hInstance,
      options_.enableTray,
      [this](UINT msg, WPARAM wParam, LPARAM lParam) {
        webview_.SendMouseMessage(msg, wParam, lParam);
      },
      [this](int hotkeyId) { OnHotkey(hotkeyId); },
      [this](UINT_PTR timerId) { OnTimer(timerId); },
      [this]() -> HCURSOR { return webview_.CurrentCursor(); },
      [this](UINT cmdId) {
        if (cmdId == OverlayWindow::kTrayExitCmd) {
          PostQuitMessage(0);
        }
      },
      [this]() { webview_.FocusWebView(); });

  if (!created) {
    return false;
  }

  hotkeys_.Attach(overlay_.Hwnd());
  hitTest_.Start(overlay_.Hwnd(), [this]() {
    webview_.SendMouseMessage(WM_MOUSELEAVE, 0, 0);
  });

  if (!webview_.Initialize(
          overlay_.Hwnd(),
          ResolveUserDataFolder(),
          [this](const std::string& json) { OnWebMessage(json); },
          [this]() {
            tracker_.RefreshNow();
          })) {
    return false;
  }

  tracker_.SetTargetSpec(options_.targetSpec);
  tracker_.Start(overlay_.Hwnd(), [this](const TargetWindowState& st) {
    OnTargetStateChanged(st);
  });

  // Safety fallback polling timers: 100ms window sync, 25ms hit-test cursor check
  SetTimer(overlay_.Hwnd(), kSyncTimerId, 100, nullptr);
  SetTimer(overlay_.Hwnd(), kHitPollTimerId, 25, nullptr);

  return true;
}

void AppController::Shutdown() {
  if (overlay_.Hwnd()) {
    KillTimer(overlay_.Hwnd(), kSyncTimerId);
    KillTimer(overlay_.Hwnd(), kHitPollTimerId);
  }
  hotkeys_.UnregisterAll();
  hitTest_.Stop();
  tracker_.Stop();
  overlay_.Destroy();
  demo_.Destroy();
}

void AppController::SendHostState(const TargetWindowState& state) {
  if (!uiReady_ || !state.shouldShowOverlay) return;
  const int w = state.clientScreenRect.right - state.clientScreenRect.left;
  const int h = state.clientScreenRect.bottom - state.clientScreenRect.top;
  if (w <= 0 || h <= 0) return;

  char buf[192]{};
  snprintf(
      buf,
      sizeof(buf),
      R"({"type":"hostState","targetWidth":%d,"targetHeight":%d,"dpi":%u,"foreground":%s,"demoMode":%s})",
      w,
      h,
      state.dpi,
      state.foregroundAllowed ? "true" : "false",
      options_.demoMode ? "true" : "false");
  webview_.PostJson(buf);
}

void AppController::OnTargetStateChanged(const TargetWindowState& state) {
  const int w = state.clientScreenRect.right - state.clientScreenRect.left;
  const int h = state.clientScreenRect.bottom - state.clientScreenRect.top;
  const bool becameVisible = (!wasShowingOverlay_ && state.shouldShowOverlay);
  wasShowingOverlay_ = state.shouldShowOverlay;

  overlay_.SyncToRect(state.clientScreenRect, state.shouldShowOverlay);
  hitTest_.SetOverlayVisible(state.shouldShowOverlay);

  if (state.shouldShowOverlay && w > 0 && h > 0) {
    hitTest_.SetHostClientSize(w, h);
    webview_.Resize(w, h);
    webview_.SetVisible(true);
    SendHostState(state);

    if (becameVisible && mode_ == OverlayMode::Shop) {
      hitTest_.PrepareForForegroundActivation();
      SetForegroundWindow(overlay_.Hwnd());
      webview_.FocusWebView();
    }
  } else {
    webview_.SetVisible(false);
  }

  SyncHotkeysAndFocus();
}

void AppController::OnWebMessage(const std::string& utf8Json) {
  std::string_view type;
  if (!ExtractJsonStringField(utf8Json, "type", type)) {
    return;
  }

  if (type == "ready") {
    uiReady_ = true;
    tracker_.RefreshNow();
    SendHostState(tracker_.CurrentState());
    return;
  }

  if (type == "hitRects") {
    hitTest_.UpdateHitRectsFromJson(utf8Json);
    return;
  }

  if (type == "modeChanged") {
    std::string_view modeStr;
    if (ExtractJsonStringField(utf8Json, "mode", modeStr)) {
      const OverlayMode prev = mode_;
      mode_ = (modeStr == "shop") ? OverlayMode::Shop : OverlayMode::Play;
      hitTest_.SetMode(mode_);

      if (mode_ == OverlayMode::Shop) {
        hitTest_.PrepareForForegroundActivation();
        SetForegroundWindow(overlay_.Hwnd());
        webview_.FocusWebView();
      } else if (prev == OverlayMode::Shop) {
        // Restore focus back to real Fortnite window when returning to PLAY
        RestoreTargetForegroundIfOwned();
      }
      SyncHotkeysAndFocus();
    }
    return;
  }

  if (type == "drawerState") {
    bool open = false;
    if (ExtractJsonBoolField(utf8Json, "open", open)) {
      drawerOpen_ = open;
      hitTest_.SetDrawerOpen(open);
      if (open) {
        hitTest_.PrepareForForegroundActivation();
        SetForegroundWindow(overlay_.Hwnd());
        webview_.FocusWebView();
      } else if (mode_ == OverlayMode::Play) {
        RestoreTargetForegroundIfOwned();
      }
      SyncHotkeysAndFocus();
    }
    return;
  }

  if (type == "inputFocus") {
    bool focused = false;
    if (ExtractJsonBoolField(utf8Json, "textInputFocused", focused)) {
      textInputFocused_ = focused;
      SyncHotkeysAndFocus();
    }
    return;
  }

  if (type == "vbucksInteraction") {
    if (mode_ == OverlayMode::Play && !drawerOpen_) {
      RestoreTargetForegroundIfOwned();
    }
    return;
  }
}

void AppController::OnHotkey(int hotkeyId) {
  if (!tracker_.CurrentState().shouldShowOverlay) return;

  switch (hotkeyId) {
    case HotkeyManager::kHotkeyAdd1000:
      webview_.PostJson(R"({"type":"hotkey","action":"add1000"})");
      break;
    case HotkeyManager::kHotkeyToggleShop:
      if (mode_ == OverlayMode::Play) {
        hitTest_.PrepareForForegroundActivation();
        SetForegroundWindow(overlay_.Hwnd());
      }
      webview_.PostJson(R"({"type":"hotkey","action":"toggleShop"})");
      break;
    case HotkeyManager::kHotkeyToggleDrawer:
      if (!drawerOpen_) {
        hitTest_.PrepareForForegroundActivation();
        SetForegroundWindow(overlay_.Hwnd());
      }
      webview_.PostJson(R"({"type":"hotkey","action":"toggleDrawer"})");
      break;
    default:
      break;
  }
}

void AppController::OnTimer(UINT_PTR timerId) {
  if (timerId == kSyncTimerId) {
    tracker_.RefreshNow();
    if (tracker_.CurrentState().shouldShowOverlay) {
      overlay_.EnsureTopMostAbove(tracker_.CurrentState().hwnd);
    }
  } else if (timerId == kHitPollTimerId) {
    if (tracker_.CurrentState().shouldShowOverlay) {
      hitTest_.EvaluateCursorNow();
    }
  }
}

void AppController::SyncHotkeysAndFocus() {
  const bool active = tracker_.CurrentState().shouldShowOverlay;
  hotkeys_.UpdateState(active, textInputFocused_);
}

bool AppController::IsOverlayForeground() const noexcept {
  if (!overlay_.Hwnd()) return false;
  const HWND fg = GetForegroundWindow();
  if (!fg) return false;
  const HWND fgRoot = GetAncestor(fg, GA_ROOT);
  return fgRoot == overlay_.Hwnd() || (fgRoot && GetWindow(fgRoot, GW_OWNER) == overlay_.Hwnd());
}

void AppController::RestoreTargetForegroundIfOwned() noexcept {
  const HWND target = tracker_.CurrentState().hwnd;
  if (!target || !IsWindow(target)) return;
  if (IsOverlayForeground()) {
    SetForegroundWindow(target);
  }
}

}  // namespace fn_overlay
