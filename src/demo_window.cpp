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

  HDC memDc = CreateCompatibleDC(hdc);
  HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
  HGDIOBJ oldBmp = SelectObject(memDc, bmp);

  // Fortnite Infinite Item Shop deep blue atmospheric backdrop
  HBRUSH bgBrush = CreateSolidBrush(RGB(14, 34, 78));
  FillRect(memDc, &clientRc, bgBrush);
  DeleteObject(bgBrush);

  auto px = [w](double pct) { return static_cast<int>(w * pct / 100.0); };
  auto py = [h](double pct) { return static_cast<int>(h * pct / 100.0); };

  // Simulated Pedestal + Skin Centerpiece
  HBRUSH floorBrush = CreateSolidBrush(RGB(22, 56, 120));
  HGDIOBJ oldBrush = SelectObject(memDc, floorBrush);
  HPEN nullPen = static_cast<HPEN>(GetStockObject(NULL_PEN));
  HGDIOBJ oldPen = SelectObject(memDc, nullPen);
  Ellipse(memDc, w / 2 - px(14), h - py(24), w / 2 + px(14), h - py(10));

  HBRUSH charBrush = CreateSolidBrush(RGB(38, 102, 188));
  SelectObject(memDc, charBrush);
  RoundRect(memDc, w / 2 - px(4), py(32), w / 2 + px(4), h - py(17), 28, 28);
  Ellipse(memDc, w / 2 - px(2.5), py(21), w / 2 + px(2.5), py(31));
  DeleteObject(charBrush);
  DeleteObject(floorBrush);

  // Top Navigation Bar (matching Fortnite Infinite with animated-style purple/blue lobby strip)
  for (int y = 0; y < py(9.2); ++y) {
    const double t = static_cast<double>(y) / std::max(1, py(9.2));
    const BYTE r = static_cast<BYTE>(18 + 95 * (1.0 - t * 0.45));
    const BYTE g = static_cast<BYTE>(22 + 24 * t);
    const BYTE b = static_cast<BYTE>(75 + 150 * (1.0 - t * 0.2));
    RECT row{0, y, w, y + 1};
    HBRUSH rowBrush = CreateSolidBrush(RGB(r, g, b));
    FillRect(memDc, &row, rowBrush);
    DeleteObject(rowBrush);
  }

  SetBkMode(memDc, TRANSPARENT);
  HFONT navFont = CreateFontW(
      -std::max(14, py(2.1)), 0, 0, 0, FW_EXTRABOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  HGDIOBJ oldFont = SelectObject(memDc, navFont);

  const wchar_t* tabs[] = {L"PLAY", L"SEASON", L"LOCKER", L"SHOP", L"PASSES", L"QUESTS", L"V-BUCKS"};
  const double tabCenters[] = {12.0, 19.5, 27.5, 35.0, 42.5, 50.5, 81.0};
  for (int i = 0; i < 7; ++i) {
    const bool isShop = (i == 3);
    RECT r{px(tabCenters[i] - 3.6), py(2.8), px(tabCenters[i] + 3.6), py(7.2)};
    if (isShop) {
      HBRUSH pill = CreateSolidBrush(RGB(255, 255, 255));
      FillRect(memDc, &r, pill);
      DeleteObject(pill);
      SetTextColor(memDc, RGB(12, 18, 34));
    } else {
      SetTextColor(memDc, RGB(230, 240, 255));
    }
    DrawTextW(memDc, tabs[i], -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  }

  // Real bare Fortnite Infinite "[V] V-BUCKS" floating directly on the purple lobby background (no dark box)
  const int vbIconD = std::max(14, static_cast<int>(19.0 * h / 1080.0));
  const int vbIconX = px(85.8);
  const int vbIconY = py(3.6) + (py(3.2) - vbIconD) / 2;
  HBRUSH whiteCircle = CreateSolidBrush(RGB(255, 255, 255));
  SelectObject(memDc, whiteCircle);
  Ellipse(memDc, vbIconX, vbIconY, vbIconX + vbIconD, vbIconY + vbIconD);
  DeleteObject(whiteCircle);

  HFONT realVbFont = CreateFontW(
      -std::max(14, static_cast<int>(19.0 * h / 1080.0)), 0, 0, 0, FW_BLACK, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
      L"Segoe UI");
  SelectObject(memDc, realVbFont);
  SetTextColor(memDc, RGB(255, 255, 255));
  RECT realVbText{vbIconX + vbIconD + std::max(4, static_cast<int>(6.0 * h / 1080.0)),
                  py(3.6), px(92.4), py(6.8)};
  DrawTextW(memDc, L"V-BUCKS", -1, &realVbText, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  DeleteObject(realVbFont);

  // Circular Player Avatar to the right of V-Bucks
  HBRUSH avBrush = CreateSolidBrush(RGB(56, 152, 245));
  SelectObject(memDc, avBrush);
  const int avD = py(4.2);
  Ellipse(memDc, px(93.4), py(3.1), px(93.4) + avD, py(3.1) + avD);
  DeleteObject(avBrush);

  // Simulated Fortnite Item Detail Column on Left (for live OCR testing in --demo)
  HFONT tagFont = CreateFontW(
      -std::max(12, py(1.8)), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  SelectObject(memDc, tagFont);
  SetTextColor(memDc, RGB(102, 225, 255));
  RECT rTag{px(5.5), py(34.0), px(38.0), py(38.0)};
  DrawTextW(memDc, L"LEGENDARY OUTFIT", -1, &rTag, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  HFONT titleFont = CreateFontW(
      -std::max(24, py(4.8)), 0, 0, 0, FW_BLACK, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  SelectObject(memDc, titleFont);
  SetTextColor(memDc, RGB(255, 255, 255));
  RECT rTitle{px(5.5), py(38.5), px(42.0), py(47.0)};
  DrawTextW(memDc, L"OMEGA KNIGHT", -1, &rTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  HFONT priceFont = CreateFontW(
      -std::max(20, py(3.5)), 0, 0, 0, FW_EXTRABOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  SelectObject(memDc, priceFont);
  SetTextColor(memDc, RGB(240, 248, 255));
  RECT rPrice{px(5.5), py(52.0), px(28.0), py(58.5)};
  DrawTextW(memDc, L"1,500", -1, &rPrice, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  // Simulated Real PURCHASE & BUY AS A GIFT buttons aligned to default calibration coordinates
  RECT purchaseRc{px(5.5), py(61.5), px(24.0), py(67.7)};
  HBRUSH yellowBrush = CreateSolidBrush(RGB(247, 255, 25));
  FillRect(memDc, &purchaseRc, yellowBrush);
  DeleteObject(yellowBrush);
  SelectObject(memDc, navFont);
  SetTextColor(memDc, RGB(10, 14, 24));
  DrawTextW(memDc, L"PURCHASE", -1, &purchaseRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  RECT giftRc{px(5.5), py(68.8), px(24.0), py(74.2)};
  HBRUSH giftBrush = CreateSolidBrush(RGB(24, 62, 124));
  FillRect(memDc, &giftRc, giftBrush);
  DeleteObject(giftBrush);
  SetTextColor(memDc, RGB(255, 255, 255));
  DrawTextW(memDc, L"BUY AS A GIFT", -1, &giftRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Click-Through Proof Button (Center-Bottom)
  RECT readyBtn{px(36.0), h - py(15.0), px(64.0), h - py(7.0)};
  HBRUSH readyBrush = CreateSolidBrush(readyUp_ ? RGB(86, 224, 92) : RGB(36, 92, 168));
  FillRect(memDc, &readyBtn, readyBrush);
  DeleteObject(readyBrush);
  SetTextColor(memDc, readyUp_ ? RGB(10, 18, 28) : RGB(255, 255, 255));
  wchar_t status[256]{};
  swprintf_s(
      status,
      L"CLICK-THROUGH TEST (%d) | F9: CALIBRATE | F3: PURCHASE | F4: GIFT | SHIFT+V: DRAWER",
      lobbyClicks_);
  RECT statusRc{24, h - 38, w - 24, h - 10};
  DrawTextW(memDc, readyUp_ ? L"CLICK PASSED THROUGH!" : L"CLICK HERE TO TEST PASS-THROUGH", -1,
            &readyBtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  HFONT infoFont = CreateFontW(
      -16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  SelectObject(memDc, infoFont);
  SetTextColor(memDc, RGB(180, 212, 255));
  DrawTextW(memDc, status, -1, &statusRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);

  SelectObject(memDc, oldFont);
  DeleteObject(navFont);
  DeleteObject(tagFont);
  DeleteObject(titleFont);
  DeleteObject(priceFont);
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
