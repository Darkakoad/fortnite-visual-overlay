#include "overlay_window.hpp"

#include <shellapi.h>

namespace fn_overlay {
namespace {

constexpr wchar_t kOverlayClassName[] = L"FortniteVisualOverlayHostClass";

}  // namespace

OverlayWindow::~OverlayWindow() {
  Destroy();
}

bool OverlayWindow::Create(
    HINSTANCE hInstance,
    bool createTrayIcon,
    MouseCallback onMouse,
    HotkeyCallback onHotkey,
    TimerCallback onTimer,
    CursorProvider getCursor,
    CommandCallback onCommand,
    FocusCallback onFocus,
    AppMessageCallback onAppMessage) {
  hInstance_ = hInstance;
  trayEnabled_ = createTrayIcon;
  onMouse_ = std::move(onMouse);
  onHotkey_ = std::move(onHotkey);
  onTimer_ = std::move(onTimer);
  getCursor_ = std::move(getCursor);
  onCommand_ = std::move(onCommand);
  onFocus_ = std::move(onFocus);
  onAppMessage_ = std::move(onAppMessage);

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance_;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = nullptr;
  wc.lpszClassName = kOverlayClassName;

  RegisterClassExW(&wc);

  const DWORD exStyle =
      WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
      WS_EX_NOREDIRECTIONBITMAP;

  hwnd_ = CreateWindowExW(
      exStyle,
      kOverlayClassName,
      L"FortniteVisualOverlay",
      WS_POPUP,
      0,
      0,
      width_,
      height_,
      nullptr,
      nullptr,
      hInstance_,
      this);

  if (!hwnd_) {
    return false;
  }

  // Initialize layered window alpha attributes cleanly alongside WS_EX_NOREDIRECTIONBITMAP
  SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);

  // Use WDA_NONE so Snipping Tool, PrtScn, Medal, and OBS capture the overlay over Fortnite
  SetWindowDisplayAffinity(hwnd_, WDA_NONE);

  if (trayEnabled_) {
    AddTrayIcon();
  }

  return true;
}

void OverlayWindow::Destroy() {
  RemoveTrayIcon();
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
  }
}

void OverlayWindow::SyncToRect(const RECT& screenClientRect, bool show, bool wantTopMost) {
  if (!hwnd_) return;

  const int x = screenClientRect.left;
  const int y = screenClientRect.top;
  const int w = screenClientRect.right - screenClientRect.left;
  const int h = screenClientRect.bottom - screenClientRect.top;

  if (!show || w <= 0 || h <= 0) {
    if (visible_) {
      if (GetCapture() == hwnd_) {
        capturingMouse_ = false;
        ReleaseCapture();
      }
      ShowWindow(hwnd_, SW_HIDE);
      SetWindowPos(
          hwnd_,
          HWND_NOTOPMOST,
          0,
          0,
          0,
          0,
          SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_HIDEWINDOW);
      visible_ = false;
    }
    return;
  }

  width_ = w;
  height_ = h;

  const UINT flags = SWP_NOACTIVATE | (visible_ ? 0 : SWP_SHOWWINDOW);
  if (wantTopMost) {
    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, flags);
  } else {
    SetWindowPos(hwnd_, HWND_NOTOPMOST, x, y, w, h, flags);
  }
  visible_ = true;
}

