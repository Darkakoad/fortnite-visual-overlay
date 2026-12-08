#include "app_controller.hpp"

#include <ShlObj.h>
#include <commdlg.h>
#include <winrt/base.h>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <thread>

namespace fn_overlay {
namespace {

struct OcrCompletionPayload {
  uint64_t seq = 0;
  std::string action;
  ShopOcrResult result;
};

struct ScreenDetectPayload {
  uint64_t seq = 0;
  ScreenStateAnalysis analysis;
  bool updatedOcr = false;
  uint64_t itemHash = 0;
  ShopOcrResult ocrResult;
};

struct AtomicFlagReset {
  std::shared_ptr<std::atomic<bool>> flag;
  ~AtomicFlagReset() {
    if (flag) flag->store(false);
  }
};

std::string JsonEscape(std::string_view input) {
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
        if (c < 0x20) {
          char hex[8]{};
          std::snprintf(hex, sizeof(hex), "\\u%04x", static_cast<unsigned>(c));
          out += hex;
        } else {
          out.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  return out;
}

}  // namespace

AppController::~AppController() {
  Shutdown();
}

std::wstring AppController::ResolveUserDataFolder() const {
  if (!options_.userDataFolderOverride.empty()) {
    CreateDirectoryW(options_.userDataFolderOverride.c_str(), nullptr);
    return options_.userDataFolderOverride;
  }
  PWSTR rawPath = nullptr;
  std::wstring folder;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &rawPath)) && rawPath) {
    folder = rawPath;
    CoTaskMemFree(rawPath);
    folder += L"\\FortniteVisualOverlay";
    CreateDirectoryW(folder.c_str(), nullptr);
    folder += L"\\WebView2";
    CreateDirectoryW(folder.c_str(), nullptr);
  }
  return folder;
}

bool AppController::Initialize(HINSTANCE hInstance, const AppOptions& options) {
  options_ = options;
  if (!alive_) {
    alive_ = std::make_shared<std::atomic<bool>>(true);
  } else {
    alive_->store(true);
  }

  layoutStore_.Initialize();

  if (options_.demoMode) {
    if (!demo_.Create(hInstance)) {
      return false;
    }
    options_.targetSpec.explicitHwnd = demo_.Hwnd();
    options_.targetSpec.processName.clear();
  }

  const bool created = overlay_.Create(
      hInstance,
      options_.enableTray,
      [this](UINT msg, WPARAM wParam, LPARAM lParam) {
        webview_.SendMouseMessage(msg, wParam, lParam);
      },
      [this](int hotkeyId) { OnHotkey(hotkeyId); },
      [this](UINT_PTR timerId) { OnTimer(timerId); },
      [this]() -> HCURSOR { return webview_.CurrentCursor(); },
      [this](UINT cmdId) {
        if (cmdId == OverlayWindow::kTrayExitCmd) {
          PostQuitMessage(0);
        }
      },
      [this]() { webview_.FocusWebView(); },
      [this](UINT msg, WPARAM wParam, LPARAM lParam) {
        OnAppMessage(msg, wParam, lParam);
      });

  if (!created) {
    return false;
  }

  hotkeys_.Attach(overlay_.Hwnd());
  hitTest_.Start(overlay_.Hwnd(), [this]() {
    webview_.SendMouseMessage(WM_MOUSELEAVE, 0, 0);
  });

  if (!webview_.Initialize(
          overlay_.Hwnd(),
          ResolveUserDataFolder(),
          [this](const std::string& json) { OnWebMessage(json); },
          [this]() {
            tracker_.RefreshNow();
          })) {
    return false;
  }

  tracker_.SetTargetSpec(options_.targetSpec);
  tracker_.Start(overlay_.Hwnd(), [this](const TargetWindowState& st) {
    OnTargetStateChanged(st);
  });

  // Safety fallback polling timers: 100ms window sync, 25ms hit-test cursor check, 16ms (~60 FPS) live V-Bucks patch, 150ms Lobby vs Shop detector
  SetTimer(overlay_.Hwnd(), kSyncTimerId, 100, nullptr);
  SetTimer(overlay_.Hwnd(), kHitPollTimerId, 25, nullptr);
  SetTimer(overlay_.Hwnd(), kBgPatchTimerId, 16, nullptr);
  SetTimer(overlay_.Hwnd(), kDetectTimerId, 150, nullptr);

  return true;
}

