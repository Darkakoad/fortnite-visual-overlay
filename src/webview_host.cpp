#include "webview_host.hpp"

#include <ShlObj.h>
#include <Shlwapi.h>
#include <wincrypt.h>
#include <windowsx.h>
#include <wrl/event.h>

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <fstream>

#include "resource.h"

namespace fn_overlay {
namespace {

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

std::wstring ResolveExecutableDirectory() {
  wchar_t exePath[MAX_PATH]{};
  const DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) {
    return {};
  }
  std::wstring path(exePath, len);
  const size_t slash = path.find_last_of(L"\\/");
  if (slash == std::wstring::npos) {
    return {};
  }
  path.resize(slash);
  return path;
}

std::wstring ToLowerWide(std::wstring_view s) {
  std::wstring out(s);
  for (wchar_t& ch : out) {
    ch = static_cast<wchar_t>(std::towlower(ch));
  }
  return out;
}

int ScoreBurbankFontCandidate(std::wstring_view lowerName, std::wstring_view lowerExt) noexcept {
  if (lowerExt != L".otf" && lowerExt != L".ttf") {
    return -1;
  }
  if (lowerName.find(L"burbank") == std::wstring_view::npos) {
    return -1;
  }
  int score = 10;
  if (lowerName.find(L"burbanksmall-black") != std::wstring_view::npos ||
      lowerName.find(L"burbank small black") != std::wstring_view::npos) {
    score = 100;
  } else if (lowerName.find(L"burbanksmall") != std::wstring_view::npos ||
             lowerName.find(L"burbank small") != std::wstring_view::npos) {
    score = 60;
  } else if (lowerName.find(L"black") != std::wstring_view::npos) {
    score = 40;
  }
  if (lowerExt == L".otf") {
    score += 1;
  }
  return score;
}

std::vector<std::wstring> DefaultFontSearchDirectories() {
  std::vector<std::wstring> dirs;
  const std::wstring exeDir = ResolveExecutableDirectory();
  if (!exeDir.empty()) {
    dirs.push_back(exeDir);
  }
  PWSTR localAppData = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData)) && localAppData) {
    dirs.push_back(std::wstring(localAppData) + L"\\Microsoft\\Windows\\Fonts");
    CoTaskMemFree(localAppData);
  }
  dirs.push_back(L"C:\\Windows\\Fonts");
  return dirs;
}

std::string EncodeBase64Crypt(const std::vector<uint8_t>& bytes) {
  if (bytes.empty()) return {};
  DWORD wideLen = 0;
  constexpr DWORD kFlags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
  if (!CryptBinaryToStringW(
          bytes.data(), static_cast<DWORD>(bytes.size()), kFlags, nullptr, &wideLen) ||
      wideLen == 0) {
    return {};
  }
  std::wstring wideB64(wideLen, L'\0');
  if (!CryptBinaryToStringW(
          bytes.data(), static_cast<DWORD>(bytes.size()), kFlags, wideB64.data(), &wideLen)) {
    return {};
  }
  while (!wideB64.empty() && wideB64.back() == L'\0') {
    wideB64.pop_back();
  }
  std::string out;
  out.reserve(wideB64.size());
  for (wchar_t wc : wideB64) {
    out.push_back(static_cast<char>(wc & 0x7F));
  }
  return out;
}

