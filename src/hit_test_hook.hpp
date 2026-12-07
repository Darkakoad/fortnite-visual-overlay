#pragma once

#include <Windows.h>
#include <functional>
#include "hit_test.hpp"

namespace fn_overlay {

class HitTestHook {
 public:
  using LeaveCallback = std::function<void()>;

  HitTestHook() = default;
  ~HitTestHook();

  HitTestHook(const HitTestHook&) = delete;
  HitTestHook& operator=(const HitTestHook&) = delete;

  void Start(HWND overlayHwnd, LeaveCallback onLeave = nullptr);
  void Stop();

  void SetCursorProvider(std::function<bool(POINT&)> provider) {
    cursorProvider_ = std::move(provider);
  }
  void SetOverlayVisible(bool visible) noexcept;
  void SetHostClientSize(int width, int height) noexcept;
  void SetMode(OverlayMode mode) noexcept;
  void SetDrawerOpen(bool open) noexcept;
  void UpdateHitRectsFromJson(std::string_view json) noexcept;
  void PrepareForForegroundActivation() noexcept;

  // Evaluates current cursor position and updates WS_EX_TRANSPARENT / WS_EX_NOACTIVATE.
  void EvaluateCursorNow() noexcept;

  bool IsCurrentlyTransparent() const noexcept { return currentTransparent_; }
  const HitRegionState& State() const noexcept { return state_; }

 private:
  static LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam);
  void ApplyPoint(POINT screenPt) noexcept;
  void ApplyWindowExStyles(HitTestResult result) noexcept;

  HWND overlayHwnd_ = nullptr;
  HHOOK mouseHook_ = nullptr;
  bool overlayVisible_ = false;
  bool currentTransparent_ = true;
  bool currentNoActivate_ = true;
  HitRegionState state_{};
  std::function<bool(POINT&)> cursorProvider_;
  LeaveCallback onLeave_;

  static HitTestHook* instance_;
};

}  // namespace fn_overlay
