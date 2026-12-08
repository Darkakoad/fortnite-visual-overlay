#pragma once

#include <Windows.h>
#include <string_view>

namespace fn_overlay {

enum class OverlayMode {
  Passive,
  Modal,
};

struct HitRect {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
  bool valid = false;
};

struct HitRegionState {
  OverlayMode mode = OverlayMode::Passive;
  bool interceptShopButtons = true;
  bool drawerOpen = false;
  bool toastVisible = false;
  double dpr = 1.0;
  double viewportWidth = 1920.0;
  double viewportHeight = 1080.0;
  int hostClientWidth = 1920;
  int hostClientHeight = 1080;

  HitRect vbucks{};
  HitRect vbucksText{};
  HitRect purchaseBtn{};
  HitRect giftBtn{};
  HitRect drawer{};
  HitRect toast{};
};

struct HitTestResult {
  bool passThrough = true;
  bool wantNoActivate = true;
};

// Evaluates both WS_EX_TRANSPARENT (passThrough) and WS_EX_NOACTIVATE (wantNoActivate)
// for a client-space physical pixel coordinate.
HitTestResult EvaluateHitTest(const HitRegionState& state, POINT clientPt) noexcept;

// Evaluates whether a client-space physical pixel coordinate should pass through
// to the underlying Fortnite window (true => WS_EX_TRANSPARENT enabled).
bool ShouldPassThrough(const HitRegionState& state, POINT clientPt) noexcept;

// Converts a CSS-pixel HitRect into physical client RECT with optional padding.
RECT ToPhysicalClientRect(const HitRegionState& state, const HitRect& rect, int paddingPx = 2) noexcept;

// Parses the JSON hitRects payload posted from the WebView2 UI.
bool ParseHitRectsJson(std::string_view json, HitRegionState& inOutState) noexcept;

// Extracts a string field value like "type":"ready" from a compact JSON object.
bool ExtractJsonStringField(std::string_view json, std::string_view key, std::string_view& outVal) noexcept;

// Extracts a boolean field value like "open":true from a compact JSON object.
bool ExtractJsonBoolField(std::string_view json, std::string_view key, bool& outVal) noexcept;

}  // namespace fn_overlay
