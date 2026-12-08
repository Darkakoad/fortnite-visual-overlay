#include <Windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <winrt/base.h>
#include <wrl/client.h>

#include <cassert>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "../src/app_controller.hpp"
#include "../src/demo_window.hpp"
#include "../src/hit_test.hpp"
#include "../src/hotkey_manager.hpp"
#include "../src/layout_store.hpp"
#include "../src/overlay_window.hpp"
#include "../src/screen_ocr.hpp"
#include "../src/webview_host.hpp"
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

void TestBurbankFontDiscoveryAndBase64Embedding() {
  namespace fs = std::filesystem;
  wchar_t tempBase[MAX_PATH]{};
  GetTempPathW(static_cast<DWORD>(std::size(tempBase)), tempBase);
  const fs::path root = fs::path(tempBase) / L"FortniteBurbankFontTest";
  std::error_code ec;
  fs::remove_all(root, ec);

  const fs::path dir1 = root / L"exe_dir";
  const fs::path dir2 = root / L"local_fonts";
  const fs::path dir3 = root / L"win_fonts";
  fs::create_directories(dir1, ec);
  fs::create_directories(dir2, ec);
  fs::create_directories(dir3, ec);

  auto writeBytes = [](const fs::path& p, const std::string& content) {
    std::ofstream f(p, std::ios::binary);
    f.write(content.data(), static_cast<std::streamsize>(content.size()));
  };

  // dir2 has a lower-priority Burbank font and BurbankSmall-Black.ttf; dir3 has another Burbank font
  writeBytes(dir2 / L"BurbankBigCondensed-Bold.otf", "BIGDATA");
  writeBytes(dir2 / L"BurbankSmall-Black.ttf", "SMALLTTF");
  writeBytes(dir3 / L"BurbankSmall-Black.otf", "SYSOTF");

  fn_overlay::EmbeddedFontAsset asset{};
  CHECK(fn_overlay::LoadBurbankFontDataUri(
            asset, {dir1.wstring(), dir2.wstring(), dir3.wstring()}) == true);
  CHECK(asset.format == "truetype");
  CHECK(asset.filePath.find(L"BurbankSmall-Black.ttf") != std::wstring::npos);
  CHECK(asset.dataUri == "data:font/ttf;base64,U01BTExUVEY=");

  // dir1 (.exe directory) takes top precedence when it contains a Burbank .otf
  writeBytes(dir1 / L"BurbankSmall-Black.otf", "OTF1");
  CHECK(fn_overlay::LoadBurbankFontDataUri(
            asset, {dir1.wstring(), dir2.wstring(), dir3.wstring()}) == true);
  CHECK(asset.format == "opentype");
  CHECK(asset.dataUri == "data:font/otf;base64,T1RGMQ==");

  const std::wstring script = fn_overlay::BuildBurbankFontInjectionScript(asset);
  CHECK(script.find(L"@font-face") != std::wstring::npos);
  CHECK(script.find(L"BurbankActive") != std::wstring::npos);
  CHECK(script.find(L"data:font/otf;base64,T1RGMQ==") != std::wstring::npos);
  CHECK(script.find(L".vbucks-amount") != std::wstring::npos);
  CHECK(script.find(L".purchase-btn-label") != std::wstring::npos);
  CHECK(script.find(L".fortnite-hud-text") != std::wstring::npos);
  CHECK(script.find(L"!important") != std::wstring::npos);

  // Custom explicit font file path takes top priority over directory scan
  const fs::path customFile = root / L"PickedFont.ttf";
  writeBytes(customFile, "CUSTOMTTF");
  CHECK(fn_overlay::LoadBurbankFontDataUri(
            asset,
            {dir1.wstring(), dir2.wstring(), dir3.wstring()},
            customFile.string()) == true);
  CHECK(asset.format == "truetype");
  CHECK(asset.dataUri == "data:font/ttf;base64,Q1VTVE9NVFRG");

  fs::remove_all(root, ec);
}

