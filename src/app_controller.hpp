#pragma once

#include <Windows.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

#include "demo_window.hpp"
#include "hit_test_hook.hpp"
#include "hotkey_manager.hpp"
#include "layout_store.hpp"
#include "overlay_window.hpp"
#include "screen_ocr.hpp"
#include "webview_host.hpp"
#include "window_tracker.hpp"

namespace fn_overlay {

struct AppOptions {
  TargetSpec targetSpec{};
  bool demoMode = false;
  bool enableTray = true;
  std::wstring userDataFolderOverride;
};

class AppController {
 public:
  AppController() = default;
  ~AppController();

  AppController(const AppController&) = delete;
  AppController& operator=(const AppController&) = delete;

  bool Initialize(HINSTANCE hInstance, const AppOptions& options);
  void Shutdown();

  HWND OverlayHwnd() const noexcept { return overlay_.Hwnd(); }
  HWND DemoHwnd() const noexcept { return demo_.Hwnd(); }
  bool IsUiReady() const noexcept { return uiReady_; }
  const TargetWindowState& CurrentTargetState() const noexcept { return tracker_.CurrentState(); }
  const HitRegionState& CurrentHitState() const noexcept { return hitTest_.State(); }
  const OverlayLayout& CurrentLayout() const noexcept { return layoutStore_.Current(); }
  void RefreshTracker() { tracker_.RefreshNow(); }
  void TriggerHotkeyForTest(int id) { OnHotkey(id); }
  void SetCursorProviderForTest(std::function<bool(POINT&)> p) {
    hitTest_.SetCursorProvider(std::move(p));
    hitTest_.EvaluateCursorNow();
  }
  bool CapturePreviewPng(std::function<void(HRESULT, std::string)> cb) {
    return webview_.CapturePreviewPng(std::move(cb));
  }
  bool ExecuteScriptForTest(
      std::wstring_view script,
      std::function<void(HRESULT, std::wstring)> cb = nullptr) {
    return webview_.ExecuteScript(script, std::move(cb));
  }

 private:
  static constexpr UINT_PTR kSyncTimerId = 1;
  static constexpr UINT_PTR kHitPollTimerId = 2;
  static constexpr UINT_PTR kBgPatchTimerId = 3;
  static constexpr UINT_PTR kDetectTimerId = 4;

  void OnTargetStateChanged(const TargetWindowState& state);
  void SendHostState(const TargetWindowState& state);
  void SendLayoutState();
  void SendFontData();
  void HandlePickFont();
  void SendScreenState();
  void SendVbucksBgPatchIfChanged(bool force = false);
  void PollScreenStateAsync();
  void OnWebMessage(const std::string& utf8Json);
  void OnAppMessage(UINT msg, WPARAM wParam, LPARAM lParam);
  void OnHotkey(int hotkeyId);
  void OnTimer(UINT_PTR timerId);
  void TriggerOcrAction(std::string action);
  void SyncHotkeysAndFocus();
  bool IsOverlayForeground() const noexcept;
  void RestoreTargetForegroundIfOwned() noexcept;
  std::wstring ResolveUserDataFolder() const;

  AppOptions options_{};
  LayoutStore layoutStore_;
  DemoWindow demo_;
  OverlayWindow overlay_;
  WebViewHost webview_;
  WindowTracker tracker_;
  HitTestHook hitTest_;
  HotkeyManager hotkeys_;

  std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
  std::shared_ptr<std::atomic<bool>> detectInFlight_ = std::make_shared<std::atomic<bool>>(false);
  uint64_t ocrSeq_ = 0;
  uint64_t detectSeq_ = 0;
  uint64_t lastBgPatchHash_ = 0;

  ScreenMode detectedScreenMode_ = ScreenMode::Unknown;
  bool detectedHasActionBtns_ = false;
  double detectedActionTopPct_ = 74.2;
  uint64_t cachedShopItemHash_ = 0;
  ULONGLONG lastShopOcrTickMs_ = 0;
  ShopOcrResult cachedShopItem_{};
  std::string lastSentScreenStateKey_;

  bool uiReady_ = false;
  bool wasShowingOverlay_ = false;
  bool textInputFocused_ = false;
  OverlayMode mode_ = OverlayMode::Passive;
  bool drawerOpen_ = false;
};

}  // namespace fn_overlay
