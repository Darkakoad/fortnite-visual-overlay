#include "hit_test.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>

namespace fn_overlay {
namespace {

bool PointInHitRect(const HitRegionState& state, const HitRect& rect, POINT clientPt) noexcept {
  if (!rect.valid || rect.width <= 0.0f || rect.height <= 0.0f) {
    return false;
  }
  const RECT phys = ToPhysicalClientRect(state, rect, 2);
  return clientPt.x >= phys.left && clientPt.x < phys.right &&
         clientPt.y >= phys.top && clientPt.y < phys.bottom;
}

size_t SkipWs(std::string_view s, size_t pos) noexcept {
  while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) {
    ++pos;
  }
  return pos;
}

bool FindJsonKeyValuePos(std::string_view json, std::string_view key, size_t& outValuePos) noexcept {
  size_t pos = 0;
  while (pos < json.size()) {
    const size_t q1 = json.find('"', pos);
    if (q1 == std::string_view::npos) return false;
    const size_t q2 = json.find('"', q1 + 1);
    if (q2 == std::string_view::npos) return false;

    const std::string_view candidate = json.substr(q1 + 1, q2 - q1 - 1);
    size_t afterKey = SkipWs(json, q2 + 1);
    if (afterKey < json.size() && json[afterKey] == ':') {
      if (candidate == key) {
        outValuePos = SkipWs(json, afterKey + 1);
        return true;
      }
    }
    pos = q2 + 1;
  }
  return false;
}

bool ParseDoubleAt(std::string_view json, size_t pos, double& outVal) noexcept {
  if (pos >= json.size()) return false;
  const char* begin = json.data() + pos;
  const char* end = json.data() + json.size();
  double v = 0.0;
  auto [ptr, ec] = std::from_chars(begin, end, v);
  if (ec != std::errc{} || !std::isfinite(v)) {
    return false;
  }
  outVal = v;
  return true;
}

bool ParseHitRectObject(std::string_view json, std::string_view key, HitRect& outRect) noexcept {
  outRect = HitRect{};
  size_t valPos = 0;
  if (!FindJsonKeyValuePos(json, key, valPos)) {
    return false;
  }
  if (json.substr(valPos, 4) == "null") {
    return true;
  }
  if (valPos >= json.size() || json[valPos] != '{') {
    return false;
  }
  const size_t closePos = json.find('}', valPos);
  if (closePos == std::string_view::npos) {
    return false;
  }
  const std::string_view obj = json.substr(valPos, closePos - valPos + 1);

  double x = 0, y = 0, w = 0, h = 0;
  size_t p = 0;
  if (!FindJsonKeyValuePos(obj, "x", p) || !ParseDoubleAt(obj, p, x)) return false;
  if (!FindJsonKeyValuePos(obj, "y", p) || !ParseDoubleAt(obj, p, y)) return false;
  if (!FindJsonKeyValuePos(obj, "width", p) || !ParseDoubleAt(obj, p, w)) return false;
  if (!FindJsonKeyValuePos(obj, "height", p) || !ParseDoubleAt(obj, p, h)) return false;

  outRect.x = static_cast<float>(x);
  outRect.y = static_cast<float>(y);
  outRect.width = static_cast<float>(w);
  outRect.height = static_cast<float>(h);
  outRect.valid = (w > 0.0 && h > 0.0);
  return true;
}

}  // namespace

RECT ToPhysicalClientRect(const HitRegionState& state, const HitRect& rect, int paddingPx) noexcept {
  double scaleX = state.dpr > 0.0 ? state.dpr : 1.0;
  double scaleY = state.dpr > 0.0 ? state.dpr : 1.0;

  if (state.viewportWidth > 1.0 && state.hostClientWidth > 1) {
    scaleX = static_cast<double>(state.hostClientWidth) / state.viewportWidth;
  }
  if (state.viewportHeight > 1.0 && state.hostClientHeight > 1) {
    scaleY = static_cast<double>(state.hostClientHeight) / state.viewportHeight;
  }

  RECT out{};
  out.left = static_cast<LONG>(std::floor(static_cast<double>(rect.x) * scaleX)) - paddingPx;
  out.top = static_cast<LONG>(std::floor(static_cast<double>(rect.y) * scaleY)) - paddingPx;
  out.right = static_cast<LONG>(std::ceil((static_cast<double>(rect.x) + rect.width) * scaleX)) + paddingPx;
  out.bottom = static_cast<LONG>(std::ceil((static_cast<double>(rect.y) + rect.height) * scaleY)) + paddingPx;
  return out;
}

