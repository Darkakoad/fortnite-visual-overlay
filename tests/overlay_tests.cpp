#include <Windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../src/app_controller.hpp"
#include "../src/hit_test.hpp"
#include "../src/hotkey_manager.hpp"
#include "../src/overlay_window.hpp"
#include "../src/window_tracker.hpp"

namespace {

int gPassed = 0;
int gFailed = 0;

#define CHECK(expr)                                                                  \
  do {                                                                               \
    if (!(expr)) {                                                                   \
      std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #expr);         \
      ++gFailed;                                                                     \
    } else {                                                                         \
      ++gPassed;                                                                     \
    }                                                                                \
  } while (0)

void TestHitTestPlayAndShopModes() {
  fn_overlay::HitRegionState state{};
  state.mode = fn_overlay::OverlayMode::Play;
  state.dpr = 1.0;
  state.viewportWidth = 1920.0;
  state.viewportHeight = 1080.0;
  state.hostClientWidth = 1920;
  state.hostClientHeight = 1080;
  state.vbucks = {1630.0f, 20.0f, 114.0f, 38.0f, true};
  state.shopTab = {316.0f, 18.0f, 86.0f, 42.0f, true};
  state.drawer = {1588.0f, 800.0f, 312.0f, 260.0f, true};
  state.drawerOpen = false;
  state.toastVisible = false;

  CHECK(fn_overlay::ShouldPassThrough(state, POINT{960, 540}) == true);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{1650, 35}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{350, 35}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{1700, 900}) == true);

  {
    const auto center = fn_overlay::EvaluateHitTest(state, POINT{960, 540});
    CHECK(center.passThrough == true);
    CHECK(center.wantNoActivate == true);

    const auto vb = fn_overlay::EvaluateHitTest(state, POINT{1650, 35});
    CHECK(vb.passThrough == false);
    CHECK(vb.wantNoActivate == true);

    const auto shop = fn_overlay::EvaluateHitTest(state, POINT{350, 35});
    CHECK(shop.passThrough == false);
    CHECK(shop.wantNoActivate == false);
  }

  state.toast = {700.0f, 86.0f, 400.0f, 64.0f, true};
  state.toastVisible = true;
  {
    const auto toastHit = fn_overlay::EvaluateHitTest(state, POINT{900, 110});
    CHECK(toastHit.passThrough == false);
    CHECK(toastHit.wantNoActivate == true);
  }
  state.toastVisible = false;

  state.drawerOpen = true;
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{1700, 900}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{960, 540}) == true);
  CHECK(fn_overlay::EvaluateHitTest(state, POINT{1700, 900}).wantNoActivate == false);
  CHECK(fn_overlay::EvaluateHitTest(state, POINT{960, 540}).wantNoActivate == false);

  state.mode = fn_overlay::OverlayMode::Shop;
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{960, 540}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{50, 50}) == false);
  CHECK(fn_overlay::EvaluateHitTest(state, POINT{960, 540}).wantNoActivate == false);
  CHECK(fn_overlay::EvaluateHitTest(state, POINT{50, 50}).wantNoActivate == false);
}

void TestOverlayWindowFocusAndMouseActivate() {
  HINSTANCE hInst = GetModuleHandleW(nullptr);
  int focusCount = 0;
  int mouseLeaveCount = 0;
  fn_overlay::OverlayWindow win;
  CHECK(win.Create(
      hInst,
      false,
      [&mouseLeaveCount](UINT msg, WPARAM, LPARAM) {
        if (msg == WM_MOUSELEAVE) {
          ++mouseLeaveCount;
        }
      },
      nullptr,
      nullptr,
      nullptr,
      nullptr,
      [&focusCount]() { ++focusCount; }) == true);
  CHECK(win.Hwnd() != nullptr);

  // Initial style has WS_EX_NOACTIVATE -> WM_MOUSEACTIVATE returns MA_NOACTIVATE
  CHECK(SendMessageW(win.Hwnd(), WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE);

  // Clearing WS_EX_NOACTIVATE -> WM_MOUSEACTIVATE returns MA_ACTIVATE
  const LONG_PTR ex = GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE);
  SetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE, ex & ~static_cast<LONG_PTR>(WS_EX_NOACTIVATE));
  CHECK(SendMessageW(win.Hwnd(), WM_MOUSEACTIVATE, 0, 0) == MA_ACTIVATE);

  // WM_SETFOCUS triggers onFocus callback
  SendMessageW(win.Hwnd(), WM_SETFOCUS, 0, 0);
  CHECK(focusCount == 1);

  // Normal button down -> button up must NOT trigger WM_MOUSELEAVE via WM_CAPTURECHANGED
  SendMessageW(win.Hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 10));
  SendMessageW(win.Hwnd(), WM_LBUTTONUP, 0, MAKELPARAM(10, 10));
  CHECK(mouseLeaveCount == 0);

  // External capture loss while button held must forward WM_MOUSELEAVE to break stuck holds
  SendMessageW(win.Hwnd(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(10, 10));
  SendMessageW(win.Hwnd(), WM_CAPTURECHANGED, 0, 0);
  CHECK(mouseLeaveCount == 1);

  win.Destroy();
}

