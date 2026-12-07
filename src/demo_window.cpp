#include "demo_window.hpp"

#include <cstdio>
#include <string>

namespace fn_overlay {
namespace {

constexpr wchar_t kDemoClassName[] = L"FortniteDemoLobbyWindowClass";

}  // namespace

DemoWindow::~DemoWindow() {
  Destroy();
}

bool DemoWindow::Create(HINSTANCE hInstance, int width, int height) {
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = nullptr;
  wc.lpszClassName = kDemoClassName;
  RegisterClassExW(&wc);

  RECT rc{0, 0, width, height};
  AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);

  hwnd_ = CreateWindowExW(
      0,
      kDemoClassName,
      L"Fortnite  ",
      WS_OVERLAPPEDWINDOW | WS_VISIBLE,
      CW_USEDEFAULT,
      CW_USEDEFAULT,
      rc.right - rc.left,
      rc.bottom - rc.top,
      nullptr,
      nullptr,
      hInstance,
      this);

  if (!hwnd_) return false;
  ShowWindow(hwnd_, SW_SHOW);
  UpdateWindow(hwnd_);
  return true;
}

void DemoWindow::Destroy() {
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
  }
}

void DemoWindow::Paint(HDC hdc, const RECT& clientRc) {
  const int w = clientRc.right - clientRc.left;
  const int h = clientRc.bottom - clientRc.top;

  // Double buffer to avoid flicker
  HDC memDc = CreateCompatibleDC(hdc);
  HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
  HGDIOBJ oldBmp = SelectObject(memDc, bmp);

  // Fortnite Chapter 5/6 blue-teal atmospheric lobby backdrop
  HBRUSH bgBrush = CreateSolidBrush(RGB(17, 45, 96));
  FillRect(memDc, &clientRc, bgBrush);
  DeleteObject(bgBrush);

  // Simulated Lobby Floor Pedestal
  HBRUSH floorBrush = CreateSolidBrush(RGB(25, 68, 134));
  HGDIOBJ oldBrush = SelectObject(memDc, floorBrush);
  HPEN nullPen = static_cast<HPEN>(GetStockObject(NULL_PEN));
  HGDIOBJ oldPen = SelectObject(memDc, nullPen);
  Ellipse(memDc, w / 2 - 210, h - 220, w / 2 + 210, h - 105);

  // Simulated Character Silhouette in Center
  HBRUSH charBrush = CreateSolidBrush(RGB(42, 114, 198));
  SelectObject(memDc, charBrush);
  RoundRect(memDc, w / 2 - 58, h / 2 - 80, w / 2 + 58, h - 165, 28, 28);
  Ellipse(memDc, w / 2 - 36, h / 2 - 162, w / 2 + 36, h / 2 - 90);
  DeleteObject(charBrush);
  DeleteObject(floorBrush);

  const double scale = static_cast<double>(h) / 1080.0;
  auto sx = [scale](int px) { return static_cast<int>(px * scale); };

  // Simulated Top Navigation Labels (aligned beneath overlay SHOP trigger)
  SetBkMode(memDc, TRANSPARENT);
  HFONT navFont = CreateFontW(
      -sx(24), 0, 0, 0, FW_EXTRABOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  HGDIOBJ oldFont = SelectObject(memDc, navFont);

  SetTextColor(memDc, RGB(255, 255, 255));
  RECT rPlay{sx(170), sx(22), sx(236), sx(58)};
  DrawTextW(memDc, L"PLAY", -1, &rPlay, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  SetTextColor(memDc, RGB(195, 220, 255));
  RECT rLocker{sx(238), sx(22), sx(314), sx(58)};
  DrawTextW(memDc, L"LOCKER", -1, &rLocker, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  RECT rShop{sx(318), sx(22), sx(398), sx(58)};
  DrawTextW(memDc, L"SHOP", -1, &rShop, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  RECT rPasses{sx(404), sx(22), sx(494), sx(58)};
  DrawTextW(memDc, L"PASSES", -1, &rPasses, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Simulated Ready / Play Button on Bottom Left (to prove click-through works!)
  RECT readyBtn{sx(48), h - sx(150), sx(290), h - sx(60)};
  HBRUSH readyBrush = CreateSolidBrush(readyUp_ ? RGB(86, 224, 92) : RGB(247, 255, 25));
  FillRect(memDc, &readyBtn, readyBrush);
  DeleteObject(readyBrush);
  SetTextColor(memDc, RGB(12, 18, 30));
  DrawTextW(memDc, readyUp_ ? L"READY! (CLICK)" : L"PLAY (CLICK-THROUGH)", -1, &readyBtn,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Live Status Readout
  HFONT infoFont = CreateFontW(
      -18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  SelectObject(memDc, infoFont);
  SetTextColor(memDc, RGB(190, 220, 255));
  wchar_t status[256]{};
  swprintf_s(
      status,
      L"SIMULATED FORTNITE LOBBY (--demo) | Clicks passed through to game: %d | NumPad+: +1,000 | Shift+V: Control | F2: Shop",
      lobbyClicks_);
  RECT statusRc{24, h - 38, w - 24, h - 10};
  DrawTextW(memDc, status, -1, &statusRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);

  SelectObject(memDc, oldFont);
  DeleteObject(navFont);
  DeleteObject(infoFont);
  SelectObject(memDc, oldPen);
  SelectObject(memDc, oldBrush);
  SelectObject(memDc, oldBmp);
  DeleteObject(bmp);
  DeleteDC(memDc);
}

LRESULT CALLBACK DemoWindow::WndProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  DemoWindow* self = nullptr;
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
    self = static_cast<DemoWindow*>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->hwnd_ = hwnd;
  } else {
    self = reinterpret_cast<DemoWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }

  if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

  switch (msg) {
    case WM_LBUTTONDOWN:
      self->lobbyClicks_++;
      self->readyUp_ = !self->readyUp_;
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;

    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT rc{};
      GetClientRect(hwnd, &rc);
      self->Paint(hdc, rc);
      EndPaint(hwnd, &ps);
      return 0;
    }

    case WM_ERASEBKGND:
      return 1;

    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;

    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace fn_overlay