HitTestResult EvaluateHitTest(const HitRegionState& state, POINT clientPt) noexcept {
  if (state.mode == OverlayMode::Modal) {
    return HitTestResult{false, false};
  }

  if (state.toastVisible && PointInHitRect(state, state.toast, clientPt)) {
    return HitTestResult{false, !state.drawerOpen};
  }
  if (state.drawerOpen && PointInHitRect(state, state.drawer, clientPt)) {
    return HitTestResult{false, false};
  }
  if (PointInHitRect(state, state.vbucks, clientPt)) {
    return HitTestResult{false, !state.drawerOpen};
  }
  if (state.interceptShopButtons) {
    if (PointInHitRect(state, state.purchaseBtn, clientPt) ||
        PointInHitRect(state, state.giftBtn, clientPt)) {
      return HitTestResult{false, false};
    }
  }
  return HitTestResult{true, !state.drawerOpen};
}

bool ShouldPassThrough(const HitRegionState& state, POINT clientPt) noexcept {
  return EvaluateHitTest(state, clientPt).passThrough;
}

bool ExtractJsonStringField(std::string_view json, std::string_view key, std::string_view& outVal) noexcept {
  size_t valPos = 0;
  if (!FindJsonKeyValuePos(json, key, valPos)) return false;
  if (valPos >= json.size() || json[valPos] != '"') return false;
  const size_t closeQuote = json.find('"', valPos + 1);
  if (closeQuote == std::string_view::npos) return false;
  outVal = json.substr(valPos + 1, closeQuote - valPos - 1);
  return true;
}

bool ExtractJsonBoolField(std::string_view json, std::string_view key, bool& outVal) noexcept {
  size_t valPos = 0;
  if (!FindJsonKeyValuePos(json, key, valPos)) return false;
  if (json.substr(valPos, 4) == "true") {
    outVal = true;
    return true;
  }
  if (json.substr(valPos, 5) == "false") {
    outVal = false;
    return true;
  }
  return false;
}

bool ParseHitRectsJson(std::string_view json, HitRegionState& inOutState) noexcept {
  std::string_view msgType;
  if (!ExtractJsonStringField(json, "type", msgType) || msgType != "hitRects") {
    return false;
  }

  size_t p = 0;
  double dpr = inOutState.dpr;
  double vw = inOutState.viewportWidth;
  double vh = inOutState.viewportHeight;

  if (FindJsonKeyValuePos(json, "dpr", p)) {
    ParseDoubleAt(json, p, dpr);
  }
  if (FindJsonKeyValuePos(json, "viewportWidth", p)) {
    ParseDoubleAt(json, p, vw);
  }
  if (FindJsonKeyValuePos(json, "viewportHeight", p)) {
    ParseDoubleAt(json, p, vh);
  }

  if (dpr > 0.1 && dpr <= 8.0) inOutState.dpr = dpr;
  if (vw > 10.0) inOutState.viewportWidth = vw;
  if (vh > 10.0) inOutState.viewportHeight = vh;

  bool intercept = inOutState.interceptShopButtons;
  if (ExtractJsonBoolField(json, "interceptShopButtons", intercept)) {
    inOutState.interceptShopButtons = intercept;
  }

  HitRect vb, vt, pb, gb, dr, ts;
  if (ParseHitRectObject(json, "vbucks", vb)) {
    inOutState.vbucks = vb;
  }
  if (ParseHitRectObject(json, "vbucksText", vt)) {
    inOutState.vbucksText = vt;
  }
  if (ParseHitRectObject(json, "purchaseBtn", pb)) {
    inOutState.purchaseBtn = pb;
  }
  if (ParseHitRectObject(json, "giftBtn", gb)) {
    inOutState.giftBtn = gb;
  }
  if (ParseHitRectObject(json, "drawer", dr)) {
    inOutState.drawer = dr;
  }
  if (ParseHitRectObject(json, "toast", ts)) {
    inOutState.toast = ts;
    inOutState.toastVisible = ts.valid;
  }
  return true;
}

}  // namespace fn_overlay
