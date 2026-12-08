#pragma once

#include <Windows.h>
#include <d3d11.h>
#include <dcomp.h>
#include <wrl/client.h>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "WebView2.h"

namespace fn_overlay {

struct EmbeddedFontAsset {
  std::wstring filePath;
  std::string format;
  std::string dataUri;
};

bool LoadBurbankFontDataUri(
    EmbeddedFontAsset& outAsset,
    const std::vector<std::wstring>& searchDirsOverride = {},
    std::string_view customFontPathUtf8 = {});

std::wstring BuildBurbankFontInjectionScript(const EmbeddedFontAsset& asset);

class WebViewHost {
 public:
  using MessageCallback = std::function<void(const std::string& utf8Json)>;
  using ReadyCallback = std::function<void()>;

  WebViewHost() = default;
  ~WebViewHost();

  WebViewHost(const WebViewHost&) = delete;
  WebViewHost& operator=(const WebViewHost&) = delete;

  bool Initialize(
      HWND hwnd,
      std::wstring userDataFolder,
      MessageCallback onMessage,
      ReadyCallback onReady);

  void Resize(int width, int height) noexcept;
  void SetVisible(bool visible) noexcept;
  void FocusWebView() noexcept;
  void PostJson(std::string_view jsonUtf8) noexcept;

  void SendMouseMessage(
      UINT msg,
      WPARAM wParam,
      LPARAM lParam) noexcept;

  HCURSOR CurrentCursor() const noexcept { return currentCursor_; }
  bool IsInitialized() const noexcept { return compositionController_ != nullptr; }
  bool CapturePreviewPng(std::function<void(HRESULT, std::string)> callback);
  bool ExecuteScript(
      std::wstring_view script,
      std::function<void(HRESULT, std::wstring)> callback = nullptr);

 private:
  bool InitDComp(HWND hwnd);
  void OnEnvironmentCreated(HRESULT result, ICoreWebView2Environment* env);
  void OnControllerCreated(HRESULT result, ICoreWebView2CompositionController* controller);
  void ConfigureWebView();
  void LoadEmbeddedBundle();

  HWND hwnd_ = nullptr;
  std::wstring userDataFolder_;
  MessageCallback onMessage_;
  ReadyCallback onReady_;

  Microsoft::WRL::ComPtr<ID3D11Device> d3dDevice_;
  Microsoft::WRL::ComPtr<IDCompositionDevice> dcompDevice_;
  Microsoft::WRL::ComPtr<IDCompositionTarget> dcompTarget_;
  Microsoft::WRL::ComPtr<IDCompositionVisual> dcompRootVisual_;

  Microsoft::WRL::ComPtr<ICoreWebView2Environment> env_;
  Microsoft::WRL::ComPtr<ICoreWebView2CompositionController> compositionController_;
  Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller_;
  Microsoft::WRL::ComPtr<ICoreWebView2> webview_;

  HCURSOR currentCursor_ = nullptr;
  EventRegistrationToken webMessageToken_{};
  EventRegistrationToken webResourceToken_{};
  EventRegistrationToken cursorChangedToken_{};
  bool readyFired_ = false;
  std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

}  // namespace fn_overlay