void AppController::Shutdown() {
  ++detectSeq_;
  if (alive_) {
    alive_->store(false);
  }
  if (overlay_.Hwnd()) {
    KillTimer(overlay_.Hwnd(), kSyncTimerId);
    KillTimer(overlay_.Hwnd(), kHitPollTimerId);
    KillTimer(overlay_.Hwnd(), kBgPatchTimerId);
    KillTimer(overlay_.Hwnd(), kDetectTimerId);
  }
  hotkeys_.UnregisterAll();
  hitTest_.Stop();
  tracker_.Stop();
  overlay_.Destroy();
  demo_.Destroy();
}

void AppController::SendHostState(const TargetWindowState& state) {
  if (!uiReady_ || !state.shouldShowOverlay) return;
  const int w = state.clientScreenRect.right - state.clientScreenRect.left;
  const int h = state.clientScreenRect.bottom - state.clientScreenRect.top;
  if (w <= 0 || h <= 0) return;

  char buf[192]{};
  snprintf(
      buf,
      sizeof(buf),
      R"({"type":"hostState","targetWidth":%d,"targetHeight":%d,"dpi":%u,"foreground":%s,"demoMode":%s})",
      w,
      h,
      state.dpi,
      state.foregroundAllowed ? "true" : "false",
      options_.demoMode ? "true" : "false");
  webview_.PostJson(buf);
}

void AppController::SendLayoutState() {
  if (!uiReady_) return;
  webview_.PostJson(SerializeLayoutJson(layoutStore_.Current(), "layoutState"));
}

void AppController::SendFontData() {
  if (!uiReady_) return;
  EmbeddedFontAsset asset;
  if (LoadBurbankFontDataUri(asset, {}, layoutStore_.Current().customFontPath) &&
      !asset.dataUri.empty()) {
    const std::string fileNameUtf8 =
        std::filesystem::path(asset.filePath).filename().string();
    std::string json;
    json.reserve(asset.dataUri.size() + fileNameUtf8.size() + 64);
    json += R"({"type":"fontData","loaded":true,"fileName":")";
    json += JsonEscape(fileNameUtf8);
    json += R"(","dataUri":")";
    json += asset.dataUri;
    json += R"("})";
    webview_.PostJson(json);
  } else {
    webview_.PostJson(R"({"type":"fontData","loaded":false,"fileName":"","dataUri":""})");
  }
}