void TestHitTestPassiveAndModalModes() {
  fn_overlay::HitRegionState state{};
  state.mode = fn_overlay::OverlayMode::Passive;
  state.interceptShopButtons = true;
  state.dpr = 1.0;
  state.viewportWidth = 1920.0;
  state.viewportHeight = 1080.0;
  state.hostClientWidth = 1920;
  state.hostClientHeight = 1080;
  state.vbucks = {1647.0f, 39.0f, 119.0f, 35.0f, true};
  state.purchaseBtn = {105.0f, 664.0f, 355.0f, 67.0f, true};
  state.giftBtn = {105.0f, 743.0f, 355.0f, 58.0f, true};
  state.drawer = {1584.0f, 800.0f, 316.0f, 260.0f, true};
  state.drawerOpen = false;
  state.toastVisible = false;

  CHECK(fn_overlay::ShouldPassThrough(state, POINT{960, 540}) == true);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{1680, 50}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{200, 690}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{200, 770}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{1700, 900}) == true);

  {
    const auto center = fn_overlay::EvaluateHitTest(state, POINT{960, 540});
    CHECK(center.passThrough == true);
    CHECK(center.wantNoActivate == true);

    const auto vb = fn_overlay::EvaluateHitTest(state, POINT{1680, 50});
    CHECK(vb.passThrough == false);
    CHECK(vb.wantNoActivate == true);

    const auto purchase = fn_overlay::EvaluateHitTest(state, POINT{200, 690});
    CHECK(purchase.passThrough == false);
    CHECK(purchase.wantNoActivate == false);

    const auto gift = fn_overlay::EvaluateHitTest(state, POINT{200, 770});
    CHECK(gift.passThrough == false);
    CHECK(gift.wantNoActivate == false);
  }

  // Pausing shop button intercept passes purchase/gift clicks through to real Fortnite
  state.interceptShopButtons = false;
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{200, 690}) == true);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{200, 770}) == true);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{1680, 50}) == false);
  state.interceptShopButtons = true;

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

  state.mode = fn_overlay::OverlayMode::Modal;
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
      R"({"type":"hitRects","dpr":1,"viewportWidth":1920,"viewportHeight":1080,"interceptShopButtons":true,)"
      R"("vbucks":{"x":1647,"y":39,"width":119,"height":35},)"
      R"("purchaseBtn":{"x":105,"y":664,"width":355,"height":67},)"
      R"("giftBtn":{"x":105,"y":743,"width":355,"height":58},"drawer":null,"toast":null})");

  // Hover vbucks -> transparent OFF, noactivate ON
  cursor = POINT{1680, 50};
  hook.EvaluateCursorNow();
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_TRANSPARENT) == 0);
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_NOACTIVATE) != 0);

  // Leave vbucks to center -> transparent ON, onLeave callback fires once
  cursor = POINT{960, 540};
  hook.EvaluateCursorNow();
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0);
  CHECK(leaveCount == 1);

  // Hover purchaseBtn -> transparent OFF, noactivate OFF
  cursor = POINT{200, 690};
  hook.EvaluateCursorNow();
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_TRANSPARENT) == 0);
  CHECK((GetWindowLongPtrW(win.Hwnd(), GWL_EXSTYLE) & WS_EX_NOACTIVATE) == 0);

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
      R"({"type":"hitRects","dpr":1.5,"viewportWidth":1920,"viewportHeight":1080,"interceptShopButtons":true,)"
      R"("vbucks":{"x":1647,"y":39,"width":119,"height":35},)"
      R"("purchaseBtn":{"x":105,"y":664,"width":355,"height":67},)"
      R"("giftBtn":{"x":105,"y":743,"width":355,"height":58},)"
      R"("drawer":null,"toast":null})";

  CHECK(fn_overlay::ParseHitRectsJson(json, state) == true);
  CHECK(state.vbucks.valid == true);
  CHECK(state.purchaseBtn.valid == true);
  CHECK(state.giftBtn.valid == true);
  CHECK(state.drawer.valid == false);
  CHECK(state.toastVisible == false);

  CHECK(fn_overlay::ShouldPassThrough(state, POINT{2520, 75}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{300, 1020}) == false);
  CHECK(fn_overlay::ShouldPassThrough(state, POINT{2000, 500}) == true);
  CHECK(fn_overlay::ParseHitRectsJson("not-json", state) == false);
}

