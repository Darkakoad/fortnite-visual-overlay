#include "layout_store.hpp"

#include <Windows.h>
#include <ShlObj.h>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace fn_overlay {
namespace {

size_t SkipWs(std::string_view s, size_t pos) noexcept {
  while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) {
    ++pos;
  }
  return pos;
}

bool FindJsonKeyValuePos(std::string_view json, std::string_view key, size_t& outPos) noexcept {
  size_t pos = 0;
  while (pos < json.size()) {
    const size_t q1 = json.find('"', pos);
    if (q1 == std::string_view::npos) return false;
    const size_t q2 = json.find('"', q1 + 1);
    if (q2 == std::string_view::npos) return false;
    const std::string_view candidate = json.substr(q1 + 1, q2 - q1 - 1);
    const size_t afterKey = SkipWs(json, q2 + 1);
    if (afterKey < json.size() && json[afterKey] == ':' && candidate == key) {
      outPos = SkipWs(json, afterKey + 1);
      return true;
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
  if (ec != std::errc{} || !std::isfinite(v)) return false;
  outVal = v;
  return true;
}

bool ParseNormRectObject(
    std::string_view json,
    std::string_view key,
    NormalizedRect& outRect) noexcept {
  size_t valPos = 0;
  if (!FindJsonKeyValuePos(json, key, valPos)) return false;
  if (valPos >= json.size() || json[valPos] != '{') return false;
  const size_t closePos = json.find('}', valPos);
  if (closePos == std::string_view::npos) return false;
  const std::string_view obj = json.substr(valPos, closePos - valPos + 1);

  double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
  size_t p = 0;
  if (!FindJsonKeyValuePos(obj, "xPct", p) || !ParseDoubleAt(obj, p, x)) return false;
  if (!FindJsonKeyValuePos(obj, "yPct", p) || !ParseDoubleAt(obj, p, y)) return false;
  if (!FindJsonKeyValuePos(obj, "wPct", p) || !ParseDoubleAt(obj, p, w)) return false;
  if (!FindJsonKeyValuePos(obj, "hPct", p) || !ParseDoubleAt(obj, p, h)) return false;

  outRect = ClampNormalizedRect(NormalizedRect{x, y, w, h});
  return true;
}

bool ParseTypographyObject(
    std::string_view json,
    std::string_view key,
    VbucksTypography& outTypo) noexcept {
  size_t valPos = 0;
  if (!FindJsonKeyValuePos(json, key, valPos)) return false;
  if (valPos >= json.size() || json[valPos] != '{') return false;
  const size_t closePos = json.find('}', valPos);
  if (closePos == std::string_view::npos) return false;
  const std::string_view obj = json.substr(valPos, closePos - valPos + 1);

  VbucksTypography next = outTypo;
  size_t p = 0;
  double val = 0.0;
  bool any = false;
  if (FindJsonKeyValuePos(obj, "iconDiameterPx", p) && ParseDoubleAt(obj, p, val)) {
    next.iconDiameterPx = val;
    any = true;
  }
  if (FindJsonKeyValuePos(obj, "fontSizePx", p) && ParseDoubleAt(obj, p, val)) {
    next.fontSizePx = val;
    any = true;
  }
  if (FindJsonKeyValuePos(obj, "iconGapPx", p) && ParseDoubleAt(obj, p, val)) {
    next.iconGapPx = val;
    any = true;
  }
  if (FindJsonKeyValuePos(obj, "coverWidthPx", p) && ParseDoubleAt(obj, p, val)) {
    next.coverWidthPx = val;
    any = true;
  }
  if (FindJsonKeyValuePos(obj, "textXOffsetPx", p) && ParseDoubleAt(obj, p, val)) {
    next.textXOffsetPx = val;
    any = true;
  }
  if (FindJsonKeyValuePos(obj, "textYOffsetPx", p) && ParseDoubleAt(obj, p, val)) {
    next.textYOffsetPx = val;
    any = true;
  }
  if (any) {
    outTypo = ClampTypography(next);
  }
  return any;
}

std::string JsonEscapeString(std::string_view input) {
  std::string out;
  out.reserve(input.size() + 8);
  for (unsigned char c : input) {
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        out.push_back(static_cast<char>(c));
        break;
    }
  }
  return out;
}

bool ParseJsonStringFieldUnescaped(
    std::string_view json,
    std::string_view key,
    std::string& outVal) {
  size_t valPos = 0;
  if (!FindJsonKeyValuePos(json, key, valPos)) return false;
  if (valPos >= json.size() || json[valPos] != '"') return false;
  std::string decoded;
  size_t i = valPos + 1;
  while (i < json.size()) {
    const char ch = json[i];
    if (ch == '"') {
      outVal = std::move(decoded);
      return true;
    }
    if (ch == '\\' && i + 1 < json.size()) {
      const char esc = json[i + 1];
      if (esc == '"' || esc == '\\' || esc == '/') {
        decoded.push_back(esc);
        i += 2;
        continue;
      }
      if (esc == 'n') {
        decoded.push_back('\n');
        i += 2;
        continue;
      }
      if (esc == 'r') {
        decoded.push_back('\r');
        i += 2;
        continue;
      }
      if (esc == 't') {
        decoded.push_back('\t');
        i += 2;
        continue;
      }
    }
    decoded.push_back(ch);
    ++i;
  }
  return false;
}

bool CanWriteInDirectory(const std::wstring& dir) {
  const std::wstring probe = dir + L"\\.overlay_write_probe.tmp";
  HANDLE h = CreateFileW(
      probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  CloseHandle(h);
  DeleteFileW(probe.c_str());
  return true;
}

}  // namespace

NormalizedRect ClampNormalizedRect(NormalizedRect rect) noexcept {
  rect.wPct = std::clamp(rect.wPct, 1.0, 95.0);
  rect.hPct = std::clamp(rect.hPct, 1.0, 95.0);
  rect.xPct = std::clamp(rect.xPct, 0.0, 100.0 - rect.wPct);
  rect.yPct = std::clamp(rect.yPct, 0.0, 100.0 - rect.hPct);
  return rect;
}

VbucksTypography ClampTypography(VbucksTypography typo) noexcept {
  typo.iconDiameterPx = std::clamp(typo.iconDiameterPx, 14.0, 34.0);
  typo.fontSizePx = std::clamp(typo.fontSizePx, 12.0, 30.0);
  typo.iconGapPx = std::clamp(typo.iconGapPx, 2.0, 14.0);
  typo.coverWidthPx = std::clamp(typo.coverWidthPx, 80.0, 150.0);
  typo.textXOffsetPx = std::clamp(typo.textXOffsetPx, -20.0, 20.0);
  typo.textYOffsetPx = std::clamp(typo.textYOffsetPx, -8.0, 8.0);
  return typo;
}

std::string SerializeLayoutJson(
    const OverlayLayout& layout,
    std::string_view messageType) {
  const std::string escapedFont = JsonEscapeString(layout.customFontPath);
  char buf[2048]{};
  if (messageType.empty()) {
    std::snprintf(
        buf,
        sizeof(buf),
        "{\n"
        "  \"vbucks\": {\"xPct\": %.4f, \"yPct\": %.4f, \"wPct\": %.4f, \"hPct\": %.4f},\n"
        "  \"purchaseBtn\": {\"xPct\": %.4f, \"yPct\": %.4f, \"wPct\": %.4f, \"hPct\": %.4f},\n"
        "  \"giftBtn\": {\"xPct\": %.4f, \"yPct\": %.4f, \"wPct\": %.4f, \"hPct\": %.4f},\n"
        "  \"typography\": {\"iconDiameterPx\": %.2f, \"fontSizePx\": %.2f, \"iconGapPx\": %.2f, \"coverWidthPx\": %.2f, \"textXOffsetPx\": %.2f, \"textYOffsetPx\": %.2f},\n"
        "  \"shopVbucksXPct\": %.4f,\n"
        "  \"shopVbucksYPct\": %.4f,\n"
        "  \"shopTextXOffsetPx\": %.2f,\n"
        "  \"customFontPath\": \"%s\"\n"
        "}\n",
        layout.vbucks.xPct, layout.vbucks.yPct, layout.vbucks.wPct, layout.vbucks.hPct,
        layout.purchaseBtn.xPct, layout.purchaseBtn.yPct, layout.purchaseBtn.wPct, layout.purchaseBtn.hPct,
        layout.giftBtn.xPct, layout.giftBtn.yPct, layout.giftBtn.wPct, layout.giftBtn.hPct,
        layout.typography.iconDiameterPx, layout.typography.fontSizePx, layout.typography.iconGapPx, layout.typography.coverWidthPx, layout.typography.textXOffsetPx, layout.typography.textYOffsetPx,
        layout.shopVbucksXPct, layout.shopVbucksYPct, layout.shopTextXOffsetPx,
        escapedFont.c_str());
  } else {
    std::snprintf(
        buf,
        sizeof(buf),
        R"({"type":"%.*s","layout":{"vbucks":{"xPct":%.4f,"yPct":%.4f,"wPct":%.4f,"hPct":%.4f},"purchaseBtn":{"xPct":%.4f,"yPct":%.4f,"wPct":%.4f,"hPct":%.4f},"giftBtn":{"xPct":%.4f,"yPct":%.4f,"wPct":%.4f,"hPct":%.4f},"typography":{"iconDiameterPx":%.2f,"fontSizePx":%.2f,"iconGapPx":%.2f,"coverWidthPx":%.2f,"textXOffsetPx":%.2f,"textYOffsetPx":%.2f},"shopVbucksXPct":%.4f,"shopVbucksYPct":%.4f,"shopTextXOffsetPx":%.2f,"customFontPath":"%s"}})",
        static_cast<int>(messageType.size()),
        messageType.data(),
        layout.vbucks.xPct, layout.vbucks.yPct, layout.vbucks.wPct, layout.vbucks.hPct,
        layout.purchaseBtn.xPct, layout.purchaseBtn.yPct, layout.purchaseBtn.wPct, layout.purchaseBtn.hPct,
        layout.giftBtn.xPct, layout.giftBtn.yPct, layout.giftBtn.wPct, layout.giftBtn.hPct,
        layout.typography.iconDiameterPx, layout.typography.fontSizePx, layout.typography.iconGapPx, layout.typography.coverWidthPx, layout.typography.textXOffsetPx, layout.typography.textYOffsetPx,
        layout.shopVbucksXPct, layout.shopVbucksYPct, layout.shopTextXOffsetPx,
        escapedFont.c_str());
  }
  return std::string(buf);
}

bool ParseLayoutJson(std::string_view json, OverlayLayout& inOutLayout) noexcept {
  OverlayLayout next = inOutLayout;
  bool anyParsed = false;
  if (ParseNormRectObject(json, "vbucks", next.vbucks)) anyParsed = true;
  if (ParseNormRectObject(json, "purchaseBtn", next.purchaseBtn)) anyParsed = true;
  if (ParseNormRectObject(json, "giftBtn", next.giftBtn)) anyParsed = true;
  if (ParseTypographyObject(json, "typography", next.typography)) anyParsed = true;
  size_t shopXp = 0;
  double shopXVal = 0.0;
  if (FindJsonKeyValuePos(json, "shopVbucksXPct", shopXp) && ParseDoubleAt(json, shopXp, shopXVal)) {
    next.shopVbucksXPct = std::clamp(shopXVal, 0.0, 100.0);
    anyParsed = true;
  }
  size_t shopYp = 0;
  double shopYVal = 0.0;
  if (FindJsonKeyValuePos(json, "shopVbucksYPct", shopYp) && ParseDoubleAt(json, shopYp, shopYVal)) {
    next.shopVbucksYPct = std::clamp(shopYVal, 0.0, 25.0);
    anyParsed = true;
  }
  size_t shopTx = 0;
  double shopTxVal = 0.0;
  if (FindJsonKeyValuePos(json, "shopTextXOffsetPx", shopTx) && ParseDoubleAt(json, shopTx, shopTxVal)) {
    next.shopTextXOffsetPx = std::clamp(shopTxVal, -20.0, 20.0);
    anyParsed = true;
  }
  if (ParseJsonStringFieldUnescaped(json, "customFontPath", next.customFontPath)) anyParsed = true;
  if (anyParsed) {
    inOutLayout = next;
  }
  return anyParsed;
}

std::wstring LayoutStore::ResolvePath() const {
  wchar_t exePath[MAX_PATH]{};
  const DWORD len = GetModuleFileNameW(nullptr, exePath, static_cast<DWORD>(std::size(exePath)));
  if (len > 0 && len < std::size(exePath)) {
    std::wstring exeDir(exePath, len);
    const size_t slash = exeDir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
      exeDir.resize(slash);
      const std::wstring candidate = exeDir + L"\\overlay_layout.json";
      if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES ||
          CanWriteInDirectory(exeDir)) {
        return candidate;
      }
    }
  }

  PWSTR rawLocalAppData = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &rawLocalAppData)) &&
      rawLocalAppData) {
    std::wstring dir = rawLocalAppData;
    CoTaskMemFree(rawLocalAppData);
    dir += L"\\FortniteVisualOverlay";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\overlay_layout.json";
  }
  return L"overlay_layout.json";
}

void LayoutStore::Initialize() {
  path_ = ResolvePath();
  Load();
}

bool LayoutStore::Load() {
  if (path_.empty()) path_ = ResolvePath();
  std::ifstream in(path_, std::ios::binary);
  if (!in.is_open()) return false;
  std::string content(
      (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  return ParseLayoutJson(content, layout_);
}

bool LayoutStore::Save(const OverlayLayout& next) {
  layout_.vbucks = ClampNormalizedRect(next.vbucks);
  layout_.purchaseBtn = ClampNormalizedRect(next.purchaseBtn);
  layout_.giftBtn = ClampNormalizedRect(next.giftBtn);
  layout_.typography = ClampTypography(next.typography);
  if (path_.empty()) path_ = ResolvePath();

  const std::string data = SerializeLayoutJson(layout_, "");
  std::ofstream out(path_, std::ios::binary | std::ios::trunc);
  if (!out.is_open()) return false;
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  return out.good();
}

bool LayoutStore::UpdateFromJson(std::string_view json) {
  OverlayLayout next = layout_;
  if (!ParseLayoutJson(json, next)) return false;
  return Save(next);
}

}  // namespace fn_overlay