void AppController::HandlePickFont() {
  wchar_t fileBuf[MAX_PATH]{};
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = overlay_.Hwnd();
  ofn.lpstrFilter =
      L"Font Files (*.otf;*.ttf)\0*.otf;*.ttf\0"
      L"OpenType Fonts (*.otf)\0*.otf\0"
      L"TrueType Fonts (*.ttf)\0*.ttf\0";
  ofn.lpstrFile = fileBuf;
  ofn.nMaxFile = MAX_PATH;
  ofn.lpstrTitle = L"Select Burbank Font (.otf / .ttf)";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

  if (!GetOpenFileNameW(&ofn) || fileBuf[0] == L'\0') {
    return;
  }

  const int needed = WideCharToMultiByte(CP_UTF8, 0, fileBuf, -1, nullptr, 0, nullptr, nullptr);
  if (needed <= 1) {
    return;
  }
  std::string utf8Path(static_cast<size_t>(needed - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, fileBuf, -1, utf8Path.data(), needed, nullptr, nullptr);

  OverlayLayout next = layoutStore_.Current();
  next.customFontPath = std::move(utf8Path);
  layoutStore_.Save(next);
  SendLayoutState();
  SendFontData();
}

void AppController::SendScreenState() {
  if (!uiReady_ || detectedScreenMode_ == ScreenMode::Unknown) return;

  const char* screenStr = (detectedScreenMode_ == ScreenMode::Shop) ? "shop" : "lobby";
  const bool hasBtns = (detectedScreenMode_ == ScreenMode::Shop) && detectedHasActionBtns_;
  const double topPct = hasBtns ? detectedActionTopPct_ : 74.2;
  const int roundedTopTenths = static_cast<int>(std::lround(topPct * 10.0));
  const int itemPrice = (detectedScreenMode_ == ScreenMode::Shop && hasBtns) ? cachedShopItem_.price : 0;
  const std::string& itemName = (detectedScreenMode_ == ScreenMode::Shop && hasBtns) ? cachedShopItem_.itemName : std::string{};
  const std::string& itemKind = (detectedScreenMode_ == ScreenMode::Shop && hasBtns) ? cachedShopItem_.itemKind : std::string{};

  std::string stateKey = std::string(screenStr) + "|" + (hasBtns ? "1" : "0") + "|" +
                         std::to_string(roundedTopTenths) + "|" + std::to_string(itemPrice) + "|" +
                         itemName + "|" + itemKind;
  if (stateKey == lastSentScreenStateKey_) {
    return;
  }
  lastSentScreenStateKey_ = std::move(stateKey);

  char topBuf[32]{};
  std::snprintf(topBuf, sizeof(topBuf), "%.3f", topPct);

  std::string json = "{";
  json += R"("type":"screenState",)";
  json += R"("screen":")" + std::string(screenStr) + R"(",)";
  json += R"("hasActionButtons":)";
  json += (hasBtns ? "true," : "false,");
  json += R"("actionBtnTopPct":)" + std::string(topBuf) + ",";
  json += R"("itemName":")" + JsonEscape(itemName) + R"(",)";
  json += R"("price":)" + std::to_string(itemPrice) + ",";
  json += R"("itemKind":")" + JsonEscape(itemKind) + R"("})";
  webview_.PostJson(json);
}

void AppController::PollScreenStateAsync() {
  if (!uiReady_ || mode_ == OverlayMode::Modal) return;
  const TargetWindowState& st = tracker_.CurrentState();
  if (!st.shouldShowOverlay || !st.hwnd) return;
  if (detectInFlight_->exchange(true)) return;

  const HWND targetHwnd = st.hwnd;
  const RECT clientRc = st.clientScreenRect;
  const HWND notifyHwnd = overlay_.Hwnd();
  const uint64_t seq = ++detectSeq_;
  const auto alive = alive_;
  const auto inFlight = detectInFlight_;
  const uint64_t prevItemHash = cachedShopItemHash_;
  const int prevPrice = cachedShopItem_.price;
  const ULONGLONG nowTick = GetTickCount64();
  const bool retryPrice = (prevPrice == 0 && (nowTick - lastShopOcrTickMs_) >= 600);

  std::thread([alive, inFlight, notifyHwnd, targetHwnd, clientRc, seq, prevItemHash, retryPrice]() {
    AtomicFlagReset clearFlag{inFlight};
    if (!alive->load()) return;

    CapturedFrame frame;
    if (!CaptureDesktopScreenBgra(targetHwnd, clientRc, frame)) {
      return;
    }

    ScreenStateAnalysis analysis = AnalyzeShopScreenState(frame);
    auto payload = std::make_unique<ScreenDetectPayload>();
    payload->seq = seq;
    payload->analysis = analysis;

    if (analysis.mode == ScreenMode::Shop && analysis.hasActionButtons) {
      const uint64_t itemHash = HashShopItemDetailRegion(frame, analysis.actionBtnTopPct);
      payload->itemHash = itemHash;
      if (itemHash != 0 && (itemHash != prevItemHash || retryPrice)) {
        const NormalizedRect dynPurchase{
            analysis.purchaseBtnXPct,
            analysis.actionBtnTopPct,
            analysis.purchaseBtnWPct,
            analysis.purchaseBtnHPct};
        const NormalizedRect dynGift{
            analysis.giftBtnXPct,
            analysis.actionBtnTopPct,
            analysis.giftBtnWPct,
            analysis.giftBtnHPct};
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        payload->ocrResult = RecognizeShopItemFromFrame(frame, dynPurchase, dynGift);
        winrt::uninit_apartment();
        payload->updatedOcr = true;
      }
    }

    if (!alive->load() || !notifyHwnd || !IsWindow(notifyHwnd)) {
      return;
    }
    if (PostMessageW(
            notifyHwnd,
            OverlayWindow::kScreenDetectCompleteMsg,
            0,
            reinterpret_cast<LPARAM>(payload.get()))) {
      payload.release();
    }
  }).detach();
}

void AppController::SendVbucksBgPatchIfChanged(bool force) {
  if (!uiReady_ || mode_ != OverlayMode::Passive) return;
  const TargetWindowState& st = tracker_.CurrentState();
  const HitRegionState& hit = hitTest_.State();
  if (!st.shouldShowOverlay || !st.hwnd || !hit.vbucksText.valid) return;

  const RECT textCli = ToPhysicalClientRect(hit, hit.vbucksText, 0);
  BgStripPatch patch;
  if (!CaptureVbucksBgStrip(st.hwnd, st.clientScreenRect, textCli, patch)) {
    return;
  }
  if (!force && patch.hash == lastBgPatchHash_) {
    return;
  }
  lastBgPatchHash_ = patch.hash;

  std::string json;
  json.reserve(patch.topBase64.size() + patch.botBase64.size() + 96);
  json += R"({"type":"bgPatch","w":)";
  json += std::to_string(patch.width);
  json += R"(,"h":)";
  json += std::to_string(patch.height);
  json += R"(,"top":")";
  json += patch.topBase64;
  json += R"(","bot":")";
  json += patch.botBase64;
  json += R"("})";
  webview_.PostJson(json);
}

