#pragma once

#include <Windows.h>
#include <functional>
#include <string>

namespace fn_overlay {

class OverlayWindow {
 public:
  static constexpr UINT kTrayCallbackMsg = WM_APP + 42;
  static constexpr UINT kOcrCompleteMsg = WM_APP + 43;
  static constexpr UINT kScreenDetectCompleteMsg = WM_APP + 44;
  static constexpr UINT kTrayExitCmd = 4001;

  using MouseCallback = std::function<void(UINT msg, WPARAM wParam, LPARAM lParam)>;
  using HotkeyCallback = std::function<void(int hotkeyId)>;
  using TimerCallback = std::function<void(UINT_PTR timerId)>;
  using CursorProvider = std::function<HCURSOR()>;
  using CommandCallback = std::function<void(UINT cmdId)>;
  using FocusCallback = std::function<void()>;
  using AppMessageCallback = std::function<void(UINT msg, WPARAM wParam, LPARAM lParam)>;

  OverlayWindow() = default;
  ~OverlayWindow();

  OverlayWindow(const OverlayWindow&) = delete;
  OverlayWindow& operator=(const OverlayWindow&) = delete;

  bool Create(
      HINSTANCE hInstance,
      bool createTrayIcon,
      MouseCallback onMouse,
      HotkeyCallback onHotkey,
      TimerCallback onTimer,
      CursorProvider getCursor,
      CommandCallback onCommand,
      FocusCallback onFocus = nullptr,
      AppMessageCallback onAppMessage = nullptr);

  void Destroy();
  void SyncToRect(const RECT& screenClientRect, bool show, bool wantTopMost = true);
  void EnsureTopMostAbove(HWND targetHwnd, bool wantTopMost = true) noexcept;
  void AddTrayIcon();
  void RemoveTrayIcon();

  HWND Hwnd() const noexcept { return hwnd_; }
  int Width() const noexcept { return width_; }
  int Height() const noexcept { return height_; }
  bool IsOverlayVisible() const noexcept { return visible_; }

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
  LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
  void ShowTrayContextMenu();

  HINSTANCE hInstance_ = nullptr;
  HWND hwnd_ = nullptr;
  bool trayEnabled_ = false;
  bool trayAdded_ = false;
  bool trackingMouseLeave_ = false;
  bool capturingMouse_ = false;
  bool visible_ = false;
  int width_ = 1280;
  int height_ = 720;

  MouseCallback onMouse_;
  HotkeyCallback onHotkey_;
  TimerCallback onTimer_;
  CursorProvider getCursor_;
  CommandCallback onCommand_;
  FocusCallback onFocus_;
  AppMessageCallback onAppMessage_;
};

}  // namespace fn_overlay
