#include "window_tracker.hpp"

#include <TlHelp32.h>
#include <dwmapi.h>
#include <algorithm>
#include <cwctype>

namespace fn_overlay {

WindowTracker* WindowTracker::instance_ = nullptr;

bool EqualsIgnoreCase(const std::wstring& a, const std::wstring& b) noexcept {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (std::towlower(a[i]) != std::towlower(b[i])) {
      return false;
    }
  }
  return true;
}

std::wstring ExtractFileName(const std::wstring& fullPath) {
  const size_t pos = fullPath.find_last_of(L"\\/");
  if (pos == std::wstring::npos) return fullPath;
  return fullPath.substr(pos + 1);
}

bool IsCandidateTargetWindowAttributes(
    bool isVisible,
    bool isToolWindow,
    bool hasOwner,
    bool isCloaked,
    int clientWidth,
    int clientHeight) noexcept {
  if (!isVisible) return false;
  if (isToolWindow) return false;
  if (hasOwner) return false;
  if (isCloaked) return false;
  if (clientWidth < 320 || clientHeight < 240) return false;
  return true;
}

bool IsAllowedForegroundProcess(
    HWND foregroundRoot,
    DWORD foregroundPid,
    HWND targetHwnd,
    DWORD targetPid,
    HWND overlayHwnd,
    bool matchTargetByPid) noexcept {
  if (!foregroundRoot && foregroundPid == 0) return false;
  if (targetHwnd && foregroundRoot == targetHwnd) return true;
  if (matchTargetByPid && targetPid != 0 && foregroundPid == targetPid) return true;
  if (overlayHwnd && foregroundRoot == overlayHwnd) return true;
  if (overlayHwnd && foregroundRoot && GetWindow(foregroundRoot, GW_OWNER) == overlayHwnd) {
    return true;
  }
  return false;
}