void AppController::OnTargetStateChanged(const TargetWindowState& state) {
  const int w = state.clientScreenRect.right - state.clientScreenRect.left;
  const int h = state.clientScreenRect.bottom - state.clientScreenRect.top;
  const bool becameVisible = (!wasShowingOverlay_ && state.shouldShowOverlay);
  wasShowingOverlay_ = state.shouldShowOverlay;

  overlay_.SyncToRect(state.clientScreenRect, state.shouldShowOverlay, state.foregroundAllowed);
  overlay_.EnsureTopMostAbove(state.hwnd, state.foregroundAllowed);
  hitTest_.SetOverlayVisible(state.shouldShowOverlay);

  if (state.shouldShowOverlay && w > 0 && h > 0) {
    hitTest_.SetHostClientSize(w, h);
    webview_.Resize(w, h);
    webview_.SetVisible(true);
    SendHostState(state);

    if (becameVisible && mode_ == OverlayMode::Modal) {
      hitTest_.PrepareForForegroundActivation();
      SetForegroundWindow(overlay_.Hwnd());
      webview_.FocusWebView();
    }
  } else {
    webview_.SetVisible(false);
  }

  SyncHotkeysAndFocus();
}

void AppController::TriggerOcrAction(std::string action) {
  const TargetWindowState st = tracker_.CurrentState();
  if (!st.shouldShowOverlay || !st.hwnd) return;

  CapturedFrame frame;
  CaptureTargetClientBgra(st.hwnd, st.clientScreenRect, frame);

  const uint64_t seq = ++ocrSeq_;
  OverlayLayout layout = layoutStore_.Current();
  if (detectedScreenMode_ == ScreenMode::Shop && detectedHasActionBtns_) {
    layout.purchaseBtn = NormalizedRect{4.2, detectedActionTopPct_, 19.1, 5.0};
    layout.giftBtn = NormalizedRect{24.8, detectedActionTopPct_, 6.3, 5.0};
  }
  const ShopOcrResult fallbackCached = cachedShopItem_;
  const HWND notifyHwnd = overlay_.Hwnd();
  const auto alive = alive_;

  std::thread([alive, notifyHwnd, seq, action = std::move(action), frame = std::move(frame), layout, fallbackCached]() mutable {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    ShopOcrResult ocr = RecognizeShopItemFromFrame(frame, layout.purchaseBtn, layout.giftBtn);
    winrt::uninit_apartment();

    if (ocr.price == 0 && fallbackCached.price > 0) {
      ocr.price = fallbackCached.price;
    }
    if (ocr.itemName.empty() && !fallbackCached.itemName.empty()) {
      ocr.itemName = fallbackCached.itemName;
    }
    if (ocr.itemKind.empty() && !fallbackCached.itemKind.empty()) {
      ocr.itemKind = fallbackCached.itemKind;
    }

    if (!alive->load() || !notifyHwnd || !IsWindow(notifyHwnd)) {
      return;
    }

    auto payload = std::make_unique<OcrCompletionPayload>();
    payload->seq = seq;
    payload->action = std::move(action);
    payload->result = std::move(ocr);
    if (PostMessageW(
            notifyHwnd,
            OverlayWindow::kOcrCompleteMsg,
            0,
            reinterpret_cast<LPARAM>(payload.get()))) {
      payload.release();
    }
  }).detach();
}

