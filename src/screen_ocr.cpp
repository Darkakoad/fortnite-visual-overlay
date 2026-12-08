#include "screen_ocr.hpp"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/base.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <cwctype>

namespace fn_overlay {
namespace {

using Microsoft::WRL::ComPtr;

std::string WideToUtf8(std::wstring_view wide) {
  if (wide.empty()) return {};
  const int needed = WideCharToMultiByte(
      CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
  if (needed <= 0) return {};
  std::string out(static_cast<size_t>(needed), '\0');
  WideCharToMultiByte(
      CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), needed, nullptr, nullptr);
  return out;
}

std::string ToUpperAscii(std::string_view s) {
  std::string out(s);
  for (char& ch : out) {
    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  }
  return out;
}

std::string TrimAscii(std::string_view s) {
  size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return std::string(s.substr(b, e - b));
}

bool FrameHasNonBlackPixels(const CapturedFrame& frame) noexcept {
  if (frame.width <= 0 || frame.height <= 0 ||
      frame.bgra.size() < static_cast<size_t>(frame.width) * frame.height * 4) {
    return false;
  }
  const int stepX = std::max(1, frame.width / 32);
  const int stepY = std::max(1, frame.height / 32);
  for (int y = 0; y < frame.height; y += stepY) {
    for (int x = 0; x < frame.width; x += stepX) {
      const size_t idx = (static_cast<size_t>(y) * frame.width + x) * 4;
      if (frame.bgra[idx] > 3 || frame.bgra[idx + 1] > 3 || frame.bgra[idx + 2] > 3) {
        return true;
      }
    }
  }
  return false;
}

bool CaptureViaDesktopBitBlt(const RECT& rc, CapturedFrame& out) {
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  if (w <= 0 || h <= 0) return false;

  HDC screenDc = GetDC(nullptr);
  if (!screenDc) return false;
  HDC memDc = CreateCompatibleDC(screenDc);
  if (!memDc) {
    ReleaseDC(nullptr, screenDc);
    return false;
  }

  BITMAPINFO bmi{};
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = w;
  bmi.bmiHeader.biHeight = -h;  // top-down
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  void* bits = nullptr;
  HBITMAP dib = CreateDIBSection(screenDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!dib || !bits) {
    if (dib) DeleteObject(dib);
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);
    return false;
  }

  HGDIOBJ old = SelectObject(memDc, dib);
  const BOOL ok = BitBlt(memDc, 0, 0, w, h, screenDc, rc.left, rc.top, SRCCOPY);
  if (ok) {
    out.width = w;
    out.height = h;
    out.bgra.resize(static_cast<size_t>(w) * h * 4);
    std::memcpy(out.bgra.data(), bits, out.bgra.size());
  }

