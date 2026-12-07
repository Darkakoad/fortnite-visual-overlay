#include "hit_test_hook.hpp"

namespace fn_overlay {

HitTestHook* HitTestHook::instance_ = nullptr;

HitTestHook::~HitTestHook() {
  Stop();
}

void HitTestHook::Start(HWND overlayHwnd, LeaveCallback onLeave) {
  overlayHwnd_ = overlayHwnd;
  onLeave_ = std::move(onLeave);
  instance_ = this;
  if (!mouseHook_) {
    mouseHook_ = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, GetModuleHandleW(nullptr), 0);
  }
  EvaluateCursorNow();
}

void HitTestHook::Stop() {
  if (mouseHook_) {
    UnhookWindowsHookEx(mouseHook_);
    mouseHook_ = nullptr;
  }
  if (instance_ == this) {
    instance_ = nullptr;
  }
}

void HitTestHook::SetOverlayVisible(bool visible) noexcept {
  overlayVisible_ = visible;
  if (visible) {
    EvaluateCursorNow();
  }
}

void HitTestHook::SetHostClientSize(int width, int height) noexcept {
  state_.hostClientWidth = width;
  state_.hostClientHeight = height;
  EvaluateCursorNow();
}

void HitTestHook::SetMode(OverlayMode mode) noexcept {
  state_.mode = mode;
  EvaluateCursorNow();
}

void HitTestHook::SetDrawerOpen(bool open) noexcept {
  state_.drawerOpen = open;
  EvaluateCursorNow();
}

void HitTestHook::UpdateHitRectsFromJson(std::string_view json) noexcept {
  if (ParseHitRectsJson(json, state_)) {
    EvaluateCursorNow();
  }
}

void HitTestHook::EvaluateCursorNow() noexcept {
  if (!overlayHwnd_ || !IsWindow(overlayHwnd_)) return;

  if (state_.mode == OverlayMode::Modal) {
    ApplyWindowExStyles(HitTestResult{false, false});
    return;
  }

  POINT pt{};
  const bool gotCursor = cursorProvider_ ? cursorProvider_(pt) : (GetCursorPos(&pt) != FALSE);
  if (gotCursor) {
    ApplyPoint(pt);
  } else {
    ApplyWindowExStyles(HitTestResult{true, !state_.drawerOpen});
  }
}

void HitTestHook::PrepareForForegroundActivation() noexcept {
  if (!overlayHwnd_ || !IsWindow(overlayHwnd_)) return;
  const LONG_PTR exStyle = GetWindowLongPtrW(overlayHwnd_, GWL_EXSTYLE);
  const LONG_PTR nextStyle = exStyle & ~static_cast<LONG_PTR>(WS_EX_NOACTIVATE);
  if (nextStyle != exStyle) {
    SetWindowLongPtrW(overlayHwnd_, GWL_EXSTYLE, nextStyle);
  }
  currentNoActivate_ = false;
}

void HitTestHook::ApplyPoint(POINT screenPt) noexcept {
  if (!overlayHwnd_ || !overlayVisible_) {
    return;
  }
  if (state_.mode == OverlayMode::Modal) {
    ApplyWindowExStyles(HitTestResult{false, false});
    return;
  }
  if (GetCapture() == overlayHwnd_) {
    // Keep mouse input directed to overlay until button release ends capture
    return;
  }

  POINT clientPt = screenPt;
  if (!ScreenToClient(overlayHwnd_, &clientPt)) {
    return;
  }

  ApplyWindowExStyles(EvaluateHitTest(state_, clientPt));
}

void HitTestHook::ApplyWindowExStyles(HitTestResult result) noexcept {
  if (!overlayHwnd_ || !IsWindow(overlayHwnd_)) return;

  if (result.passThrough == currentTransparent_ && result.wantNoActivate == currentNoActivate_) {
    return;
  }

  const bool leavingToTransparent = (!currentTransparent_ && result.passThrough);

  LONG_PTR exStyle = GetWindowLongPtrW(overlayHwnd_, GWL_EXSTYLE);
  LONG_PTR nextStyle = exStyle;

  if (result.passThrough) {
    nextStyle |= WS_EX_TRANSPARENT;
  } else {
    nextStyle &= ~WS_EX_TRANSPARENT;
  }

  if (result.wantNoActivate) {
    nextStyle |= WS_EX_NOACTIVATE;
  } else {
    nextStyle &= ~WS_EX_NOACTIVATE;
  }

  if (nextStyle != exStyle) {
    SetWindowLongPtrW(overlayHwnd_, GWL_EXSTYLE, nextStyle);
  }
  currentTransparent_ = result.passThrough;
  currentNoActivate_ = result.wantNoActivate;

  if (leavingToTransparent && onLeave_) {
    onLeave_();
  }
}

LRESULT CALLBACK HitTestHook::LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
  if (nCode == HC_ACTION && instance_ && instance_->overlayVisible_) {
    const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
    if (ms) {
      if (wParam == WM_MOUSEMOVE || wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN ||
          wParam == WM_MBUTTONDOWN || wParam == WM_MOUSEWHEEL || wParam == WM_MOUSEHWHEEL) {
        instance_->ApplyPoint(ms->pt);
      }
    }
  }
  return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

}  // namespace fn_overlay