void AppController::OnAppMessage(UINT msg, WPARAM, LPARAM lParam) {
  if (msg == OverlayWindow::kScreenDetectCompleteMsg) {
    std::unique_ptr<ScreenDetectPayload> payload(
        reinterpret_cast<ScreenDetectPayload*>(lParam));
    if (!payload || payload->seq != detectSeq_ || !uiReady_) return;

    if (payload->analysis.mode != ScreenMode::Unknown) {
      const bool modeChanged = (payload->analysis.mode != detectedScreenMode_);
      detectedScreenMode_ = payload->analysis.mode;
      detectedHasActionBtns_ = payload->analysis.hasActionButtons;
      if (detectedHasActionBtns_) {
        detectedActionTopPct_ = payload->analysis.actionBtnTopPct;
      }

      if (detectedScreenMode_ != ScreenMode::Shop || !detectedHasActionBtns_) {
        cachedShopItemHash_ = 0;
        cachedShopItem_ = ShopOcrResult{};
      } else if (payload->updatedOcr) {
        cachedShopItemHash_ = payload->itemHash;
        lastShopOcrTickMs_ = GetTickCount64();
        if (payload->ocrResult.price > 0 || !payload->ocrResult.itemName.empty()) {
          cachedShopItem_ = std::move(payload->ocrResult);
        }
      }

      if (modeChanged) {
        lastBgPatchHash_ = 0;
      }
      SendScreenState();
      if (modeChanged) {
        SendVbucksBgPatchIfChanged(true);
      }
    }
    return;
  }

  if (msg != OverlayWindow::kOcrCompleteMsg) return;
  std::unique_ptr<OcrCompletionPayload> payload(
      reinterpret_cast<OcrCompletionPayload*>(lParam));
  if (!payload || payload->seq != ocrSeq_ || !uiReady_) return;

  hitTest_.PrepareForForegroundActivation();
  SetForegroundWindow(overlay_.Hwnd());
  webview_.FocusWebView();

  const std::string itemEsc = JsonEscape(payload->result.itemName);
  const std::string kindEsc = JsonEscape(payload->result.itemKind);
  const std::string actionEsc = JsonEscape(payload->action);

  std::string json = "{";
  json += R"("type":"ocrResult",)";
  json += R"("action":")" + actionEsc + R"(",)";
  json += R"("itemName":")" + itemEsc + R"(",)";
  json += R"("price":)" + std::to_string(payload->result.price) + ",";
  json += R"("itemKind":")" + kindEsc + R"(",)";
  json += R"("usedOcr":)";
  json += (payload->result.usedOcr ? "true" : "false");
  json += "}";
  webview_.PostJson(json);
}

void AppController::OnWebMessage(const std::string& utf8Json) {
  std::string_view type;
  if (!ExtractJsonStringField(utf8Json, "type", type)) {
    return;
  }

  if (type == "ready") {
    uiReady_ = true;
    lastBgPatchHash_ = 0;
    lastSentScreenStateKey_.clear();
    tracker_.RefreshNow();
    SendHostState(tracker_.CurrentState());
    SendLayoutState();
    SendFontData();
    SendScreenState();
    SendVbucksBgPatchIfChanged(true);
    PollScreenStateAsync();
    return;
  }

  if (type == "pickFont") {
    HandlePickFont();
    return;
  }

  if (type == "hitRects") {
    hitTest_.UpdateHitRectsFromJson(utf8Json);
    if (lastBgPatchHash_ == 0) {
      SendVbucksBgPatchIfChanged(true);
    }
    return;
  }

  if (type == "saveLayout") {
    layoutStore_.UpdateFromJson(utf8Json);
    lastBgPatchHash_ = 0;
    return;
  }

  if (type == "triggerAction") {
    std::string_view action;
    if (ExtractJsonStringField(utf8Json, "action", action)) {
      if (action == "purchase" || action == "gift") {
        TriggerOcrAction(std::string(action));
      }
    }
    return;
  }

  if (type == "modeChanged") {
    std::string_view modeStr;
    if (ExtractJsonStringField(utf8Json, "mode", modeStr)) {
      const OverlayMode prev = mode_;
      mode_ = (modeStr == "modal") ? OverlayMode::Modal : OverlayMode::Passive;
      hitTest_.SetMode(mode_);

      if (mode_ == OverlayMode::Modal) {
        hitTest_.PrepareForForegroundActivation();
        SetForegroundWindow(overlay_.Hwnd());
        webview_.FocusWebView();
      } else if (prev == OverlayMode::Modal) {
        RestoreTargetForegroundIfOwned();
      }
      SyncHotkeysAndFocus();
    }
    return;
  }

  if (type == "drawerState") {
    bool open = false;
    if (ExtractJsonBoolField(utf8Json, "open", open)) {
      drawerOpen_ = open;
      hitTest_.SetDrawerOpen(open);
      if (open) {
        hitTest_.PrepareForForegroundActivation();
        SetForegroundWindow(overlay_.Hwnd());
        webview_.FocusWebView();
      } else if (mode_ == OverlayMode::Passive) {
        RestoreTargetForegroundIfOwned();
      }
      SyncHotkeysAndFocus();
    }
    return;
  }

  if (type == "inputFocus") {
    bool focused = false;
    if (ExtractJsonBoolField(utf8Json, "textInputFocused", focused)) {
      textInputFocused_ = focused;
      SyncHotkeysAndFocus();
    }
    return;
  }

  if (type == "vbucksInteraction") {
    if (mode_ == OverlayMode::Passive && !drawerOpen_) {
      RestoreTargetForegroundIfOwned();
    }
    return;
  }
}