namespace {

bool IsWindowCloaked(HWND hwnd) noexcept {
  int cloaked = 0;
  const HRESULT hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
  return SUCCEEDED(hr) && cloaked != 0;
}

std::wstring GetProcessExecutableName(DWORD pid) {
  if (pid == 0) return {};
  HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (hProc) {
    wchar_t buffer[MAX_PATH * 2]{};
    DWORD size = static_cast<DWORD>(std::size(buffer));
    std::wstring result;
    if (QueryFullProcessImageNameW(hProc, 0, buffer, &size)) {
      result = ExtractFileName(std::wstring(buffer, size));
    }
    CloseHandle(hProc);
    if (!result.empty()) {
      return result;
    }
  }

  // Fallback for elevated/protected processes where OpenProcess fails
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return {};
  PROCESSENTRY32W pe{};
  pe.dwSize = sizeof(pe);
  std::wstring fallback;
  if (Process32FirstW(snap, &pe)) {
    do {
      if (pe.th32ProcessID == pid) {
        fallback = ExtractFileName(pe.szExeFile);
        break;
      }
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return fallback;
}

std::wstring GetWindowTitle(HWND hwnd) {
  const int len = GetWindowTextLengthW(hwnd);
  if (len <= 0) return {};
  std::wstring title(static_cast<size_t>(len), L'\0');
  const int copied = GetWindowTextW(hwnd, title.data(), len + 1);
  if (copied <= 0) return {};
  title.resize(static_cast<size_t>(copied));
  return title;
}

}  // namespace

WindowTracker::WindowTracker(TargetSpec spec) : spec_(std::move(spec)) {}

WindowTracker::~WindowTracker() {
  Stop();
}

void WindowTracker::Start(HWND overlayHwnd, ChangeCallback onChange) {
  overlayHwnd_ = overlayHwnd;
  onChange_ = std::move(onChange);
  instance_ = this;

  const DWORD flags =
      WINEVENT_OUTOFCONTEXT | (spec_.explicitHwnd ? 0 : WINEVENT_SKIPOWNPROCESS);

  hookForeground_ = SetWinEventHook(
      EVENT_SYSTEM_FOREGROUND,
      EVENT_SYSTEM_FOREGROUND,
      nullptr,
      WinEventProc,
      0,
      0,
      flags);

  hookMinimize_ = SetWinEventHook(
      EVENT_SYSTEM_MINIMIZESTART,
      EVENT_SYSTEM_MINIMIZEEND,
      nullptr,
      WinEventProc,
      0,
      0,
      flags);

  hookLifecycle_ = SetWinEventHook(
      EVENT_OBJECT_DESTROY,
      EVENT_OBJECT_HIDE,
      nullptr,
      WinEventProc,
      0,
      0,
      flags);

  hookLocation_ = SetWinEventHook(
      EVENT_OBJECT_LOCATIONCHANGE,
      EVENT_OBJECT_LOCATIONCHANGE,
      nullptr,
      WinEventProc,
      0,
      0,
      flags);

  RefreshNow();
}

void WindowTracker::Stop() {
  if (hookForeground_) {
    UnhookWinEvent(hookForeground_);
    hookForeground_ = nullptr;
  }
  if (hookMinimize_) {
    UnhookWinEvent(hookMinimize_);
    hookMinimize_ = nullptr;
  }
  if (hookLifecycle_) {
    UnhookWinEvent(hookLifecycle_);
    hookLifecycle_ = nullptr;
  }
  if (hookLocation_) {
    UnhookWinEvent(hookLocation_);
    hookLocation_ = nullptr;
  }
  if (instance_ == this) {
    instance_ = nullptr;
  }
}

void CALLBACK WindowTracker::WinEventProc(
    HWINEVENTHOOK,
    DWORD event,
    HWND hwnd,
    LONG idObject,
    LONG,
    DWORD,
    DWORD) {
  if (instance_) {
    instance_->HandleWinEvent(event, hwnd, idObject);
  }
}

void WindowTracker::HandleWinEvent(DWORD event, HWND hwnd, LONG idObject) {
  if (event == EVENT_OBJECT_LOCATIONCHANGE) {
    if (idObject != OBJID_WINDOW || hwnd == nullptr || hwnd != state_.hwnd) {
      return;
    }
  } else if (event == EVENT_OBJECT_SHOW || event == EVENT_OBJECT_HIDE ||
             event == EVENT_OBJECT_DESTROY) {
    if (idObject != OBJID_WINDOW) {
      return;
    }
    if (state_.hwnd != nullptr && hwnd != state_.hwnd && event != EVENT_OBJECT_SHOW) {
      return;
    }
  }
  RefreshNow();
}

bool WindowTracker::EvaluateWindowMatch(HWND hwnd) const {
  if (!hwnd || !IsWindow(hwnd)) return false;
  if (hwnd == overlayHwnd_) return false;

  if (spec_.explicitHwnd != nullptr) {
    return hwnd == spec_.explicitHwnd;
  }

  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid == 0 || pid == GetCurrentProcessId()) {
    return false;
  }

  const bool isVisible = IsWindowVisible(hwnd) != FALSE;
  const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
  const bool isToolWindow = (exStyle & WS_EX_TOOLWINDOW) != 0;
  const bool hasOwner = GetWindow(hwnd, GW_OWNER) != nullptr;
  const bool isCloaked = IsWindowCloaked(hwnd);

  // Allow minimized state if we already know it's the target? During discovery we
  // check size unless minimized; if iconic, handle later in QueryState.
  RECT rc{};
  if (!IsIconic(hwnd)) {
    if (!GetClientRect(hwnd, &rc)) return false;
  } else {
    rc = RECT{0, 0, 1280, 720};
  }
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;

  if (!IsCandidateTargetWindowAttributes(isVisible, isToolWindow, hasOwner, isCloaked, w, h)) {
    return false;
  }

  if (!spec_.optionalTitleFilter.empty()) {
    const std::wstring title = GetWindowTitle(hwnd);
    if (title.find(spec_.optionalTitleFilter) == std::wstring::npos) {
      return false;
    }
  }

  if (!spec_.processName.empty()) {
    const std::wstring procName = GetProcessExecutableName(pid);
    if (!EqualsIgnoreCase(procName, spec_.processName)) {
      return false;
    }
  }

  return true;
}

HWND WindowTracker::FindTargetWindow() const {
  if (spec_.explicitHwnd != nullptr) {
    return IsWindow(spec_.explicitHwnd) ? spec_.explicitHwnd : nullptr;
  }

  // Fast path: check UnrealWindow class first when targeting Fortnite
  if (EqualsIgnoreCase(spec_.processName, L"FortniteClient-Win64-Shipping.exe") &&
      spec_.optionalTitleFilter.empty()) {
    HWND unreal = FindWindowW(L"UnrealWindow", nullptr);
    if (unreal && EvaluateWindowMatch(unreal)) {
      return unreal;
    }
  }

  struct EnumCtx {
    const WindowTracker* self;
    HWND bestHwnd = nullptr;
    bool bestIsUnreal = false;
    long long bestArea = -1;
  } ctx{this, nullptr, false, -1};

  EnumWindows(
      [](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* c = reinterpret_cast<EnumCtx*>(lParam);
        if (!c->self->EvaluateWindowMatch(hwnd)) {
          return TRUE;
        }
        wchar_t cls[64]{};
        GetClassNameW(hwnd, cls, static_cast<int>(std::size(cls)));
        const bool isUnreal = EqualsIgnoreCase(cls, L"UnrealWindow");
        RECT rc{};
        long long area = 0;
        if (!IsIconic(hwnd) && GetClientRect(hwnd, &rc)) {
          area = static_cast<long long>(rc.right - rc.left) * (rc.bottom - rc.top);
        }
        if (!c->bestHwnd || (isUnreal && !c->bestIsUnreal) ||
            (isUnreal == c->bestIsUnreal && area > c->bestArea)) {
          c->bestHwnd = hwnd;
          c->bestIsUnreal = isUnreal;
          c->bestArea = area;
        }
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&ctx));

  return ctx.bestHwnd;
}

TargetWindowState WindowTracker::QueryState(HWND targetHwnd) const {
  TargetWindowState next{};
  if (!targetHwnd || !IsWindow(targetHwnd)) {
    return next;
  }

  DWORD targetPid = 0;
  GetWindowThreadProcessId(targetHwnd, &targetPid);

  next.hwnd = targetHwnd;
  next.pid = targetPid;
  next.found = true;
  next.minimized = IsIconic(targetHwnd) != FALSE;
  next.visible = (IsWindowVisible(targetHwnd) != FALSE) && !IsWindowCloaked(targetHwnd);

  RECT clientRc{};
  if (!next.minimized && GetClientRect(targetHwnd, &clientRc)) {
    POINT tl{clientRc.left, clientRc.top};
    POINT br{clientRc.right, clientRc.bottom};
    ClientToScreen(targetHwnd, &tl);
    ClientToScreen(targetHwnd, &br);
    next.clientScreenRect = RECT{tl.x, tl.y, br.x, br.y};
  }

  const UINT dpi = GetDpiForWindow(targetHwnd);
  next.dpi = dpi > 0 ? dpi : 96;

  const HWND fg = spec_.foregroundProvider ? spec_.foregroundProvider() : GetForegroundWindow();
  const HWND fgRoot = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
  DWORD fgPid = 0;
  if (fg) {
    GetWindowThreadProcessId(fg, &fgPid);
  }

  next.foregroundAllowed = IsAllowedForegroundProcess(
      fgRoot,
      fgPid,
      targetHwnd,
      targetPid,
      overlayHwnd_,
      spec_.explicitHwnd == nullptr);
  if (!next.foregroundAllowed && fgPid != 0) {
    const std::wstring fgProc = GetProcessExecutableName(fgPid);
    if (EqualsIgnoreCase(fgProc, L"ScreenClippingHost.exe") ||
        EqualsIgnoreCase(fgProc, L"SnippingTool.exe")) {
      next.foregroundAllowed = true;
    }
  }

  const int width = next.clientScreenRect.right - next.clientScreenRect.left;
  const int height = next.clientScreenRect.bottom - next.clientScreenRect.top;

  // Keep overlay visible whenever target is valid and not minimized (do not hide on Alt + Tab)
  next.shouldShowOverlay = next.found && next.visible && !next.minimized &&
                           width >= 100 && height >= 100;
  return next;
}

void WindowTracker::RefreshNow() {
  HWND target = state_.hwnd;
  if (!target || !IsWindow(target) || !EvaluateWindowMatch(target)) {
    target = FindTargetWindow();
  }

  const TargetWindowState next = QueryState(target);
  const bool changed =
      next.hwnd != state_.hwnd ||
      next.found != state_.found ||
      next.minimized != state_.minimized ||
      next.visible != state_.visible ||
      next.foregroundAllowed != state_.foregroundAllowed ||
      next.shouldShowOverlay != state_.shouldShowOverlay ||
      next.dpi != state_.dpi ||
      next.clientScreenRect.left != state_.clientScreenRect.left ||
      next.clientScreenRect.top != state_.clientScreenRect.top ||
      next.clientScreenRect.right != state_.clientScreenRect.right ||
      next.clientScreenRect.bottom != state_.clientScreenRect.bottom;

  state_ = next;
  if (changed && onChange_) {
    onChange_(state_);
  }
}

}  // namespace fn_overlay