  SelectObject(memDc, old);
  DeleteObject(dib);
  DeleteDC(memDc);
  ReleaseDC(nullptr, screenDc);
  return ok != FALSE && FrameHasNonBlackPixels(out);
}

bool CaptureViaDxgi(const RECT& rc, CapturedFrame& out) {
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  if (w <= 0 || h <= 0) return false;

  ComPtr<IDXGIFactory1> factory;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) || !factory) return false;

  const POINT center{(rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2};

  for (UINT a = 0;; ++a) {
    ComPtr<IDXGIAdapter1> adapter;
    if (factory->EnumAdapters1(a, &adapter) == DXGI_ERROR_NOT_FOUND) break;

    for (UINT o = 0;; ++o) {
      ComPtr<IDXGIOutput> output;
      if (adapter->EnumOutputs(o, &output) == DXGI_ERROR_NOT_FOUND) break;

      DXGI_OUTPUT_DESC desc{};
      if (FAILED(output->GetDesc(&desc))) continue;
      if (!PtInRect(&desc.DesktopCoordinates, center)) continue;

      ComPtr<IDXGIOutput1> output1;
      if (FAILED(output.As(&output1)) || !output1) continue;

      D3D_FEATURE_LEVEL fl{};
      ComPtr<ID3D11Device> device;
      ComPtr<ID3D11DeviceContext> ctx;
      if (FAILED(D3D11CreateDevice(
              adapter.Get(),
              D3D_DRIVER_TYPE_UNKNOWN,
              nullptr,
              D3D11_CREATE_DEVICE_BGRA_SUPPORT,
              nullptr,
              0,
              D3D11_SDK_VERSION,
              &device,
              &fl,
              &ctx))) {
        continue;
      }

      ComPtr<IDXGIOutputDuplication> dup;
      if (FAILED(output1->DuplicateOutput(device.Get(), &dup)) || !dup) continue;

      DXGI_OUTDUPL_FRAME_INFO info{};
      ComPtr<IDXGIResource> res;
      if (FAILED(dup->AcquireNextFrame(50, &info, &res)) || !res) {
        dup->ReleaseFrame();
        continue;
      }

      ComPtr<ID3D11Texture2D> gpuTex;
      if (FAILED(res.As(&gpuTex)) || !gpuTex) {
        dup->ReleaseFrame();
        continue;
      }

      D3D11_TEXTURE2D_DESC td{};
      gpuTex->GetDesc(&td);

      D3D11_TEXTURE2D_DESC sd = td;
      sd.Usage = D3D11_USAGE_STAGING;
      sd.BindFlags = 0;
      sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
      sd.MiscFlags = 0;

      ComPtr<ID3D11Texture2D> staging;
      if (SUCCEEDED(device->CreateTexture2D(&sd, nullptr, &staging)) && staging) {
        ctx->CopyResource(staging.Get(), gpuTex.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(ctx->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
          const int monLeft = desc.DesktopCoordinates.left;
          const int monTop = desc.DesktopCoordinates.top;
          const int srcX0 = std::clamp(static_cast<int>(rc.left - monLeft), 0, static_cast<int>(td.Width));
          const int srcY0 = std::clamp(static_cast<int>(rc.top - monTop), 0, static_cast<int>(td.Height));
          const int srcX1 = std::clamp(static_cast<int>(rc.right - monLeft), 0, static_cast<int>(td.Width));
          const int srcY1 = std::clamp(static_cast<int>(rc.bottom - monTop), 0, static_cast<int>(td.Height));
          const int cw = srcX1 - srcX0;
          const int ch = srcY1 - srcY0;
          if (cw > 0 && ch > 0) {
            out.width = cw;
            out.height = ch;
            out.bgra.resize(static_cast<size_t>(cw) * ch * 4);
            const auto* base = static_cast<const uint8_t*>(mapped.pData);
            for (int y = 0; y < ch; ++y) {
              const uint8_t* srcRow = base + static_cast<size_t>(srcY0 + y) * mapped.RowPitch +
                                      static_cast<size_t>(srcX0) * 4;
              uint8_t* dstRow = out.bgra.data() + static_cast<size_t>(y) * cw * 4;
              std::memcpy(dstRow, srcRow, static_cast<size_t>(cw) * 4);
            }
          }
          ctx->Unmap(staging.Get(), 0);
        }
      }
      dup->ReleaseFrame();
      if (FrameHasNonBlackPixels(out)) return true;
    }
  }
  return false;
}

bool CaptureViaPrintWindow(HWND hwnd, CapturedFrame& out) {
  if (!hwnd || !IsWindow(hwnd)) return false;

  RECT winRc{};
  RECT clientRc{};
  if (!GetWindowRect(hwnd, &winRc) || !GetClientRect(hwnd, &clientRc)) return false;

  const int winW = winRc.right - winRc.left;
  const int winH = winRc.bottom - winRc.top;
  const int cliW = clientRc.right - clientRc.left;
  const int cliH = clientRc.bottom - clientRc.top;
  if (winW <= 0 || winH <= 0 || cliW <= 0 || cliH <= 0) return false;

  POINT clientTL{0, 0};
  ClientToScreen(hwnd, &clientTL);
  const int offX = std::clamp(static_cast<int>(clientTL.x - winRc.left), 0, winW - 1);
  const int offY = std::clamp(static_cast<int>(clientTL.y - winRc.top), 0, winH - 1);
  const int copyW = std::min(cliW, winW - offX);
  const int copyH = std::min(cliH, winH - offY);
  if (copyW <= 0 || copyH <= 0) return false;

  HDC refDc = GetDC(nullptr);
  if (!refDc) return false;
  HDC winDc = CreateCompatibleDC(refDc);
  HDC cliDc = CreateCompatibleDC(refDc);

  BITMAPINFO bmi{};
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = copyW;
  bmi.bmiHeader.biHeight = -copyH;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  HBITMAP winBmp = CreateCompatibleBitmap(refDc, winW, winH);
  void* bits = nullptr;
  HBITMAP cliDib = CreateDIBSection(refDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);

  bool success = false;
  if (winDc && cliDc && winBmp && cliDib && bits) {
    HGDIOBJ oldWin = SelectObject(winDc, winBmp);
    HGDIOBJ oldCli = SelectObject(cliDc, cliDib);
    if (PrintWindow(hwnd, winDc, PW_RENDERFULLCONTENT)) {
      if (BitBlt(cliDc, 0, 0, copyW, copyH, winDc, offX, offY, SRCCOPY)) {
        out.width = copyW;
        out.height = copyH;
        out.bgra.resize(static_cast<size_t>(copyW) * copyH * 4);
        std::memcpy(out.bgra.data(), bits, out.bgra.size());
        success = FrameHasNonBlackPixels(out);
      }
    }
    SelectObject(cliDc, oldCli);
    SelectObject(winDc, oldWin);
  }

  if (cliDib) DeleteObject(cliDib);
  if (winBmp) DeleteObject(winBmp);
  if (cliDc) DeleteDC(cliDc);
  if (winDc) DeleteDC(winDc);
  ReleaseDC(nullptr, refDc);
  return success;
}

std::vector<uint8_t> CropAndScaleBgra(
    const CapturedFrame& frame,
    int x0,
    int y0,
    int cw,
    int ch,
    int scale) {
  const int outW = cw * scale;
  const int outH = ch * scale;
  std::vector<uint8_t> buf(static_cast<size_t>(outW) * outH * 4);

  for (int y = 0; y < ch; ++y) {
    const uint8_t* srcRow = frame.bgra.data() +
                            (static_cast<size_t>(y0 + y) * frame.width + x0) * 4;
    for (int sy = 0; sy < scale; ++sy) {
      uint8_t* dstRow = buf.data() + static_cast<size_t>(y * scale + sy) * outW * 4;
      if (scale == 1) {
        std::memcpy(dstRow, srcRow, static_cast<size_t>(cw) * 4);
      } else {
        for (int x = 0; x < cw; ++x) {
          const uint8_t b = srcRow[x * 4 + 0];
          const uint8_t g = srcRow[x * 4 + 1];
          const uint8_t r = srcRow[x * 4 + 2];
          for (int sx = 0; sx < scale; ++sx) {
            const size_t di = static_cast<size_t>(x * scale + sx) * 4;
            dstRow[di + 0] = b;
            dstRow[di + 1] = g;
            dstRow[di + 2] = r;
            dstRow[di + 3] = 255;
          }
        }
      }
    }
  }
  return buf;
}

winrt::Windows::Media::Ocr::OcrEngine CreateBestOcrEngine() {
  using namespace winrt::Windows::Globalization;
  using namespace winrt::Windows::Media::Ocr;

  try {
    Language enUs(L"en-US");
    if (OcrEngine::IsLanguageSupported(enUs)) {
      if (auto engine = OcrEngine::TryCreateFromLanguage(enUs)) {
        return engine;
      }
    }
  } catch (...) {
  }

  try {
    return OcrEngine::TryCreateFromUserProfileLanguages();
  } catch (...) {
    return nullptr;
  }
}

std::vector<OcrLineCandidate> RunOcrOnRegion(
    const winrt::Windows::Media::Ocr::OcrEngine& engine,
    const CapturedFrame& frame,
    int x0,
    int y0,
    int cw,
    int ch,
    int scale) {
  using namespace winrt::Windows::Graphics::Imaging;
  using namespace winrt::Windows::Storage::Streams;

  std::vector<OcrLineCandidate> out;
  if (!engine || cw <= 4 || ch <= 4) return out;

  const std::vector<uint8_t> scaled = CropAndScaleBgra(frame, x0, y0, cw, ch, scale);
  const int outW = cw * scale;
  const int outH = ch * scale;

  try {
    DataWriter writer;
    writer.WriteBytes(scaled);
    IBuffer buffer = writer.DetachBuffer();
    SoftwareBitmap bmp = SoftwareBitmap::CreateCopyFromBuffer(
        buffer, BitmapPixelFormat::Bgra8, outW, outH, BitmapAlphaMode::Ignore);

    auto result = engine.RecognizeAsync(bmp).get();
    if (!result) return out;

    for (const auto& line : result.Lines()) {
      const std::string text = TrimAscii(WideToUtf8(line.Text()));
      if (text.empty()) continue;

      double minY = outH;
      double maxY = 0.0;
      double maxH = 0.0;
      for (const auto& word : line.Words()) {
        const auto br = word.BoundingRect();
        minY = std::min(minY, static_cast<double>(br.Y));
        maxY = std::max(maxY, static_cast<double>(br.Y + br.Height));
        maxH = std::max(maxH, static_cast<double>(br.Height));
      }
      if (maxH <= 0.0) maxH = 16.0;
      const double yCenter = (minY + maxY) * 0.5 / std::max(1, outH);
      out.push_back(OcrLineCandidate{text, yCenter, maxH / scale});
    }
  } catch (...) {
  }
  return out;
}

bool ContainsWord(std::string_view hayUpper, std::string_view wordUpper) {
  const size_t pos = hayUpper.find(wordUpper);
  if (pos == std::string_view::npos) return false;
  const bool leftOk = (pos == 0) || !std::isalnum(static_cast<unsigned char>(hayUpper[pos - 1]));
  const size_t end = pos + wordUpper.size();
  const bool rightOk = (end == hayUpper.size()) || !std::isalnum(static_cast<unsigned char>(hayUpper[end]));
  return leftOk && rightOk;
}

int ExtractPriceFromLine(std::string_view lineUpper, bool& outHasExplicitContext) {
  outHasExplicitContext =
      lineUpper.find("V-BUCK") != std::string_view::npos ||
      lineUpper.find("VBUCK") != std::string_view::npos ||
      lineUpper.find("PURCHASE") != std::string_view::npos;

  // Reject time strings like 23:59:59 or percentages
  if (lineUpper.find(':') != std::string_view::npos ||
      lineUpper.find('%') != std::string_view::npos) {
    return 0;
  }

  // Tokenize potential numeric groups allowing , or . thousands separators
  int bestPrice = 0;
  size_t i = 0;
  while (i < lineUpper.size()) {
    if (!std::isdigit(static_cast<unsigned char>(lineUpper[i]))) {
      ++i;
      continue;
    }
    size_t j = i;
    std::string digits;
    bool validSep = true;
    while (j < lineUpper.size()) {
      const char ch = lineUpper[j];
      if (std::isdigit(static_cast<unsigned char>(ch))) {
        digits.push_back(ch);
        ++j;
      } else if ((ch == ',' || ch == '.') &&
                 j + 3 < lineUpper.size() &&
                 std::isdigit(static_cast<unsigned char>(lineUpper[j + 1])) &&
                 std::isdigit(static_cast<unsigned char>(lineUpper[j + 2])) &&
                 std::isdigit(static_cast<unsigned char>(lineUpper[j + 3])) &&
                 (j + 4 == lineUpper.size() ||
                  !std::isdigit(static_cast<unsigned char>(lineUpper[j + 4])))) {
        ++j;
      } else {
        break;
      }
    }
    if (validSep && !digits.empty() && digits.size() <= 5) {
      const int val = std::atoi(digits.c_str());
      if (val >= 50 && val <= 15000 && (val % 50 == 0 || val % 100 == 0)) {
        bestPrice = val;
        break;
      }
    }
    i = j;
  }
  return bestPrice;
}

std::string DetectItemKind(std::string_view upper) {
  static constexpr const char* kKinds[] = {
      "BUNDLE", "OUTFIT", "PICKAXE", "EMOTE", "GLIDER", "BACK BLING", "WRAP", "JAM TRACK", "CAR BODY"};
  for (const char* k : kKinds) {
    if (ContainsWord(upper, k)) {
      return std::string(k);
    }
  }
  return {};
}

bool IsUiNoiseLine(std::string_view upper) {
  if (upper.size() <= 1) return true;

  static constexpr const char* kExactNoise[] = {
      "PLAY", "SEASON", "LOCKER", "SHOP", "PASSES", "QUESTS", "COMPETE", "CAREER",
      "V-BUCKS", "VBUCKS", "PURCHASE", "HOLD TO PURCHASE", "BUY AS A GIFT",
      "GIFT", "GIFT TO A FRIEND", "BACK", "RETURN", "CANCEL", "CLOSE", "CONTINUE",
      "ITEM SHOP", "FEATURED", "DAILY", "ICON SERIES", "BUNDLES",
      "UNCOMMON", "RARE", "EPIC", "LEGENDARY", "GAMING LEGENDS", "MARVEL SERIES",
      "STAR WARS", "DC SERIES", "DARK SERIES", "SHADOW SERIES", "SLURP SERIES",
      "FROZEN SERIES", "LAVA SERIES", "OUTFIT", "PICKAXE", "EMOTE", "GLIDER",
      "BACK BLING", "BUNDLE", "WRAP", "OWNED", "EQUIP", "CLAIM", "GET V-BUCKS",
      "SELECT STYLES", "VIEW BUNDLE", "INCLUDED ITEMS", "MORE INFO", "ROTATE",
      "CLICK-THROUGH", "READY", "SIMULATED"};

  for (const char* noise : kExactNoise) {
    if (upper == noise) return true;
  }

  if (upper.find("BUY AS A GIFT") != std::string_view::npos ||
      upper.find("HOLD TO PURCHASE") != std::string_view::npos ||
      upper.find("SIMULATED FORTNITE") != std::string_view::npos ||
      upper.find("CLICKS PASSED") != std::string_view::npos ||
      upper.find("ICON SERIES |") != std::string_view::npos ||
      upper.find("LEGENDARY |") != std::string_view::npos ||
      upper.find("EPIC |") != std::string_view::npos ||
      upper.find("RARE |") != std::string_view::npos ||
      upper.find("UNCOMMON |") != std::string_view::npos) {
    return true;
  }

  // Skip pure numbers, timestamps, or long descriptive prose
  bool hasAlpha = false;
  int words = 1;
  for (char c : upper) {
    if (std::isalpha(static_cast<unsigned char>(c))) hasAlpha = true;
    if (c == ' ') ++words;
  }
  if (!hasAlpha) return true;
  if (upper.size() > 48 || words > 7) return true;
  if (upper.find('.') != std::string_view::npos && words >= 4) return true;

  return false;
}

std::string Base64Encode(const std::vector<uint8_t>& data) {
  static constexpr char kTable[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve(((data.size() + 2) / 3) * 4);
  for (size_t i = 0; i < data.size(); i += 3) {
    const uint32_t b0 = data[i];
    const uint32_t b1 = (i + 1 < data.size()) ? data[i + 1] : 0;
    const uint32_t b2 = (i + 2 < data.size()) ? data[i + 2] : 0;
    const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
    out.push_back(kTable[(triple >> 18) & 0x3F]);
    out.push_back(kTable[(triple >> 12) & 0x3F]);
    out.push_back((i + 1 < data.size()) ? kTable[(triple >> 6) & 0x3F] : '=');
    out.push_back((i + 2 < data.size()) ? kTable[triple & 0x3F] : '=');
  }
  return out;
}

uint64_t HashStripBytes(
    int w,
    int h,
    const std::vector<uint8_t>& topRgb,
    const std::vector<uint8_t>& botRgb,
    const std::vector<uint8_t>& leftRgb,
    const std::vector<uint8_t>& rightRgb) noexcept {
  uint64_t hash = 14695981039346656037ULL;
  auto mix = [&hash](uint8_t b) {
    hash ^= b;
    hash *= 1099511628211ULL;
  };
  mix(static_cast<uint8_t>(w & 0xFF));
  mix(static_cast<uint8_t>((w >> 8) & 0xFF));
  mix(static_cast<uint8_t>(h & 0xFF));
  mix(static_cast<uint8_t>((h >> 8) & 0xFF));
  for (uint8_t b : topRgb) mix(b);
  for (uint8_t b : botRgb) mix(b);
  for (uint8_t b : leftRgb) mix(b);
  for (uint8_t b : rightRgb) mix(b);
  return hash;
}

}  // namespace

ShopOcrResult ParseShopOcrLines(const std::vector<OcrLineCandidate>& lines) {
  ShopOcrResult result;
  int bestPriceScore = -1;
  double bestTitleScore = -1.0;

  for (const auto& line : lines) {
    if (!result.rawText.empty()) result.rawText += '\n';
    result.rawText += line.text;

    const std::string upper = ToUpperAscii(line.text);

    if (result.itemKind.empty()) {
      result.itemKind = DetectItemKind(upper);
    }

    bool explicitCtx = false;
    const int price = ExtractPriceFromLine(upper, explicitCtx);
    if (price > 0) {
      int score = 10;
      if (explicitCtx) score += 20;
      // Standalone price line is highly reliable
      bool purePrice = true;
      for (char c : upper) {
        if (std::isalpha(static_cast<unsigned char>(c)) && c != 'V') {
          purePrice = false;
          break;
        }
      }
      if (purePrice) score += 15;
      if (score > bestPriceScore) {
        bestPriceScore = score;
        result.price = price;
      }
    }

    if (!IsUiNoiseLine(upper)) {
      // Score candidate titles by character height + placement above lower action buttons
      double score = line.heightPx;
      if (line.yCenterRatio >= 0.14 && line.yCenterRatio <= 0.65) {
        score += 12.0;
      }
      if (upper == line.text) {
        score += 5.0;  // Fortnite titles render uppercase
      }
      if (score > bestTitleScore) {
        bestTitleScore = score;
        result.itemName = TrimAscii(line.text);
      }
    }
  }

  return result;
}

bool CaptureTargetClientBgra(
    HWND targetHwnd,
    const RECT& clientScreenRect,
    CapturedFrame& outFrame) {
  if (CaptureViaDesktopBitBlt(clientScreenRect, outFrame)) {
    return true;
  }
  if (CaptureViaDxgi(clientScreenRect, outFrame)) {
    return true;
  }
  return CaptureViaPrintWindow(targetHwnd, outFrame);
}

ShopOcrResult RecognizeShopItemFromFrame(
    const CapturedFrame& frame,
    const NormalizedRect& purchaseRect,
    const NormalizedRect& giftRect) {
  ShopOcrResult finalRes;
  if (frame.width <= 0 || frame.height <= 0 || frame.bgra.empty()) {
    return finalRes;
  }

  auto engine = CreateBestOcrEngine();
  if (!engine) {
    return finalRes;
  }

  finalRes.usedOcr = true;

  // Determine the item info column around the calibrated action buttons
  const double btnCenterX = purchaseRect.xPct + purchaseRect.wPct * 0.5;
  const double cropLeftPct = (btnCenterX <= 55.0) ? 0.0 : 48.0;
  const double cropRightPct = (btnCenterX <= 55.0) ? 54.0 : 100.0;
  const double minBtnTop = std::min(purchaseRect.yPct, giftRect.yPct);
  const double maxBtnBot = std::max(purchaseRect.yPct + purchaseRect.hPct,
                                    giftRect.yPct + giftRect.hPct);
  const double cropTopPct = std::max(8.0, minBtnTop - 48.0);
  const double cropBotPct = std::min(96.0, maxBtnBot + 10.0);

  const int x0 = std::clamp(static_cast<int>(frame.width * cropLeftPct / 100.0), 0, frame.width - 1);
  const int y0 = std::clamp(static_cast<int>(frame.height * cropTopPct / 100.0), 0, frame.height - 1);
  const int x1 = std::clamp(static_cast<int>(frame.width * cropRightPct / 100.0), x0 + 1, frame.width);
  const int y1 = std::clamp(static_cast<int>(frame.height * cropBotPct / 100.0), y0 + 1, frame.height);

  const int scale = (x1 - x0 <= 1200) ? 2 : 1;
  auto lines = RunOcrOnRegion(engine, frame, x0, y0, x1 - x0, y1 - y0, scale);
  finalRes = ParseShopOcrLines(lines);
  finalRes.usedOcr = true;

  // Fallback to full client frame if either item title or price wasn't found in the column
  if (finalRes.itemName.empty() || finalRes.price == 0) {
    const int fullScale = (frame.width <= 1400) ? 2 : 1;
    auto fullLines = RunOcrOnRegion(engine, frame, 0, 0, frame.width, frame.height, fullScale);
    ShopOcrResult fullRes = ParseShopOcrLines(fullLines);
    if (finalRes.itemName.empty() && !fullRes.itemName.empty()) {
      finalRes.itemName = std::move(fullRes.itemName);
    }
    if (finalRes.price == 0 && fullRes.price > 0) {
      finalRes.price = fullRes.price;
    }
    if (finalRes.itemKind.empty() && !fullRes.itemKind.empty()) {
      finalRes.itemKind = std::move(fullRes.itemKind);
    }
    if (finalRes.rawText.empty()) {
      finalRes.rawText = std::move(fullRes.rawText);
    }
  }

  return finalRes;
}

bool CaptureVbucksBgStrip(
    HWND targetHwnd,
    const RECT& clientScreenRect,
    const RECT& textClientRect,
    BgStripPatch& outPatch) {
  const int clientW = clientScreenRect.right - clientScreenRect.left;
  const int clientH = clientScreenRect.bottom - clientScreenRect.top;
  if (clientW <= 0 || clientH <= 0) return false;

  const int patchLeft = std::clamp(static_cast<int>(textClientRect.left), 0, clientW - 1);
  const int patchRight = std::clamp(static_cast<int>(textClientRect.right), patchLeft + 1, clientW);
  const int patchTop = std::clamp(static_cast<int>(textClientRect.top), 0, clientH - 1);
  const int patchBot = std::clamp(static_cast<int>(textClientRect.bottom), patchTop + 1, clientH);
  const int patchW = patchRight - patchLeft;
  const int patchH = patchBot - patchTop;
  if (patchW < 4 || patchH < 4) return false;

  constexpr int kGapPx = 2;
  constexpr int kStripPx = 5;
  const int capLeft = std::clamp(patchLeft - kGapPx - kStripPx, 0, clientW - 1);
  const int capRight = std::clamp(patchRight + kGapPx + kStripPx, capLeft + 1, clientW);
  const int capTop = std::clamp(patchTop - kGapPx - kStripPx, 0, clientH - 1);
  const int capBot = std::clamp(patchBot + kGapPx + kStripPx, capTop + 1, clientH);
  const int capW = capRight - capLeft;
  const int capH = capBot - capTop;
  if (capW < 4 || capH < 4) return false;

  const RECT screenStripRc{
      clientScreenRect.left + capLeft,
      clientScreenRect.top + capTop,
      clientScreenRect.left + capRight,
      clientScreenRect.top + capBot};

  CapturedFrame cap;
  bool captured = CaptureViaDesktopBitBlt(screenStripRc, cap);
  if (!captured && GetForegroundWindow() == nullptr) {
    CapturedFrame full;
    if (CaptureViaPrintWindow(targetHwnd, full) &&
        full.width >= capRight && full.height >= capBot) {
      cap.width = capW;
      cap.height = capH;
      cap.bgra.resize(static_cast<size_t>(capW) * capH * 4);
      for (int y = 0; y < capH; ++y) {
        const uint8_t* src = full.bgra.data() +
                             (static_cast<size_t>(capTop + y) * full.width + capLeft) * 4;
        uint8_t* dst = cap.bgra.data() + static_cast<size_t>(y) * capW * 4;
        std::memcpy(dst, src, static_cast<size_t>(capW) * 4);
      }
      captured = true;
    }
  }
  if (!captured || cap.width != capW || cap.height != capH) {
    return false;
  }

  const int localX0 = patchLeft - capLeft;
  const int localY0 = patchTop - capTop;
  const int topY0 = 0;
  const int topY1 = std::max(1, localY0 - kGapPx);
  const int botY0 = std::min(capH - 1, localY0 + patchH + kGapPx);
  const int botY1 = capH;
  const int leftX0 = 0;
  const int leftX1 = std::max(1, localX0 - kGapPx);
  const int rightX0 = std::min(capW - 1, localX0 + patchW + kGapPx);
  const int rightX1 = capW;

  auto sampleHorizEdge = [&](int yStart, int yEnd) {
    std::vector<uint8_t> raw(static_cast<size_t>(patchW) * 3, 0);
    const int count = std::max(1, yEnd - yStart);
    for (int x = 0; x < patchW; ++x) {
      const int cx = std::clamp(localX0 + x, 0, capW - 1);
      int sumR = 0, sumG = 0, sumB = 0;
      for (int y = yStart; y < yEnd; ++y) {
        const size_t idx = (static_cast<size_t>(y) * capW + cx) * 4;
        sumB += cap.bgra[idx + 0];
        sumG += cap.bgra[idx + 1];
        sumR += cap.bgra[idx + 2];
      }
      raw[static_cast<size_t>(x) * 3 + 0] = static_cast<uint8_t>(sumR / count);
      raw[static_cast<size_t>(x) * 3 + 1] = static_cast<uint8_t>(sumG / count);
      raw[static_cast<size_t>(x) * 3 + 2] = static_cast<uint8_t>(sumB / count);
    }
    return raw;
  };

  auto sampleVertEdge = [&](int xStart, int xEnd) {
    std::vector<uint8_t> raw(static_cast<size_t>(patchH) * 3, 0);
    const int count = std::max(1, xEnd - xStart);
    for (int y = 0; y < patchH; ++y) {
      const int cy = std::clamp(localY0 + y, 0, capH - 1);
      int sumR = 0, sumG = 0, sumB = 0;
      for (int x = xStart; x < xEnd; ++x) {
        const size_t idx = (static_cast<size_t>(cy) * capW + x) * 4;
        sumB += cap.bgra[idx + 0];
        sumG += cap.bgra[idx + 1];
        sumR += cap.bgra[idx + 2];
      }
      raw[static_cast<size_t>(y) * 3 + 0] = static_cast<uint8_t>(sumR / count);
      raw[static_cast<size_t>(y) * 3 + 1] = static_cast<uint8_t>(sumG / count);
      raw[static_cast<size_t>(y) * 3 + 2] = static_cast<uint8_t>(sumB / count);
    }
    return raw;
  };

  const std::vector<uint8_t> topRgb = sampleHorizEdge(topY0, topY1);
  const std::vector<uint8_t> botRgb = sampleHorizEdge(botY0, botY1);
  const std::vector<uint8_t> leftRgb = sampleVertEdge(leftX0, leftX1);
  const std::vector<uint8_t> rightRgb = sampleVertEdge(rightX0, rightX1);

  outPatch.width = patchW;
  outPatch.height = patchH;
  outPatch.hash = HashStripBytes(patchW, patchH, topRgb, botRgb, leftRgb, rightRgb);
  outPatch.topBase64 = Base64Encode(topRgb);
  outPatch.botBase64 = Base64Encode(botRgb);
  outPatch.leftBase64 = Base64Encode(leftRgb);
  outPatch.rightBase64 = Base64Encode(rightRgb);
  return true;
}

}  // namespace fn_overlay
