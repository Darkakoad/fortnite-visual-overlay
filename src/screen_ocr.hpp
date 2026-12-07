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

// Pure parser for OCR lines extracted from Fortnite's Item Shop screen.
ShopOcrResult ParseShopOcrLines(const std::vector<OcrLineCandidate>& lines);

// Captures the live client area of targetHwnd using BitBlt, DXGI OutputDuplication fallback,
// or PrintWindow(PW_RENDERFULLCONTENT) fallback.
bool CaptureTargetClientBgra(
    HWND targetHwnd,
    const RECT& clientScreenRect,
    CapturedFrame& outFrame);

// Runs Windows.Media.Ocr (designed to be invoked from an MTA worker thread or initializes WinRT MTA).
ShopOcrResult RecognizeShopItemFromFrame(
    const CapturedFrame& frame,
    const NormalizedRect& purchaseRect,
    const NormalizedRect& giftRect);

}  // namespace fn_overlay