std::wstring Utf8ToWide(std::string_view utf8) {
  if (utf8.empty()) return {};
  const int needed = MultiByteToWideChar(
      CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  if (needed <= 0) return {};
  std::wstring out(static_cast<size_t>(needed), L'\0');
  MultiByteToWideChar(
      CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
  return out;
}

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

bool LoadEmbeddedHtmlResource(const void*& outPtr, DWORD& outSize) noexcept {
  HMODULE hMod = GetModuleHandleW(nullptr);
  HRSRC hRes = FindResourceW(hMod, MAKEINTRESOURCEW(IDR_UI_HTML), RT_RCDATA);
  if (!hRes) return false;
  HGLOBAL hMem = LoadResource(hMod, hRes);
  if (!hMem) return false;
  outSize = SizeofResource(hMod, hRes);
  outPtr = LockResource(hMem);
  return outPtr != nullptr && outSize > 0;
}

COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS MakeVirtualKeys(WPARAM wParam) noexcept {
  COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS keys = COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_NONE;
  if (wParam & MK_LBUTTON) keys |= COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_LEFT_BUTTON;
  if (wParam & MK_RBUTTON) keys |= COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_RIGHT_BUTTON;
  if (wParam & MK_SHIFT) keys |= COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_SHIFT;
  if (wParam & MK_CONTROL) keys |= COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_CONTROL;
  if (wParam & MK_MBUTTON) keys |= COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_MIDDLE_BUTTON;
  if (wParam & MK_XBUTTON1) keys |= COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_X_BUTTON1;
  if (wParam & MK_XBUTTON2) keys |= COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_X_BUTTON2;
  return keys;
}

}  // namespace

bool LoadBurbankFontDataUri(
    EmbeddedFontAsset& outAsset,
    const std::vector<std::wstring>& searchDirsOverride,
    std::string_view customFontPathUtf8) {
  outAsset = EmbeddedFontAsset{};
  std::filesystem::path bestPath;
  std::string bestFormat;
  std::string bestMime;

  if (!customFontPathUtf8.empty()) {
    const std::filesystem::path customPath(Utf8ToWide(customFontPathUtf8));
    std::error_code ec;
    if (std::filesystem::exists(customPath, ec) && std::filesystem::is_regular_file(customPath, ec)) {
      const std::wstring lowerExt = ToLowerWide(customPath.extension().wstring());
      if (lowerExt == L".otf" || lowerExt == L".ttf") {
        bestPath = customPath;
        bestFormat = (lowerExt == L".otf") ? "opentype" : "truetype";
        bestMime = (lowerExt == L".otf") ? "font/otf" : "font/ttf";
      }
    }
  }

  const std::vector<std::wstring> dirs =
      searchDirsOverride.empty() ? DefaultFontSearchDirectories() : searchDirsOverride;

  for (const std::wstring& dir : dirs) {
    if (!bestPath.empty()) break;
    std::error_code ec;
    if (dir.empty() || !std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
      continue;
    }

    int bestScore = -1;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
      if (ec) break;
      if (!entry.is_regular_file(ec)) continue;
      const auto& p = entry.path();
      const std::wstring lowerName = ToLowerWide(p.filename().wstring());
      const std::wstring lowerExt = ToLowerWide(p.extension().wstring());
      const int score = ScoreBurbankFontCandidate(lowerName, lowerExt);
      if (score > bestScore) {
        bestScore = score;
        bestPath = p;
        if (lowerExt == L".otf") {
          bestFormat = "opentype";
          bestMime = "font/otf";
        } else {
          bestFormat = "truetype";
          bestMime = "font/ttf";
        }
      }
    }
    if (bestScore >= 0) {
      break;
    }
  }

  if (bestPath.empty()) {
    return false;
  }

  std::ifstream file(bestPath, std::ios::binary | std::ios::ate);
  if (!file.is_open()) {
    return false;
  }
  const std::streamsize size = file.tellg();
  if (size <= 0 || size > 32 * 1024 * 1024) {
    return false;
  }
  std::vector<uint8_t> bytes(static_cast<size_t>(size));
  file.seekg(0, std::ios::beg);
  if (!file.read(reinterpret_cast<char*>(bytes.data()), size)) {
    return false;
  }

  const std::string b64 = EncodeBase64Crypt(bytes);
  if (b64.empty()) {
    return false;
  }

  outAsset.filePath = bestPath.wstring();
  outAsset.format = bestFormat;
  outAsset.dataUri = "data:" + bestMime + ";base64," + b64;
  return true;
}

std::wstring BuildBurbankFontInjectionScript(const EmbeddedFontAsset& asset) {
  if (asset.dataUri.empty() || asset.format.empty()) {
    return {};
  }
  std::string js;
  js.reserve(asset.dataUri.size() + 512);
  js += "(function(){var css=\"@font-face { font-family: 'BurbankActive'; src: url('";
  js += asset.dataUri;
  js += "') format('";
  js += asset.format;
  js += "'); font-weight: 100 900; font-style: normal; } ";
  js += ".vbucks-amount, .purchase-btn-label, .fortnite-hud-text { font-family: 'BurbankActive', sans-serif !important; font-weight: 900 !important; }\";";
  js += "function apply(){if(document.getElementById('fn-burbank-font-style'))return;";
  js += "var p=document.head||document.documentElement;if(!p)return;";
  js += "var s=document.createElement('style');s.id='fn-burbank-font-style';s.textContent=css;p.appendChild(s);}";
  js += "if(document.head||document.documentElement){apply();}else{document.addEventListener('DOMContentLoaded',apply,{once:true});}})();";
  return Utf8ToWide(js);
}