void OverlayWindow::EnsureTopMostAbove(HWND targetHwnd, bool wantTopMost) noexcept {
  if (!hwnd_ || !visible_ || !targetHwnd || !IsWindow(targetHwnd)) return;

  const LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
  const bool isTopMost = (ex & WS_EX_TOPMOST) != 0;

  if (wantTopMost) {
    bool needsTopMost = !isTopMost;
    if (!needsTopMost) {
      // Walk windows above targetHwnd; if hwnd_ is not found above targetHwnd, re-assert TOPMOST.
      bool foundAbove = false;
      HWND cur = GetWindow(targetHwnd, GW_HWNDPREV);
      int steps = 0;
      while (cur && steps < 256) {
        if (cur == hwnd_) {
          foundAbove = true;
          break;
        }
        cur = GetWindow(cur, GW_HWNDPREV);
        ++steps;
      }
      if (!foundAbove) {
        needsTopMost = true;
      }
    }

    if (needsTopMost) {
      SetWindowPos(
          hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    return;
  }

  // Non-topmost mode (Alt + Tab to another app): drop WS_EX_TOPMOST and sit right above targetHwnd
  if (isTopMost) {
    SetWindowPos(
        hwnd_, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  }

  HWND aboveTarget = GetWindow(targetHwnd, GW_HWNDPREV);
  if (aboveTarget == hwnd_) {
    return;
  }

  if (aboveTarget && (GetWindowLongPtrW(aboveTarget, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0) {
    SetWindowPos(
        hwnd_, aboveTarget, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  } else {
    SetWindowPos(
        hwnd_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  }
}

void OverlayWindow::AddTrayIcon() {
  if (!hwnd_ || trayAdded_) return;
  NOTIFYICONDATAW nid{};
  nid.cbSize = sizeof(nid);
  nid.hWnd = hwnd_;
  nid.uID = 1;
  nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  nid.uCallbackMessage = kTrayCallbackMsg;
  nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
  lstrcpynW(nid.szTip, L"Fortnite Visual Overlay (Active)", ARRAYSIZE(nid.szTip));
  trayAdded_ = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
}

void OverlayWindow::RemoveTrayIcon() {
  if (!hwnd_ || !trayAdded_) return;
  NOTIFYICONDATAW nid{};
  nid.cbSize = sizeof(nid);
  nid.hWnd = hwnd_;
  nid.uID = 1;
  Shell_NotifyIconW(NIM_DELETE, &nid);
  trayAdded_ = false;
}

void OverlayWindow::ShowTrayContextMenu() {
  if (!hwnd_) return;
  HMENU menu = CreatePopupMenu();
  if (!menu) return;
  AppendMenuW(menu, MF_STRING, kTrayExitCmd, L"Exit Fortnite Visual Overlay");

  POINT pt{};
  GetCursorPos(&pt);
  SetForegroundWindow(hwnd_);
  TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd_, nullptr);
  PostMessageW(hwnd_, WM_NULL, 0, 0);
  DestroyMenu(menu);
}

LRESULT CALLBACK OverlayWindow::WndProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  OverlayWindow* self = nullptr;
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
    self = static_cast<OverlayWindow*>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->hwnd_ = hwnd;
  } else {
    self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }

  if (self) {
    return self->HandleMessage(msg, wParam, lParam);
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT OverlayWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
    case WM_ERASEBKGND:
      return 1;

    case WM_MOUSEACTIVATE: {
      const LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
      if (ex & WS_EX_NOACTIVATE) {
        return MA_NOACTIVATE;
      }
      return MA_ACTIVATE;
    }

    case WM_SETFOCUS:
      if (onFocus_) onFocus_();
      return 0;

    case WM_SETCURSOR:
      if (LOWORD(lParam) == HTCLIENT && getCursor_) {
        HCURSOR cur = getCursor_();
        if (cur) {
          SetCursor(cur);
          return TRUE;
        }
      }
      break;

    case WM_MOUSEMOVE:
      if (!trackingMouseLeave_) {
        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&tme);
        trackingMouseLeave_ = true;
      }
      if (onMouse_) onMouse_(msg, wParam, lParam);
      return 0;

    case WM_MOUSELEAVE:
      trackingMouseLeave_ = false;
      if (onMouse_) onMouse_(msg, wParam, lParam);
      return 0;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
      capturingMouse_ = true;
      SetCapture(hwnd_);
      if (onMouse_) onMouse_(msg, wParam, lParam);
      return 0;

    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
      capturingMouse_ = false;
      if (GetCapture() == hwnd_) {
        ReleaseCapture();
      }
      if (onMouse_) onMouse_(msg, wParam, lParam);
      return 0;

    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDBLCLK:
      capturingMouse_ = true;
      SetCapture(hwnd_);
      if (onMouse_) onMouse_(msg, wParam, lParam);
      return 0;

    case WM_CAPTURECHANGED:
      if (capturingMouse_ && reinterpret_cast<HWND>(lParam) != hwnd_) {
        capturingMouse_ = false;
        trackingMouseLeave_ = false;
        if (onMouse_) onMouse_(WM_MOUSELEAVE, 0, 0);
      }
      return 0;

    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
      if (onMouse_) onMouse_(msg, wParam, lParam);
      return 0;

    case WM_HOTKEY:
      if (onHotkey_) onHotkey_(static_cast<int>(wParam));
      return 0;

    case WM_TIMER:
      if (onTimer_) onTimer_(static_cast<UINT_PTR>(wParam));
      return 0;

    case WM_COMMAND:
      if (onCommand_) onCommand_(LOWORD(wParam));
      return 0;

    case kTrayCallbackMsg:
      if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
        ShowTrayContextMenu();
      }
      return 0;

    case kOcrCompleteMsg:
      if (onAppMessage_) onAppMessage_(msg, wParam, lParam);
      return 0;

    case WM_DESTROY:
      RemoveTrayIcon();
      return 0;

    default:
      break;
  }
  return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

}  // namespace fn_overlay