void AppController::OnHotkey(int hotkeyId) {
  if (!tracker_.CurrentState().shouldShowOverlay) return;

  switch (hotkeyId) {
    case HotkeyManager::kHotkeyAdd1000:
      webview_.PostJson(R"({"type":"hotkey","action":"add1000"})");
      break;
    case HotkeyManager::kHotkeyToggleIntercept:
      webview_.PostJson(R"({"type":"hotkey","action":"toggleIntercept"})");
      break;
    case HotkeyManager::kHotkeyToggleDrawer:
      if (!drawerOpen_) {
        hitTest_.PrepareForForegroundActivation();
        SetForegroundWindow(overlay_.Hwnd());
      }
      webview_.PostJson(R"({"type":"hotkey","action":"toggleDrawer"})");
      break;
    case HotkeyManager::kHotkeyCalibrate:
      hitTest_.PrepareForForegroundActivation();
      SetForegroundWindow(overlay_.Hwnd());
      webview_.PostJson(R"({"type":"hotkey","action":"toggleCalibration"})");
      break;
    case HotkeyManager::kHotkeyPurchase:
      hitTest_.PrepareForForegroundActivation();
      SetForegroundWindow(overlay_.Hwnd());
      TriggerOcrAction("purchase");
      break;
    case HotkeyManager::kHotkeyGift:
      hitTest_.PrepareForForegroundActivation();
      SetForegroundWindow(overlay_.Hwnd());
      TriggerOcrAction("gift");
      break;
    default:
      break;
  }
}

void AppController::OnTimer(UINT_PTR timerId) {
  if (timerId == kSyncTimerId) {
    tracker_.RefreshNow();
    const TargetWindowState& st = tracker_.CurrentState();
    if (st.shouldShowOverlay) {
      overlay_.EnsureTopMostAbove(st.hwnd, st.foregroundAllowed);
    }
  } else if (timerId == kHitPollTimerId) {
    if (tracker_.CurrentState().shouldShowOverlay) {
      hitTest_.EvaluateCursorNow();
    }
  } else if (timerId == kBgPatchTimerId) {
    SendVbucksBgPatchIfChanged(false);
  } else if (timerId == kDetectTimerId) {
    PollScreenStateAsync();
  }
}

void AppController::SyncHotkeysAndFocus() {
  const bool active = tracker_.CurrentState().shouldShowOverlay;
  hotkeys_.UpdateState(active, textInputFocused_);
}

bool AppController::IsOverlayForeground() const noexcept {
  if (!overlay_.Hwnd()) return false;
  const HWND fg = GetForegroundWindow();
  if (!fg) return false;
  const HWND fgRoot = GetAncestor(fg, GA_ROOT);
  return fgRoot == overlay_.Hwnd() || (fgRoot && GetWindow(fgRoot, GW_OWNER) == overlay_.Hwnd());
}

void AppController::RestoreTargetForegroundIfOwned() noexcept {
  const HWND target = tracker_.CurrentState().hwnd;
  if (!target || !IsWindow(target)) return;
  if (IsOverlayForeground()) {
    SetForegroundWindow(target);
  }
}

}  // namespace fn_overlay
