#pragma once

#include <Windows.h>

namespace fn_overlay {

// Optional simulated Fortnite Lobby window triggered ONLY via `--demo` CLI flag
// so overlay attachment, click-through, and UI interactions can be tested without
// the live game installed.
class DemoWindow {
 public:
  DemoWindow() = default;
  ~DemoWindow();

  DemoWindow(const DemoWindow&) = delete;
  DemoWindow& operator=(const DemoWindow&) = delete;

  bool Create(HINSTANCE hInstance, int width = 1600, int height = 900);
  void Destroy();

  HWND Hwnd() const noexcept { return hwnd_; }
  int LobbyClicks() const noexcept { return lobbyClicks_; }

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
  void Paint(HDC hdc, const RECT& clientRc);

  HWND hwnd_ = nullptr;
  int lobbyClicks_ = 0;
  bool readyUp_ = false;
};

}  // namespace fn_overlay