void TestLayoutStoreAndOcrParsing() {
  fn_overlay::OverlayLayout layout{};
  CHECK(std::fabs(layout.vbucks.xPct - 55.8) < 0.01);
  CHECK(std::fabs(layout.vbucks.yPct - 4.9) < 0.01);
  CHECK(std::fabs(layout.vbucks.wPct - 7.2) < 0.01);
  CHECK(std::fabs(layout.vbucks.hPct - 2.2) < 0.01);
  CHECK(std::fabs(layout.typography.iconDiameterPx - 19.5) < 0.01);
  CHECK(std::fabs(layout.typography.fontSizePx - 16.5) < 0.01);
  CHECK(std::fabs(layout.typography.iconGapPx - 6.0) < 0.01);
  CHECK(std::fabs(layout.typography.coverWidthPx - 115.0) < 0.01);
  CHECK(std::fabs(layout.typography.textXOffsetPx - 0.0) < 0.01);
  CHECK(std::fabs(layout.typography.textYOffsetPx - 0.0) < 0.01);
  CHECK(std::fabs(layout.shopVbucksXPct - 91.8) < 0.01);
  CHECK(std::fabs(layout.shopVbucksYPct - 4.25) < 0.01);
  CHECK(std::fabs(layout.shopTextXOffsetPx - 0.0) < 0.01);

  layout.vbucks.xPct = 86.25;
  layout.typography.iconDiameterPx = 28.0;
  layout.typography.fontSizePx = 21.5;
  layout.typography.iconGapPx = 9.0;
  layout.typography.coverWidthPx = 132.0;
  layout.typography.textXOffsetPx = 4.5;
  layout.typography.textYOffsetPx = -3.5;
  layout.shopVbucksXPct = 89.5;
  layout.shopVbucksYPct = 6.125;
  layout.shopTextXOffsetPx = -6.0;
  layout.customFontPath = "C:\\Fonts\\BurbankSmall-Black.otf";
  const std::string serialized = fn_overlay::SerializeLayoutJson(layout, "");
  fn_overlay::OverlayLayout parsed{};
  CHECK(fn_overlay::ParseLayoutJson(serialized, parsed) == true);
  CHECK(std::fabs(parsed.vbucks.xPct - 86.25) < 0.01);
  CHECK(std::fabs(parsed.typography.iconDiameterPx - 28.0) < 0.01);
  CHECK(std::fabs(parsed.typography.fontSizePx - 21.5) < 0.01);
  CHECK(std::fabs(parsed.typography.iconGapPx - 9.0) < 0.01);
  CHECK(std::fabs(parsed.typography.coverWidthPx - 132.0) < 0.01);
  CHECK(std::fabs(parsed.typography.textXOffsetPx - 4.5) < 0.01);
  CHECK(std::fabs(parsed.typography.textYOffsetPx - (-3.5)) < 0.01);
  CHECK(std::fabs(parsed.shopVbucksXPct - 89.5) < 0.01);
  CHECK(std::fabs(parsed.shopVbucksYPct - 6.125) < 0.01);
  CHECK(std::fabs(parsed.shopTextXOffsetPx - (-6.0)) < 0.01);
  CHECK(parsed.customFontPath == "C:\\Fonts\\BurbankSmall-Black.otf");

  // Pure OCR line parsing verification
  const std::vector<fn_overlay::OcrLineCandidate> lines = {
      {"PLAY SEASON SHOP V-BUCKS", 0.05, 16.0},
      {"ICON SERIES | OUTFIT", 0.32, 18.0},
      {"GOJO SATORU", 0.40, 44.0},
      {"The honored one arrives in the Item Shop.", 0.48, 16.0},
      {"1,500", 0.56, 30.0},
      {"PURCHASE", 0.64, 24.0},
      {"BUY AS A GIFT", 0.71, 20.0},
      {"23:59:59", 0.22, 16.0},
  };
  const fn_overlay::ShopOcrResult parsedOcr = fn_overlay::ParseShopOcrLines(lines);
  CHECK(parsedOcr.itemName == "GOJO SATORU");
  CHECK(parsedOcr.price == 1500);
  CHECK(parsedOcr.itemKind == "OUTFIT");

  // Ignore bundle discount pills ("2,500 V-BUCKS OFF") when parsing actual Shop price
  const std::vector<fn_overlay::OcrLineCandidate> bundleLines = {
      {"2,500 V-BUCKS OFF", 0.05, 18.0},
      {"PHANTOM BUNDLE", 0.38, 42.0},
      {"1,800", 0.56, 30.0},
      {"GET V-BUCKS", 0.85, 22.0},
  };
  const fn_overlay::ShopOcrResult parsedBundleOcr = fn_overlay::ParseShopOcrLines(bundleLines);
  CHECK(parsedBundleOcr.itemName == "PHANTOM BUNDLE");
  CHECK(parsedBundleOcr.price == 1800);

  // Multi-point Lobby vs Shop detector & dynamic yellow button scanner (1920x1080)
  {
    auto makeFrame = [](int w, int h, BYTE r, BYTE g, BYTE b) {
      fn_overlay::CapturedFrame f;
      f.width = w;
      f.height = h;
      f.bgra.resize(static_cast<size_t>(w) * h * 4);
      for (size_t i = 0; i < f.bgra.size(); i += 4) {
        f.bgra[i + 0] = b;
        f.bgra[i + 1] = g;
        f.bgra[i + 2] = r;
        f.bgra[i + 3] = 255;
      }
      return f;
    };
    auto fillBox = [](fn_overlay::CapturedFrame& f, double x0p, double y0p, double x1p, double y1p,
                      BYTE r, BYTE g, BYTE b) {
      const int x0 = std::clamp(static_cast<int>(f.width * x0p / 100.0), 0, f.width);
      const int x1 = std::clamp(static_cast<int>(f.width * x1p / 100.0), 0, f.width);
      const int y0 = std::clamp(static_cast<int>(f.height * y0p / 100.0), 0, f.height);
      const int y1 = std::clamp(static_cast<int>(f.height * y1p / 100.0), 0, f.height);
      for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
          const size_t i = (static_cast<size_t>(y) * f.width + x) * 4;
          f.bgra[i + 0] = b;
          f.bgra[i + 1] = g;
          f.bgra[i + 2] = r;
        }
      }
    };
    auto drawGlyphStripes = [&](fn_overlay::CapturedFrame& f, double x0p, double y0p, double x1p, double y1p) {
      const int x0 = static_cast<int>(f.width * x0p / 100.0);
      const int x1 = static_cast<int>(f.width * x1p / 100.0);
      const int y0 = static_cast<int>(f.height * y0p / 100.0);
      const int y1 = static_cast<int>(f.height * y1p / 100.0);
      for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
          if (((x - x0) / 3) % 2 == 0) {
            const size_t i = (static_cast<size_t>(y) * f.width + x) * 4;
            f.bgra[i + 0] = 250;
            f.bgra[i + 1] = 250;
            f.bgra[i + 2] = 250;
          }
        }
      }
    };

    // Case 1: Lobby (top-center tabs across 15%-52%, top-right avatar, no ESC BACK)
    auto lobbyFrame = makeFrame(1920, 1080, 18, 52, 110);
    fillBox(lobbyFrame, 93.2, 4.0, 96.2, 8.8, 70, 170, 245);
    fillBox(lobbyFrame, 94.0, 4.8, 95.4, 7.6, 220, 235, 255);
    drawGlyphStripes(lobbyFrame, 16.0, 4.7, 20.5, 6.0);
    drawGlyphStripes(lobbyFrame, 22.0, 4.7, 26.5, 6.0);
    drawGlyphStripes(lobbyFrame, 28.5, 4.7, 33.0, 6.0);
    drawGlyphStripes(lobbyFrame, 34.5, 4.7, 39.5, 6.0);
    drawGlyphStripes(lobbyFrame, 41.0, 4.7, 46.5, 6.0);
    const auto lobbyRes = fn_overlay::AnalyzeShopScreenState(lobbyFrame);
    CHECK(lobbyRes.mode == fn_overlay::ScreenMode::Lobby);
    CHECK(lobbyRes.hasEscBack == false);
    CHECK(lobbyRes.hasTopCenterNavTabs == true);

    // Case 2: Shop Bundle WITH top-left white "2,500 V-BUCKS OFF" pill (4.2%-14.5%) & button at 84.3%
    auto bundleFrame = makeFrame(1920, 1080, 16, 26, 62);
    fillBox(bundleFrame, 4.2, 4.0, 14.5, 6.8, 255, 255, 255);  // white discount badge must NOT force Lobby
    fillBox(bundleFrame, 93.2, 4.0, 96.2, 8.8, 65, 160, 240);
    fillBox(bundleFrame, 94.0, 4.8, 95.4, 7.6, 235, 240, 255);
    fillBox(bundleFrame, 86.2, 92.2, 93.8, 95.6, 16, 24, 42);    // ESC BACK dark pill
    drawGlyphStripes(bundleFrame, 86.8, 92.8, 93.2, 95.0);       // ESC BACK crisp keycap/letters
    fillBox(bundleFrame, 4.2, 84.3, 23.3, 89.3, 247, 255, 25);   // Yellow button at y=84.3%
    const auto bundleRes = fn_overlay::AnalyzeShopScreenState(bundleFrame);
    CHECK(bundleRes.mode == fn_overlay::ScreenMode::Shop);
    CHECK(bundleRes.hasEscBack == true);
    CHECK(bundleRes.hasTopCenterNavTabs == false);
    CHECK(bundleRes.hasActionButtons == true);
    CHECK(std::fabs(bundleRes.actionBtnTopPct - 84.3) < 0.2);

    // Case 3: Single Item Shop screen (yellow button at y=74.2%)
    auto singleFrame = makeFrame(1920, 1080, 16, 26, 62);
    fillBox(singleFrame, 93.2, 4.0, 96.2, 8.8, 65, 160, 240);
    fillBox(singleFrame, 94.0, 4.8, 95.4, 7.6, 235, 240, 255);
    fillBox(singleFrame, 86.2, 92.2, 93.8, 95.6, 16, 24, 42);
    drawGlyphStripes(singleFrame, 86.8, 92.8, 93.2, 95.0);
    fillBox(singleFrame, 4.2, 74.2, 23.3, 79.2, 247, 255, 25);
    const auto singleRes = fn_overlay::AnalyzeShopScreenState(singleFrame);
    CHECK(singleRes.mode == fn_overlay::ScreenMode::Shop);
    CHECK(singleRes.hasActionButtons == true);
    CHECK(std::fabs(singleRes.actionBtnTopPct - 74.2) < 0.2);

    // Case 4: Main Shop grid (ESC BACK present, no left-side yellow action button)
    auto gridFrame = makeFrame(1920, 1080, 16, 26, 62);
    fillBox(gridFrame, 93.2, 4.0, 96.2, 8.8, 65, 160, 240);
    fillBox(gridFrame, 94.0, 4.8, 95.4, 7.6, 235, 240, 255);
    fillBox(gridFrame, 86.2, 92.2, 93.8, 95.6, 16, 24, 42);
    drawGlyphStripes(gridFrame, 86.8, 92.8, 93.2, 95.0);
    const auto gridRes = fn_overlay::AnalyzeShopScreenState(gridFrame);
    CHECK(gridRes.mode == fn_overlay::ScreenMode::Shop);
    CHECK(gridRes.hasActionButtons == false);
  }

  // Live Windows.Media.Ocr + DemoWindow capture verification
  fn_overlay::DemoWindow demo;
  CHECK(demo.Create(GetModuleHandleW(nullptr), 1280, 720) == true);
  UpdateWindow(demo.Hwnd());

  RECT cli{};
  GetClientRect(demo.Hwnd(), &cli);
  POINT tl{cli.left, cli.top};
  POINT br{cli.right, cli.bottom};
  ClientToScreen(demo.Hwnd(), &tl);
  ClientToScreen(demo.Hwnd(), &br);

  fn_overlay::CapturedFrame frame;
  CHECK(fn_overlay::CaptureTargetClientBgra(demo.Hwnd(), RECT{tl.x, tl.y, br.x, br.y}, frame) == true);
  CHECK(frame.width == 1280 && frame.height == 720);

  fn_overlay::ShopOcrResult liveOcr;
  std::thread ocrWorker([&]() {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    liveOcr = fn_overlay::RecognizeShopItemFromFrame(frame, layout.purchaseBtn, layout.giftBtn);
    winrt::uninit_apartment();
  });
  ocrWorker.join();

  std::printf("[LiveOCR] used=%s name='%s' price=%d kind='%s'\n",
              liveOcr.usedOcr ? "true" : "false",
              liveOcr.itemName.c_str(),
              liveOcr.price,
              liveOcr.itemKind.c_str());
  if (liveOcr.usedOcr) {
    CHECK(liveOcr.itemName.find("OMEGA") != std::string::npos);
    CHECK(liveOcr.price == 1500);
  }

  // Live vertical column-by-column strip capture above and below the tight V-Bucks text region
  const RECT textRc{
      static_cast<LONG>(1280 * 0.571),
      static_cast<LONG>(720 * 0.049),
      static_cast<LONG>(1280 * 0.631),
      static_cast<LONG>(720 * 0.071)};
  fn_overlay::BgStripPatch strip;
  CHECK(fn_overlay::CaptureVbucksBgStrip(
      demo.Hwnd(), RECT{tl.x, tl.y, br.x, br.y}, textRc, strip) == true);
  CHECK(strip.width > 40);
  CHECK(strip.height > 8);
  CHECK(!strip.topBase64.empty() && !strip.botBase64.empty());
  CHECK(strip.hash != 0);
  demo.Destroy();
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

  wchar_t tempDir[MAX_PATH]{};
  GetTempPathW(static_cast<DWORD>(std::size(tempDir)), tempDir);
  std::wstring testWvDir = std::wstring(tempDir) + L"FortniteVisualOverlay_TestWV2";

  fn_overlay::AppOptions opts{};
  opts.enableTray = false;
  opts.demoMode = false;
  opts.userDataFolderOverride = testWvDir;
  opts.targetSpec.explicitHwnd = targetHwnd;
  opts.targetSpec.processName.clear();
  opts.targetSpec.foregroundProvider = [&simulatedFg]() { return simulatedFg; };

  fn_overlay::AppController controller;
  CHECK(controller.Initialize(hInst, opts) == true);

  // Allow WebView2 async init + React mount + hitRects message to settle (up to 8s on cold start)
  for (int i = 0; i < 80; ++i) {
    PumpMessagesFor(100);
    if (controller.IsUiReady() && controller.CurrentHitState().vbucks.valid &&
        controller.CurrentHitState().vbucksText.valid &&
        controller.CurrentHitState().purchaseBtn.valid &&
        controller.CurrentHitState().giftBtn.valid) {
      break;
    }
  }

  HWND overlayHwnd = controller.OverlayHwnd();
  CHECK(overlayHwnd != nullptr);
  CHECK(controller.IsUiReady() == true);
  CHECK(controller.CurrentHitState().vbucks.valid == true);
  CHECK(controller.CurrentHitState().vbucksText.valid == true);
  CHECK(controller.CurrentHitState().purchaseBtn.valid == true);
  CHECK(controller.CurrentHitState().giftBtn.valid == true);
  CHECK(IsWindowVisible(overlayHwnd) != FALSE);

  // Verify required Win32 styles & initialized layered alpha
  const LONG_PTR style = GetWindowLongPtrW(overlayHwnd, GWL_STYLE);
  const LONG_PTR exStyle = GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE);
  CHECK((style & WS_POPUP) != 0);
  CHECK((exStyle & WS_EX_LAYERED) != 0);
  CHECK((exStyle & WS_EX_TOOLWINDOW) != 0);

  DWORD affinity = WDA_NONE;
  CHECK(GetWindowDisplayAffinity(overlayHwnd, &affinity) != FALSE);
  CHECK(affinity == WDA_NONE);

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

  // Move cursor onto exact reported PURCHASE button hitbox from React and click to trigger PurchaseModal
  const RECT purRect = fn_overlay::ToPhysicalClientRect(
      controller.CurrentHitState(), controller.CurrentHitState().purchaseBtn, 0);
  const int purX = targetTL.x + (purRect.left + purRect.right) / 2;
  const int purY = targetTL.y + (purRect.top + purRect.bottom) / 2;
  virtualCursor = POINT{purX, purY};
  PumpMessagesFor(80);
  const LONG_PTR purExStyle = GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE);
  HWND hitAtPurchase = WindowFromPoint(POINT{purX, purY});
  std::printf("[LiveWin32] PURCHASE (%d,%d): WS_EX_TRANSPARENT=%s, WindowFromPoint=%p (overlay=%p)\n",
              purX, purY, (purExStyle & WS_EX_TRANSPARENT) ? "ON" : "OFF", hitAtPurchase, overlayHwnd);
  CHECK((purExStyle & WS_EX_TRANSPARENT) == 0);
  CHECK((purExStyle & WS_EX_NOACTIVATE) == 0);
  CHECK(SendMessageW(overlayHwnd, WM_MOUSEACTIVATE, 0, 0) == MA_ACTIVATE);
  CHECK(hitAtPurchase == overlayHwnd);

  const LPARAM lpPur = MAKELPARAM((purRect.left + purRect.right) / 2, (purRect.top + purRect.bottom) / 2);
  SendMessageW(overlayHwnd, WM_MOUSEMOVE, 0, lpPur);
  SendMessageW(overlayHwnd, WM_LBUTTONDOWN, MK_LBUTTON, lpPur);
  SendMessageW(overlayHwnd, WM_LBUTTONUP, 0, lpPur);
  CHECK(WaitUntil(4000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Modal;
        }) == true);

  // Close modal back to Passive via Escape / back button
  bool closedModal = false;
  controller.ExecuteScriptForTest(
      L"document.querySelector('[data-testid=\"purchase-back-btn\"]')?.click();",
      [&](HRESULT, std::wstring) { closedModal = true; });
  WaitUntil(1500, [&]() { return closedModal; });
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Passive;
        }) == true);

  // Toggle Shift+V drawer in Passive mode -> drawer rect becomes interactive while center stays click-through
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

  // Verify Passive mode transparency & opaque #111625 V-Bucks pill via CapturePreview PNG alpha channel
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

    const RECT vtRect = fn_overlay::ToPhysicalClientRect(
        controller.CurrentHitState(), controller.CurrentHitState().vbucksText, 0);
    const UINT vbTextX = static_cast<UINT>((vtRect.left + vtRect.right) / 2);
    const UINT vbTextY = static_cast<UINT>((vtRect.top + vtRect.bottom) / 2);
    const size_t vtIdx = (static_cast<size_t>(vbTextY) * pw + vbTextX) * 4;
    const BYTE vbTextAlpha = rgba[vtIdx + 3];

    // Check outside/around the icon and text patch: center of window must remain 100% transparent,
    // and the live background patch + white digits region must have alpha > 150
    std::printf("[LiveWin32] Passive PNG (%ux%u) centerAlpha=%u vbTextAlpha=%u\n",
                pw, ph, centerAlpha, vbTextAlpha);
    CHECK(centerAlpha == 0);
    CHECK(vbTextAlpha > 150);
  }

  // Toggle F9 Calibration Mode -> full-screen Modal capture, then back to Passive click-through
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyAdd1000);
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyCalibrate);
  virtualCursor = POINT{centerX, centerY};
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Modal;
        }) == true);
  PumpMessagesFor(60);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_TRANSPARENT) == 0);
  CHECK(WindowFromPoint(POINT{centerX, centerY}) == overlayHwnd);

  // CapturePreview PNG check in F9 calibration mode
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

  // Toggle F9 back off -> restores Passive click-through at center
  controller.TriggerHotkeyForTest(fn_overlay::HotkeyManager::kHotkeyCalibrate);
  virtualCursor = POINT{centerX, centerY};
  CHECK(WaitUntil(2000, [&]() {
          return controller.CurrentHitState().mode == fn_overlay::OverlayMode::Passive;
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

  // Focus loss (Alt + Tab) keeps overlay visible, drops WS_EX_TOPMOST, and places it right above targetHwnd
  simulatedFg = unrelatedHwnd;
  controller.RefreshTracker();
  PumpMessagesFor(150);
  CHECK(IsWindowVisible(overlayHwnd) != FALSE);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0);
  CHECK(IsWindowAbove(overlayHwnd, targetHwnd));

  simulatedFg = targetHwnd;
  controller.RefreshTracker();
  PumpMessagesFor(150);
  CHECK(IsWindowVisible(overlayHwnd) != FALSE);
  CHECK((GetWindowLongPtrW(overlayHwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);

  controller.Shutdown();
  DestroyWindow(unrelatedHwnd);
  DestroyWindow(targetHwnd);
}

}  // namespace

int main() {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  TestBurbankFontDiscoveryAndBase64Embedding();
  TestHitTestPassiveAndModalModes();
  TestHitTestFractionalDpiScalingAndJsonParsing();
  TestLayoutStoreAndOcrParsing();
  TestWindowFilteringAndForegroundLogic();
  TestOverlayWindowFocusAndMouseActivate();
  TestEnsureTopMostAboveDeepZOrder();
  TestHitTestHookLeaveAndPrepareActivation();
  TestLiveWin32OverlayAttachmentAndTransparency();

  CoUninitialize();

  std::printf("Tests finished: %d passed, %d failed\n", gPassed, gFailed);
  return gFailed == 0 ? 0 : 1;
}