WebViewHost::~WebViewHost() {
  if (alive_) {
    *alive_ = false;
  }
  if (webview_) {
    webview_->remove_WebMessageReceived(webMessageToken_);
    webview_->remove_WebResourceRequested(webResourceToken_);
  }
  if (compositionController_) {
    compositionController_->remove_CursorChanged(cursorChangedToken_);
    compositionController_->put_RootVisualTarget(nullptr);
  }
  if (controller_) {
    controller_->Close();
  }
  if (dcompTarget_) {
    dcompTarget_->SetRoot(nullptr);
  }
  if (dcompDevice_) {
    dcompDevice_->Commit();
  }
}

bool WebViewHost::InitDComp(HWND hwnd) {
  const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
  D3D_FEATURE_LEVEL fl{};
  HRESULT hr = D3D11CreateDevice(
      nullptr,
      D3D_DRIVER_TYPE_HARDWARE,
      nullptr,
      flags,
      nullptr,
      0,
      D3D11_SDK_VERSION,
      &d3dDevice_,
      &fl,
      nullptr);

  if (FAILED(hr)) {
    hr = D3D11CreateDevice(
        nullptr,
        D3D_DRIVER_TYPE_WARP,
        nullptr,
        flags,
        nullptr,
        0,
        D3D11_SDK_VERSION,
        &d3dDevice_,
        &fl,
        nullptr);
  }

  ComPtr<IDXGIDevice> dxgiDevice;
  if (SUCCEEDED(hr) && d3dDevice_) {
    d3dDevice_.As(&dxgiDevice);
  }

  hr = DCompositionCreateDevice(dxgiDevice.Get(), IID_PPV_ARGS(&dcompDevice_));
  if (FAILED(hr) || !dcompDevice_) {
    return false;
  }

  hr = dcompDevice_->CreateTargetForHwnd(hwnd, TRUE, &dcompTarget_);
  if (FAILED(hr) || !dcompTarget_) {
    return false;
  }

  hr = dcompDevice_->CreateVisual(&dcompRootVisual_);
  if (FAILED(hr) || !dcompRootVisual_) {
    return false;
  }

  hr = dcompTarget_->SetRoot(dcompRootVisual_.Get());
  if (FAILED(hr)) {
    return false;
  }

  dcompDevice_->Commit();
  return true;
}

bool WebViewHost::Initialize(
    HWND hwnd,
    std::wstring userDataFolder,
    MessageCallback onMessage,
    ReadyCallback onReady) {
  hwnd_ = hwnd;
  userDataFolder_ = std::move(userDataFolder);
  onMessage_ = std::move(onMessage);
  onReady_ = std::move(onReady);
  currentCursor_ = LoadCursorW(nullptr, IDC_ARROW);

  if (!InitDComp(hwnd)) {
    return false;
  }

  const auto alive = alive_;
  const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
      nullptr,
      userDataFolder_.empty() ? nullptr : userDataFolder_.c_str(),
      nullptr,
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [this, alive](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
            if (*alive) {
              OnEnvironmentCreated(result, env);
            }
            return S_OK;
          })
          .Get());

  return SUCCEEDED(hr);
}

void WebViewHost::OnEnvironmentCreated(HRESULT result, ICoreWebView2Environment* env) {
  if (FAILED(result) || !env) return;
  env_ = env;

  ComPtr<ICoreWebView2Environment3> env3;
  if (FAILED(env_.As(&env3)) || !env3) return;

  const auto alive = alive_;
  env3->CreateCoreWebView2CompositionController(
      hwnd_,
      Callback<ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler>(
          [this, alive](HRESULT hr, ICoreWebView2CompositionController* comp) -> HRESULT {
            if (*alive) {
              OnControllerCreated(hr, comp);
            }
            return S_OK;
          })
          .Get());
}