bool IsWindowAbove(HWND upper, HWND lower, int maxSteps = 512) noexcept {
  HWND cur = GetWindow(lower, GW_HWNDPREV);
  int steps = 0;
  while (cur && steps < maxSteps) {
    if (cur == upper) {
      return true;
    }
    cur = GetWindow(cur, GW_HWNDPREV);
    ++steps;
  }
  return false;
}

void TestEnsureTopMostAboveDeepZOrder() {
  HINSTANCE hInst = GetModuleHandleW(nullptr);
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = DefWindowProcW;
  wc.hInstance = hInst;
  wc.lpszClassName = L"FortniteZOrderDummyClass";
  RegisterClassExW(&wc);

  HWND targetHwnd = CreateWindowExW(
      0, wc.lpszClassName, L"ZTarget", WS_POPUP | WS_VISIBLE,
      10, 10, 400, 300, nullptr, nullptr, hInst, nullptr);
  CHECK(targetHwnd != nullptr);

  fn_overlay::OverlayWindow overlay;
  CHECK(overlay.Create(hInst, false, nullptr, nullptr, nullptr, nullptr, nullptr) == true);
  overlay.SyncToRect(RECT{10, 10, 410, 310}, true);

  // Create 85 intermediate topmost windows (>64, <256) stacked below overlayHwnd
  std::vector<HWND> dummies;
  dummies.reserve(85);
  for (int i = 0; i < 85; ++i) {
    HWND d = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"ZDummy", WS_POPUP | WS_VISIBLE,
        10, 10, 20, 20, nullptr, nullptr, hInst, nullptr);
    if (d) {
      dummies.push_back(d);
    }
  }
  CHECK(dummies.size() == 85);

  // Place overlay at the top of the topmost band so 85 topmost windows sit between target and overlay
  SetWindowPos(overlay.Hwnd(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

  // Move one unrelated topmost window above overlay, then put overlay right behind it to observe whether
  // EnsureTopMostAbove leaves overlay's existing Z-order untouched (found within 256 steps)
  HWND topMarker = CreateWindowExW(
      WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
      wc.lpszClassName, L"TopMarker", WS_POPUP | WS_VISIBLE,
      10, 10, 20, 20, nullptr, nullptr, hInst, nullptr);
  CHECK(topMarker != nullptr);
  SetWindowPos(overlay.Hwnd(), topMarker, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

  overlay.EnsureTopMostAbove(targetHwnd);
  // If walk cap were 64, overlay (>85 above target) would be missed and re-promoted above topMarker!
  // With cap 256, overlay is found above target and stays right below topMarker.
  CHECK(GetWindow(topMarker, GW_HWNDNEXT) == overlay.Hwnd());
  CHECK(IsWindowAbove(overlay.Hwnd(), targetHwnd));

  // Case 2: target itself becomes TOPMOST above overlay while overlay still has WS_EX_TOPMOST
  SetWindowPos(targetHwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  SetWindowPos(overlay.Hwnd(), targetHwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  CHECK(!IsWindowAbove(overlay.Hwnd(), targetHwnd));
  overlay.EnsureTopMostAbove(targetHwnd);
  CHECK(IsWindowAbove(overlay.Hwnd(), targetHwnd));

  // Case 3: push overlay non-topmost below targetHwnd; EnsureTopMostAbove restores HWND_TOPMOST above topMarker & target
  SetWindowPos(targetHwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  SetWindowPos(overlay.Hwnd(), HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  SetWindowPos(overlay.Hwnd(), targetHwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  overlay.EnsureTopMostAbove(targetHwnd);
  CHECK((GetWindowLongPtrW(overlay.Hwnd(), GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
  CHECK(IsWindowAbove(overlay.Hwnd(), topMarker));
  CHECK(IsWindowAbove(overlay.Hwnd(), targetHwnd));

  DestroyWindow(topMarker);
  for (HWND d : dummies) {
    DestroyWindow(d);
  }
  overlay.Destroy();
  DestroyWindow(targetHwnd);
}

void TestHitTestHookLeaveAndPrepareActivation() {
  HINSTANCE hInst = GetModuleHandleW(nullptr);
  fn_overlay::OverlayWindow win;
  CHECK(win.Create(hInst, false, nullptr, nullptr, nullptr, nullptr, nullptr) == true);
  win.SyncToRect(RECT{0, 0, 1920, 1080}, true);

  int leaveCount = 0;
  POINT cursor{960, 540};
  fn_overlay::HitTestHook hook;
  hook.SetCursorProvider([&cursor](POINT& out) {
    out = cursor;
    return true;
  });
  hook.Start(win.Hwnd(), [&leaveCount]() { ++leaveCount; });
  hook.SetOverlayVisible(true);
  hook.SetHostClientSize(1920, 1080);
  hook.UpdateHitRectsFromJson(
      R"({"type":"hitRects","dpr":1,"viewportWidth":1920,"viewportHeight":1080,)"
      R"("vbucks":{"x":1630,"y":20,"width":114,"height":38},)"
      R"("shopTab":{"x":316,"y":18,"width":86,"height":42},"drawer":null,"toast":null})");

  // Hover vbucks -> transparent OFF, noactivate ON
  cursor = POINT{1650, 35};
  hook.EvaluateCursorNow();
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_TRANSPARENT) == 0);
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_NOACTIVATE) != 0);

  // Leave vbucks to center -> transparent ON, onLeave callback fires once
  cursor = POINT{960, 540};
  hook.EvaluateCursorNow();
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0);
  CHECK(leaveCount == 1);

  // PrepareForForegroundActivation clears WS_EX_NOACTIVATE
  hook.PrepareForForegroundActivation();
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_NOACTIVATE) == 0);

  hook.Stop();
  win.Destroy();
}

void TestHitTestFractionalDpiScalingAndJsonParsing() {
  fn_overlay::HitRegionState state{};
  state.hostClientWidth = 2880;
  state.hostClientHeight = 1620;

  const char* json =
      R"({"type":"hitRects","dpr":1.5,"viewportWidth":1920,"viewportHeight":1080,)"
      R"("vbucks":{"x":1630,"y":20,"width":114,"height":38},)"
      R"("shopTab":{"x":316,"y":18,"width":86,"height":42},)"
      R"("drawer":null,"toast":null})";

  CHECK(fn_overlay::ParseHitRectsJson(json, state) == true);
  CHECK(state.vbucks.valid == true);
  CHECK(state.shopTab.valid == true);
  CHECK(state.drawer.valid == false);
  CHECK(state.toastVisible == false);

  CHECK(fn_overlay::ShouldPassThrough(state, POINT{2500, 50}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{2000, 500}) == true);
  CHECK(fn_overlay::ParseHitRectsJson("not-json", state) == false);
}

void TestWindowFilteringAndForegroundLogic() {
  using fn_overlay::IsAllowedForegroundProcess;
  using fn_overlay::IsCandidateTargetWindowAttributes;

  CHECK(IsCandidateTargetWindowAttributes(true, false, false, false, 1920, 1080) == true);
  CHECK(IsCandidateTargetWindowAttributes(false, false, false, false, 1920, 1080) == false);
  CHECK(IsCandidateTargetWindowAttributes(true, true, false, false, 1920, 1080) == false);
  CHECK(IsCandidateTargetWindowAttributes(true, false, true, false, 1920, 1080) == false);
  CHECK(IsCandidateTargetWindowAttributes(true, false, false, true, 1920, 1080) == false);
  CHECK(IsCandidateTargetWindowAttributes(true, false, false, false, 200, 150) == false);

  HWND hTarget = reinterpret_cast<HWND>(0x1000);
  HWND hOverlay = reinterpret_cast<HWND>(0x2000);
  HWND hOther = reinterpret_cast<HWND>(0x3000);

  CHECK(IsAllowedForegroundProcess(hTarget, 100, hTarget, 100, hOverlay, true) == true);
  CHECK(IsAllowedForegroundProcess(hOverlay, 200, hTarget, 100, hOverlay, true) == true);
  CHECK(IsAllowedForegroundProcess(hOther, 300, hTarget, 100, hOverlay, true) == false);
  // Explicit-HWND mode must reject unrelated window even if same PID
  CHECK(IsAllowedForegroundProcess(hOther, 100, hTarget, 100, hOverlay, false) == false);

  CHECK(fn_overlay::EqualsIgnoreCase(
      fn_overlay::ExtractFileName(L"C:\\Program Files\\Epic Games\\Fortnite\\FortniteGame\\Binaries\\Win64\\FortniteClient-Win64-Shipping.exe"),
      L"fortniteclient-win64-shipping.exe"));
}

bool DecodePngRgba(const std::string& pngBytes, UINT& outW, UINT& outH, std::vector<BYTE>& outRgba) {
  using Microsoft::WRL::ComPtr;
  ComPtr<IWICImagingFactory> factory;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&factory)))) {
    return false;
  }
  ComPtr<IWICStream> stream;
  if (FAILED(factory->CreateStream(&stream))) return false;
  if (FAILED(stream->InitializeFromMemory(
          reinterpret_cast<WICInProcPointer>(const_cast<char*>(pngBytes.data())),
          static_cast<DWORD>(pngBytes.size())))) {
    return false;
  }
  ComPtr<IWICBitmapDecoder> decoder;
  if (FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand,
                                              &decoder))) {
    return false;
  }
  ComPtr<IWICBitmapFrameDecode> frame;
  if (FAILED(decoder->GetFrame(0, &frame))) return false;
  if (FAILED(frame->GetSize(&outW, &outH))) return false;

  ComPtr<IWICFormatConverter> converter;
  if (FAILED(factory->CreateFormatConverter(&converter))) return false;
  if (FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                                   WICBitmapDitherTypeNone, nullptr, 0.0,
                                   WICBitmapPaletteTypeCustom))) {
    return false;
  }
  outRgba.resize(static_cast<size_t>(outW) * outH * 4);
  return SUCCEEDED(converter->CopyPixels(
      nullptr, outW * 4, static_cast<UINT>(outRgba.size()), outRgba.data()));
}

