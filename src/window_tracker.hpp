#pragma once

#include <Windows.h>
#include <functional>
#include <string>

namespace fn_overlay {

struct TargetSpec {
  std::wstring processName = L"FortniteClient-Win64-Shipping.exe";
  std::wstring optionalTitleFilter;
  HWND explicitHwnd = nullptr;
  // Optional test hook; null in production (uses ::GetForegroundWindow).
  std::function<HWND()> foregroundProvider;
};

struct TargetWindowState {
  HWND hwnd = nullptr;
  DWORD pid = 0;
  bool found = false;
  bool minimized = false;
  bool visible = false;
  bool foregroundAllowed = false;
  bool shouldShowOverlay = false;
  RECT clientScreenRect{};
  UINT dpi = 96;
};

// Pure helper for testing candidate window filtering without Win32 hooks.
bool IsCandidateTargetWindowAttributes(
    bool isVisible,
    bool isToolWindow,
    bool hasOwner,
    bool isCloaked,
    int clientWidth,
    int clientHeight) noexcept;

// Pure helper for testing foreground/focus allowance.
bool IsAllowedForegroundProcess(
    HWND foregroundRoot,
    DWORD foregroundPid,
    HWND targetHwnd,
    DWORD targetPid,
    HWND overlayHwnd,
    bool matchTargetByPid) noexcept;

// Extracts filename component from a full Windows path (case-preserving).
std::wstring ExtractFileName(const std::wstring& fullPath);

// Case-insensitive wide string equality.
bool EqualsIgnoreCase(const std::wstring& a, const std::wstring& b) noexcept;

class WindowTracker {
 public:
  using ChangeCallback = std::function<void(const TargetWindowState&)>;

  explicit WindowTracker(TargetSpec spec = {});
  ~WindowTracker();

  WindowTracker(const WindowTracker&) = delete;
  WindowTracker& operator=(const WindowTracker&) = delete;

  void SetTargetSpec(TargetSpec spec) { spec_ = std::move(spec); }
  void Start(HWND overlayHwnd, ChangeCallback onChange);
  void Stop();

  void SetOverlayHwnd(HWND overlayHwnd) noexcept { overlayHwnd_ = overlayHwnd; }
  void RefreshNow();

  const TargetWindowState& CurrentState() const noexcept { return state_; }

  // Find matching target window right now (used internally & in tests).
  HWND FindTargetWindow() const;

 private:
  static void CALLBACK WinEventProc(
      HWINEVENTHOOK hook,
      DWORD event,
      HWND hwnd,
      LONG idObject,
      LONG idChild,
      DWORD idEventThread,
      DWORD dwmsEventTime);

  void HandleWinEvent(DWORD event, HWND hwnd, LONG idObject);
  bool EvaluateWindowMatch(HWND hwnd) const;
  TargetWindowState QueryState(HWND targetHwnd) const;

  TargetSpec spec_;
  HWND overlayHwnd_ = nullptr;
  ChangeCallback onChange_;
  TargetWindowState state_{};

  HWINEVENTHOOK hookForeground_ = nullptr;
  HWINEVENTHOOK hookMinimize_ = nullptr;
  HWINEVENTHOOK hookLocation_ = nullptr;
  HWINEVENTHOOK hookLifecycle_ = nullptr;

  static WindowTracker* instance_;
};

}  // namespace fn_overlay