void WebViewHost::OnControllerCreated(
    HRESULT result, ICoreWebView2CompositionController* controller) {
  if (FAILED(result) || !controller) return;

  compositionController_ = controller;
  compositionController_.As(&controller_);
  if (!controller_) return;

  controller_->get_CoreWebView2(&webview_);
  if (!webview_) return;

  // Transparent background (alpha = 0)
  ComPtr<ICoreWebView2Controller2> controller2;
  if (SUCCEEDED(controller_.As(&controller2)) && controller2) {
    COREWEBVIEW2_COLOR transparentColor{0, 0, 0, 0};
    controller2->put_DefaultBackgroundColor(transparentColor);
  }

  // Bind WebView2 visual output to DirectComposition visual
  compositionController_->put_RootVisualTarget(dcompRootVisual_.Get());
  dcompDevice_->Commit();

  const auto alive = alive_;
  compositionController_->add_CursorChanged(
      Callback<ICoreWebView2CursorChangedEventHandler>(
          [this, alive](ICoreWebView2CompositionController* sender, IUnknown*) -> HRESULT {
            if (!*alive) return S_OK;
            HCURSOR cur = nullptr;
            if (SUCCEEDED(sender->get_Cursor(&cur)) && cur) {
              currentCursor_ = cur;
              SetCursor(cur);
            }
            return S_OK;
          })
          .Get(),
      &cursorChangedToken_);

  ConfigureWebView();
  LoadEmbeddedBundle();

  RECT rc{};
  GetClientRect(hwnd_, &rc);
  Resize(rc.right - rc.left, rc.bottom - rc.top);

  if (!readyFired_ && onReady_) {
    readyFired_ = true;
    onReady_();
  }
}