void PumpMessagesFor(DWORD ms) {
  const DWORD start = GetTickCount();
  MSG msg{};
  while (GetTickCount() - start < ms) {
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    Sleep(10);
  }
}

template <typename Pred>
bool WaitUntil(DWORD maxMs, Pred pred) {
  const DWORD start = GetTickCount();
  while (GetTickCount() - start < maxMs) {
    if (pred()) return true;
    PumpMessagesFor(25);
  }
  return pred();
}

std::wstring QueryDomText(fn_overlay::AppController& controller, const wchar_t* selector) {
  std::wstring out;
  bool done = false;
  std::wstring script = L"document.querySelector('";
  script += selector;
  script += L"')?.textContent ?? ''";
  if (!controller.ExecuteScriptForTest(script, [&](HRESULT, std::wstring res) {
        out = std::move(res);
        done = true;
      })) {
    return {};
  }
  WaitUntil(1500, [&]() { return done; });
  return out;
}

void TestLiveWin32OverlayAttachmentAndTransparency() {
  HINSTANCE hInst = GetModuleHandleW(nullptr);

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> LRESULT {
    if (msg == WM_PAINT) {
      PAINTSTRUCT ps{};
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT rc{};
      GetClientRect(hwnd, &rc);
      HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
      FillRect(hdc, &rc, red);
      DeleteObject(red);
      EndPaint(hwnd, &ps);
      return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  };
  wc.hInstance = hInst;
  wc.lpszClassName = L"FortniteTestTargetRedClass";
  RegisterClassExW(&wc);

  RECT wr{0, 0, 1280, 720};
  AdjustWindowRectEx(&wr, WS_OVERLAPPEDWINDOW, FALSE, 0);
  HWND targetHwnd = CreateWindowExW(
      0,
      wc.lpszClassName,
      L"FortniteTestTargetWindow",
      WS_OVERLAPPEDWINDOW | WS_VISIBLE,
      80,
      80,
      wr.right - wr.left,
      wr.bottom - wr.top,
      nullptr,
      nullptr,
      hInst,
      nullptr);
  CHECK(targetHwnd != nullptr);

  HWND unrelatedHwnd = CreateWindowExW(
      0,
      wc.lpszClassName,
      L"UnrelatedApp",
      WS_OVERLAPPEDWINDOW,
      120,
      120,
      400,
      300,
      nullptr,
      nullptr,
      hInst,
      nullptr);
  CHECK(unrelatedHwnd != nullptr);

  UpdateWindow(targetHwnd);
  PumpMessagesFor(100);

  HWND simulatedFg = targetHwnd;

  fn_overlay::AppOptions opts{};
  opts.enableTray = false;
  opts.demoMode = false;
  opts.targetSpec.explicitHwnd = targetHwnd;
  opts.targetSpec.processName.clear();
  opts.targetSpec.foregroundProvider = [&simulatedFg]() { return simulatedFg; };

  fn_overlay::AppController controller;
  CHECK(controller.Initialize(hInst, opts) == true);

  // Allow WebView2 async init + React mount + hitRects message to settle (up to 8s on cold start)
  for (int i = 0; i < 80; ++i) {
    PumpMessagesFor(100);
    if (controller.IsUiReady() && controller.CurrentHitState().vbucks.valid) {
      break;
    }
  }

  HWND overlayHwnd = controller.OverlayHwnd();
  CHECK(overlayHwnd != nullptr);
  CHECK(controller.IsUiReady() == true);
  CHECK(controller.CurrentHitState().vbucks.valid == true);
  CHECK(controller.CurrentHitState().shopTab.valid == true);
  CHECK(IsWindowVisible(overlayHwnd) != FALSE);

  // Verify required Win32 styles & initialized layered alpha
  const LONG_PTR style = GetWindowLongPtrW(overlayHwnd, GWL_STYLE);
  const LONG_PTR exStyle = GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE);
  CHECK((style & WS_POPUP) != 0);
  CHECK((exStyle & WS_EX_LAYERED) != 0);
  CHECK((exStyle & WS_EX_TOOLWINDOW) != 0);

  COLORREF crKey = 0;
  BYTE bAlpha = 0;
  DWORD lwaFlags = 0;
  CHECK(GetLayeredWindowAttributes(overlayHwnd, &crKey, &bAlpha, &lwaFlags) != FALSE);
  CHECK(bAlpha == 255);
  CHECK((lwaFlags & LWA_ALPHA) != 0);

  // Verify exact client coordinate sync
  RECT targetClient{};
  GetClientRect(targetHwnd, &targetClient);
  POINT targetTL{targetClient.left, targetClient.top};
  POINT targetBR{targetClient.right, targetClient.bottom};
  ClientToScreen(targetHwnd, &targetTL);
  ClientToScreen(targetHwnd, &targetBR);

  RECT overlayClient{};
  GetClientRect(overlayHwnd, &overlayClient);
  POINT overlayTL{overlayClient.left, overlayClient.top};
  POINT overlayBR{overlayClient.right, overlayClient.bottom};
  ClientToScreen(overlayHwnd, &overlayTL);
  ClientToScreen(overlayHwnd, &overlayBR);

  CHECK(overlayTL.x == targetTL.x);
  CHECK(overlayTL.y == targetTL.y);
  CHECK(overlayBR.x == targetBR.x);
  CHECK(overlayBR.y == targetBR.y);

  // Test smart hit-testing with deterministic virtual cursor provider
  POINT virtualCursor{0, 0};
  controller.SetCursorProviderForTest([&virtualCursor](POINT& out) {
    out = virtualCursor;
    return true;
  });

  const int centerX = (targetTL.x + targetBR.x) / 2;
  const int centerY = (targetTL.y + targetBR.y) / 2;
  virtualCursor = POINT{centerX, centerY};
  PumpMessagesFor(80);
  const LONG_PTR centerExStyle = GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE);
  CHECK((centerExStyle & WS_EX_TRANSPARENT) != 0);
  CHECK((centerExStyle & WS_EX_NOACTIVATE) != 0);
  HWND hitAtCenter = WindowFromPoint(POINT{centerX, centerY});
  std::printf("[LiveWin32] Center (%d,%d): WindowFromPoint=%p (target=%p, overlay=%p)\n",
              centerX, centerY, hitAtCenter, targetHwnd, overlayHwnd);
  CHECK(hitAtCenter == targetHwnd);

  // Move cursor onto exact reported V-Bucks rect from React!
  const RECT vbRect = fn_overlay::ToPhysicalClientRect(
      controller.CurrentHitState(), controller.CurrentHitState().vbucks, 0);
  const int vbX = targetTL.x + (vbRect.left + vbRect.right) / 2;
  const int vbY = targetTL.y + (vbRect.top + vbRect.bottom) / 2;
  virtualCursor = POINT{vbX, vbY};
  PumpMessagesFor(80);
  const LONG_PTR vbExStyle = GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE);
  HWND hitAtVBucks = WindowFromPoint(POINT{vbX, vbY});
  std::printf("[LiveWin32] V-Bucks (%d,%d): WS_EX_TRANSPARENT=%s, WindowFromPoint=%p (overlay=%p)\n",
              vbX, vbY, (vbExStyle & WS_EX_TRANSPARENT) ? "ON" : "OFF", hitAtVBucks, overlayHwnd);
  CHECK((vbExStyle & WS_EX_TRANSPARENT) == 0);
  CHECK((vbExStyle & WS_EX_NOACTIVATE) != 0);
  CHECK(SendMessageW(overlayHwnd, WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE);
  CHECK(hitAtVBucks == overlayHwnd);

  // Clear any prior persisted state and verify live right-click & double-click on V-Bucks coin while WS_EX_NOACTIVATE is set
  bool cleared = false;
  CHECK(controller.ExecuteScriptForTest(L"localStorage.clear(); location.reload();",
                                        [&](HRESULT, std::wstring) { cleared = true; }) == true);
  WaitUntil(1500, [&]() { return cleared; });
  PumpMessagesFor(300);
  CHECK(WaitUntil(4000, [&]() {
          return QueryDomText(controller, L"[data-testid=\"vbucks-amount\"]") == L"\"1,250\"" &&
                 controller.CurrentHitState().vbucks.valid;
        }) == true);

  const RECT vbCoinHit = fn_overlay::ToPhysicalClientRect(
      controller.CurrentHitState(), controller.CurrentHitState().vbucks, 0);
  const int coinClientX = vbCoinHit.left + 16;
  const int coinClientY = (vbCoinHit.top + vbCoinHit.bottom) / 2;
  virtualCursor = POINT{targetTL.x + coinClientX, targetTL.y + coinClientY};
  PumpMessagesFor(60);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE) != 0);
  const LPARAM lpCoin = MAKELPARAM(coinClientX, coinClientY);
  SendMessageW(overlayHwnd, WM_MOUSEMOVE, 0, lpCoin);
  SendMessageW(overlayHwnd, WM_RBUTTONDOWN, MK_RBUTTON, lpCoin);
  SendMessageW(overlayHwnd, WM_RBUTTONUP, 0, lpCoin);
  CHECK(WaitUntil(2000, [&]() {
          return QueryDomText(controller, L"[data-testid=\"vbucks-amount\"]") == L"\"4,050\"";
        }) == true);

  SendMessageW(overlayHwnd, WM_LBUTTONDOWN, MK_LBUTTON, lpCoin);
  SendMessageW(overlayHwnd, WM_LBUTTONUP, 0, lpCoin);
  SendMessageW(overlayHwnd, WM_LBUTTONDBLCLK, MK_LBUTTON, lpCoin);
  SendMessageW(overlayHwnd, WM_LBUTTONUP, 0, lpCoin);
  CHECK(WaitUntil(2000, [&]() {
          return QueryDomText(controller, L"[data-testid=\"vbucks-amount\"]") == L"\"6,850\"";
        }) == true);

  // Move cursor onto exact reported SHOP tab trigger from React and click to open Shop
  const RECT shopRect = fn_overlay::ToPhysicalClientRect(
      controller.CurrentHitState(), controller.CurrentHitState().shopTab, 0);
  const int shopX = targetTL.x + (shopRect.left + shopRect.right) / 2;
  const int shopY = targetTL.y + (shopRect.top + shopRect.bottom) / 2;
  virtualCursor = POINT{shopX, shopY};
  PumpMessagesFor(80);
  const LONG_PTR shopExStyle = GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE);
  HWND hitAtShop = WindowFromPoint(POINT{shopX, shopY});
  std::printf("[LiveWin32] SHOP (%d,%d): WS_EX_TRANSPARENT=%s, WindowFromPoint=%p (overlay=%p)\n",
              shopX, shopY, (shopExStyle & WS_EX_TRANSPARENT) ? "ON" : "OFF", hitAtShop, overlayHwnd);
  CHECK((shopExStyle & WS_EX_TRANSPARENT) == 0);
  CHECK((shopExStyle & WS_EX_NOACTIVATE) == 0);
  CHECK(SendMessageW(overlayHwnd, WM_MOUSEACTIVATE, 0, 0) == MA_ACTIVATE);
  CHECK(hitAtShop == overlayHwnd);

  const LPARAM lpShop = MAKELPARAM((shopRect.left + shopRect.right) / 2, (shopRect.top + shopRect.bottom) / 2);
  SendMessageW(overlayHwnd, WM_MOUSEMOVE, 0, lpShop);
  SendMessageW(overlayHwnd, WM_LBUTTONDOWN, MK_LBUTTON, lpShop);
  SendMessageW(overlayHwnd, WM_LBUTTONUP, 0, lpShop);
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Shop;
        }) == true);
  // Return to PLAY via F2 hotkey
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyToggleShop);
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Play;
        }) == true);

  // Toggle Shift+V drawer in PLAY mode -> drawer rect becomes interactive while center stays click-through
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyToggleDrawer);
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().drawerOpen && controller.CurrentHitState().drawer.valid;
        }) == true);
  const RECT drawerRect = fn_overlay::ToPhysicalClientRect(
      controller.CurrentHitState(), controller.CurrentHitState().drawer, 0);
  virtualCursor = POINT{targetTL.x + (drawerRect.left + drawerRect.right) / 2,
                        targetTL.y + (drawerRect.top + drawerRect.bottom) / 2};
  PumpMessagesFor(80);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_TRANSPARENT) == 0);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE) == 0);
  virtualCursor = POINT{centerX, centerY};
  PumpMessagesFor(80);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE) == 0);
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyToggleDrawer);
  CHECK(WaitUntil(2000, [&]() { return !controller.CurrentHitState().drawerOpen; }) == true);
  PumpMessagesFor(60);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE) != 0);

  // Verify PLAY mode transparency via CapturePreview PNG alpha channel:
  // Center must have alpha == 0 (completely transparent over Fortnite),
  // while V-Bucks pill must have opaque/translucent pixels (alpha > 100)!
  bool playPreviewDone = false;
  HRESULT playPreviewHr = E_FAIL;
  std::string playPngBytes;
  CHECK(controller.CapturePreviewPng([&](HRESULT hr, std::string bytes) {
    playPreviewDone = true;
    playPreviewHr = hr;
    playPngBytes = std::move(bytes);
  }) == true);
  for (int i = 0; i < 30 && !playPreviewDone; ++i) {
    PumpMessagesFor(50);
  }
  CHECK(playPreviewDone == true && SUCCEEDED(playPreviewHr));
  UINT pw = 0, ph = 0;
  std::vector<BYTE> rgba;
  CHECK(DecodePngRgba(playPngBytes, pw, ph, rgba) == true);
  if (pw > 0 && ph > 0) {
    const size_t centerIdx = (static_cast<size_t>(ph / 2) * pw + (pw / 2)) * 4;
    const BYTE centerAlpha = rgba[centerIdx + 3];

    const UINT vbImgX = static_cast<UINT>((vbRect.left + vbRect.right) / 2);
    const UINT vbImgY = static_cast<UINT>((vbRect.top + vbRect.bottom) / 2);
    const size_t vbIdx = (static_cast<size_t>(vbImgY) * pw + vbImgX) * 4;
    const BYTE vbAlpha = rgba[vbIdx + 3];
    std::printf("[LiveWin32] Play PNG (%ux%u) centerAlpha=%u vbucksAlpha=%u\n",
                pw, ph, centerAlpha, vbAlpha);
    CHECK(centerAlpha == 0);
    CHECK(vbAlpha > 100);
  }

  // Toggle Shop via F2 hotkey action and verify full-screen capture (WS_EX_TRANSPARENT OFF everywhere)
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyAdd1000);
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyToggleShop);
  virtualCursor = POINT{centerX, centerY};
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Shop;
        }) == true);
  PumpMessagesFor(60);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_TRANSPARENT) == 0);
  CHECK(WindowFromPoint(POINT{centerX, centerY}) == overlayHwnd);

  // CapturePreview PNG check: verifies WebView2 rendered non-empty valid PNG frame
  bool previewDone = false;
  HRESULT previewHr = E_FAIL;
  std::string pngBytes;
  CHECK(controller.CapturePreviewPng([&](HRESULT hr, std::string bytes) {
    previewDone = true;
    previewHr = hr;
    pngBytes = std::move(bytes);
  }) == true);
  WaitUntil(2500, [&]() { return previewDone; });
  std::printf("[LiveWin32] CapturePreview hr=0x%08lx bytes=%zu\n",
              static_cast<unsigned long>(previewHr), pngBytes.size());
  CHECK(previewDone == true);
  CHECK(SUCCEEDED(previewHr));
  CHECK(pngBytes.size() > 1000);
  CHECK(pngBytes.size() >= 8 && pngBytes[1] == 'P' && pngBytes[2] == 'N' && pngBytes[3] == 'G');

  // Toggle back to PLAY and verify click-through restores at center
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyToggleShop);
  virtualCursor = POINT{centerX, centerY};
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Play;
        }) == true);
  PumpMessagesFor(60);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0);

  // Minimize target hides overlay; restore shows it
  ShowWindow(targetHwnd, SW_MINIMIZE);
  controller.RefreshTracker();
  PumpMessagesFor(150);
  CHECK(IsWindowVisible(overlayHwnd) == FALSE);

  ShowWindow(targetHwnd, SW_RESTORE);
  controller.RefreshTracker();
  PumpMessagesFor(150);
  CHECK(IsWindowVisible(overlayHwnd) != FALSE);

  // Focus loss hides overlay; returning focus shows it
  simulatedFg = unrelatedHwnd;
  controller.RefreshTracker();
  PumpMessagesFor(150);
  CHECK(IsWindowVisible(overlayHwnd) == FALSE);

  simulatedFg = targetHwnd;
  controller.RefreshTracker();
  PumpMessagesFor(150);
  CHECK(IsWindowVisible(overlayHwnd) != FALSE);

  controller.Shutdown();
  DestroyWindow(unrelatedHwnd);
  DestroyWindow(targetHwnd);
}

}  // namespace

int main() {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  TestHitTestPlayAndShopModes();
  TestHitTestFractionalDpiScalingAndJsonParsing();
  TestWindowFilteringAndForegroundLogic();
  TestOverlayWindowFocusAndMouseActivate();
  TestEnsureTopMostAboveDeepZOrder();
  TestHitTestHookLeaveAndPrepareActivation();
  TestLiveWin32OverlayAttachmentAndTransparency();

  CoUninitialize();

  std::printf("Tests finished: %d passed, %d failed\n", gPassed, gFailed);
  return gFailed == 0 ? 0 : 1;
}
