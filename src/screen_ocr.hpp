#pragma once

#include <Windows.h>
#include <cstdint>
#include <string>
#include <vector>

#include "layout_store.hpp"

namespace fn_overlay {

struct CapturedFrame {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> bgra;
};

struct OcrLineCandidate {
  std::string text;
  double yCenterRatio = 0.5;
  double heightPx = 16.0;
};

struct ShopOcrResult {
  std::string itemName;
  int price = 0;
  std::string itemKind;
  std::string rawText;
  bool usedOcr = false;
};

struct BgStripPatch {
  int width = 0;
  int height = 0;
  std::string topBase64;
  std::string botBase64;
  uint64_t hash = 0;
};

enum class ScreenMode {
  Unknown,
  Lobby,
  Shop,
};

struct ScreenStateAnalysis {
  ScreenMode mode = ScreenMode::Unknown;
  bool hasEscBack = false;
  bool hasTopCenterNavTabs = false;
  bool hasShopAvatar = false;
  bool hasActionButtons = false;
  double actionBtnTopPct = 74.2;
  double purchaseBtnXPct = 4.2;
  double purchaseBtnWPct = 19.1;
  double purchaseBtnHPct = 5.0;
  double giftBtnXPct = 24.8;
  double giftBtnWPct = 6.3;
  double giftBtnHPct = 5.0;
};

// Pure parser for OCR lines extracted from Fortnite's Item Shop screen.
ShopOcrResult ParseShopOcrLines(const std::vector<OcrLineCandidate>& lines);

// Multi-point Lobby vs Shop detector and vertical yellow button scanner.
ScreenStateAnalysis AnalyzeShopScreenState(const CapturedFrame& frame) noexcept;

// Fast pixel hash of the left Shop item detail region above the action button for OCR change detection.
uint64_t HashShopItemDetailRegion(const CapturedFrame& frame, double actionBtnTopPct) noexcept;

// Captures the live client area of targetHwnd using BitBlt, DXGI OutputDuplication fallback,
// or PrintWindow(PW_RENDERFULLCONTENT) fallback.
bool CaptureTargetClientBgra(
    HWND targetHwnd,
    const RECT& clientScreenRect,
    CapturedFrame& outFrame);

// Captures Fortnite client coordinates directly from the desktop (GetDC(nullptr) BitBlt / DXGI)
// without calling GetDC(targetHwnd), falling back to PrintWindow only when headless.
bool CaptureDesktopScreenBgra(
    HWND targetHwnd,
    const RECT& clientScreenRect,
    CapturedFrame& outFrame);

// Captures an 8px strip immediately above and 8px strip immediately below textClientRect
// for seamless live background patching over Fortnite's "V-BUCKS" label.
bool CaptureVbucksBgStrip(
    HWND targetHwnd,
    const RECT& clientScreenRect,
    const RECT& textClientRect,
    BgStripPatch& outPatch);

// Runs Windows.Media.Ocr (designed to be invoked from an MTA worker thread or initializes WinRT MTA).
ShopOcrResult RecognizeShopItemFromFrame(
    const CapturedFrame& frame,
    const NormalizedRect& purchaseRect,
    const NormalizedRect& giftRect);

}  // namespace fn_overlay