void WebViewHost::ConfigureWebView() {
  ComPtr<ICoreWebView2Settings> settings;
  if (SUCCEEDED(webview_->get_Settings(&settings)) && settings) {
    settings->put_AreDefaultContextMenusEnabled(FALSE);
    settings->put_AreDevToolsEnabled(FALSE);
    settings->put_IsStatusBarEnabled(FALSE);
    settings->put_IsZoomControlEnabled(FALSE);
    settings->put_AreDefaultScriptDialogsEnabled(FALSE);
    ComPtr<ICoreWebView2Settings3> settings3;
    if (SUCCEEDED(settings.As(&settings3)) && settings3) {
      settings3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
    }
  }

  const auto alive = alive_;
  webview_->add_WebMessageReceived(
      Callback<ICoreWebView2WebMessageReceivedEventHandler>(
          [this, alive](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
            if (!*alive) return S_OK;
            LPWSTR rawJson = nullptr;
            if (SUCCEEDED(args->get_WebMessageAsJson(&rawJson)) && rawJson) {
              const std::string utf8 = WideToUtf8(rawJson);
              CoTaskMemFree(rawJson);
              if (onMessage_) {
                onMessage_(utf8);
              }
            }
            return S_OK;
          })
          .Get(),
      &webMessageToken_);

  // Serve embedded single-file UI directly from in-memory RCDATA resource
  webview_->AddWebResourceRequestedFilter(
      L"https://fortnite-overlay.local/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

  webview_->add_WebResourceRequested(
      Callback<ICoreWebView2WebResourceRequestedEventHandler>(
          [this, alive](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
            if (!*alive || !env_) return S_OK;
            ComPtr<ICoreWebView2WebResourceRequest> req;
            if (FAILED(args->get_Request(&req)) || !req) return S_OK;

            LPWSTR uri = nullptr;
            req->get_Uri(&uri);
            std::wstring uriStr = uri ? uri : L"";
            if (uri) CoTaskMemFree(uri);

            if (uriStr.rfind(L"https://fortnite-overlay.local/", 0) == 0) {
              const void* data = nullptr;
              DWORD size = 0;
              if (LoadEmbeddedHtmlResource(data, size)) {
                ComPtr<IStream> stream;
                stream.Attach(SHCreateMemStream(static_cast<const BYTE*>(data), size));
                if (stream) {
                  ComPtr<ICoreWebView2WebResourceResponse> resp;
                  if (SUCCEEDED(env_->CreateWebResourceResponse(
                          stream.Get(),
                          200,
                          L"OK",
                          L"Content-Type: text/html; charset=utf-8\r\nCache-Control: no-store",
                          &resp))) {
                    args->put_Response(resp.Get());
                  }
                }
              }
            }
            return S_OK;
          })
          .Get(),
      &webResourceToken_);
}

void WebViewHost::LoadEmbeddedBundle() {
  if (!webview_) return;
  webview_->Navigate(L"https://fortnite-overlay.local/index.html");
}

void WebViewHost::Resize(int width, int height) noexcept {
  if (!controller_) return;
  if (width <= 0 || height <= 0) return;
  RECT bounds{0, 0, width, height};
  controller_->put_Bounds(bounds);
  if (dcompDevice_) {
    dcompDevice_->Commit();
  }
}

void WebViewHost::SetVisible(bool visible) noexcept {
  if (!controller_) return;
  controller_->put_IsVisible(visible ? TRUE : FALSE);
  if (dcompDevice_) {
    dcompDevice_->Commit();
  }
}

void WebViewHost::FocusWebView() noexcept {
  if (!controller_) return;
  controller_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

void WebViewHost::PostJson(std::string_view jsonUtf8) noexcept {
  if (!webview_ || jsonUtf8.empty()) return;
  const std::wstring wide = Utf8ToWide(jsonUtf8);
  if (!wide.empty()) {
    webview_->PostWebMessageAsJson(wide.c_str());
  }
}

void WebViewHost::SendMouseMessage(UINT msg, WPARAM wParam, LPARAM lParam) noexcept {
  if (!compositionController_) return;

  POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
  UINT32 mouseData = 0;
  COREWEBVIEW2_MOUSE_EVENT_KIND kind{};
  bool valid = true;

  switch (msg) {
    case WM_MOUSEMOVE:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_MOVE;
      break;
    case WM_MOUSELEAVE:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_LEAVE;
      pt = POINT{-1, -1};
      break;
    case WM_LBUTTONDOWN:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_LEFT_BUTTON_DOWN;
      break;
    case WM_LBUTTONUP:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_LEFT_BUTTON_UP;
      break;
    case WM_LBUTTONDBLCLK:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_LEFT_BUTTON_DOUBLE_CLICK;
      break;
    case WM_RBUTTONDOWN:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_RIGHT_BUTTON_DOWN;
      break;
    case WM_RBUTTONUP:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_RIGHT_BUTTON_UP;
      break;
    case WM_RBUTTONDBLCLK:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_RIGHT_BUTTON_DOUBLE_CLICK;
      break;
    case WM_MBUTTONDOWN:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_MIDDLE_BUTTON_DOWN;
      break;
    case WM_MBUTTONUP:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_MIDDLE_BUTTON_UP;
      break;
    case WM_MOUSEWHEEL:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_WHEEL;
      mouseData = static_cast<UINT32>(GET_WHEEL_DELTA_WPARAM(wParam));
      ScreenToClient(hwnd_, &pt);
      break;
    case WM_MOUSEHWHEEL:
      kind = COREWEBVIEW2_MOUSE_EVENT_KIND_HORIZONTAL_WHEEL;
      mouseData = static_cast<UINT32>(GET_WHEEL_DELTA_WPARAM(wParam));
      ScreenToClient(hwnd_, &pt);
      break;
    default:
      valid = false;
      break;
  }

  if (valid) {
    compositionController_->SendMouseInput(
        kind, MakeVirtualKeys(wParam), mouseData, pt);
  }
}

bool WebViewHost::CapturePreviewPng(std::function<void(HRESULT, std::string)> callback) {
  if (!webview_) return false;
  ComPtr<IStream> memStream;
  memStream.Attach(SHCreateMemStream(nullptr, 0));
  if (!memStream) return false;

  const HRESULT hr = webview_->CapturePreview(
      COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG,
      memStream.Get(),
      Callback<ICoreWebView2CapturePreviewCompletedHandler>(
          [memStream, cb = std::move(callback)](HRESULT result) -> HRESULT {
            std::string pngBytes;
            if (SUCCEEDED(result)) {
              STATSTG stat{};
              if (SUCCEEDED(memStream->Stat(&stat, STATFLAG_NONAME))) {
                const ULONG size = static_cast<ULONG>(stat.cbSize.QuadPart);
                if (size > 0) {
                  LARGE_INTEGER zero{};
                  memStream->Seek(zero, STREAM_SEEK_SET, nullptr);
                  pngBytes.resize(size);
                  ULONG readBytes = 0;
                  memStream->Read(pngBytes.data(), size, &readBytes);
                  pngBytes.resize(readBytes);
                }
              }
            }
            if (cb) cb(result, std::move(pngBytes));
            return S_OK;
          })
          .Get());

  return SUCCEEDED(hr);
}

bool WebViewHost::ExecuteScript(
    std::wstring_view script,
    std::function<void(HRESULT, std::wstring)> callback) {
  if (!webview_ || script.empty()) return false;
  std::wstring scriptStr(script);
  const HRESULT hr = webview_->ExecuteScript(
      scriptStr.c_str(),
      Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
          [cb = std::move(callback)](HRESULT errorCode, LPCWSTR resultObjectAsJson) -> HRESULT {
            if (cb) {
              cb(errorCode, resultObjectAsJson ? resultObjectAsJson : L"");
            }
            return S_OK;
          })
          .Get());
  return SUCCEEDED(hr);
}

}  // namespace fn_overlay
