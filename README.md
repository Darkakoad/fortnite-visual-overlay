# Fortnite Infinite Visual Overlay

Client-side Windows overlay built with **C++20, Win32 API, DirectComposition, Windows.Media.Ocr, and Microsoft Edge WebView2**. Attaches directly onto the live `FortniteClient-Win64-Shipping.exe` window (no memory reading/writing, no DLL injection, no real transactions) to cover the V-Bucks counter over the real game HUD and intercept the real Fortnite Infinite Item Shop `PURCHASE` and `BUY AS A GIFT` buttons.

## Features

- **Real-Time Window Attachment**: Tracks `FortniteClient-Win64-Shipping.exe` via `FindWindow` / `SetWinEventHook` / `EnumWindows`, locks `WS_POPUP | WS_EX_LAYERED | WS_EX_TOOLWINDOW` to exact client coordinates and Per-Monitor V2 DPI scaling, and hides automatically when minimized or unfocused.
- **Opaque Fortnite Infinite V-Bucks Cover Pill**: Positioned inside the top navigation bar (`left: 85.8%, top: 3.6%, width: 6.2%, height: 3.2%`, accounting for the `SEASON` tab between `PLAY` and `SHOP`) with an opaque `#111625` fill so the underlying V-Bucks number is 100% covered. Double-click or right-click the coin icon to add `+2,800`.
- **Click-Through Real Shop Interception**: Browse the real Fortnite Infinite `SHOP` tab normally (`WS_EX_TRANSPARENT` pass-through everywhere else). Captures clicks only on the V-Bucks cover pill and the calibrated `PURCHASE` / `BUY AS A GIFT` hitboxes (plus `F3` / `F4` hotkeys and `F2` pause/resume).
- **Screen Capture + `Windows.Media.Ocr`**: Triggering `PURCHASE` (`F3`) or `BUY AS A GIFT` (`F4`) captures the live Fortnite client frame (`BitBlt` / DXGI OutputDuplication / `PrintWindow` fallback) and runs `Windows::Media::Ocr::OcrEngine` to read the real item name and V-Bucks price into the `1.2s` hold-to-purchase, `"ITEM ACQUIRED"`, and `"GIFT SENT!"` animations.
- **Drag-and-Snap Calibration (`F9`)**: Toggles draggable, resizable frames with 1px arrow-key nudging (`Shift+Arrows` for 1px resize), auto-saved to `overlay_layout.json` for the V-Bucks pill, `PURCHASE` hitbox, and `BUY AS A GIFT` hitbox.
- **Stealth Controls**: `NumPad +` silently adds `+1,000`; `Shift + V` toggles the bottom-right control drawer.

## Usage

1. Run Fortnite in **Windowed Fullscreen (Borderless)** or **Windowed** mode.
2. Launch `FortniteOverlay.exe` (match elevation if Fortnite runs as Administrator).
3. Press `F9` while on a Fortnite Item Shop item screen to drag/resize/nudge the 3 boxes onto Fortnite Infinite's V-Bucks pill, `PURCHASE`, and `BUY AS A GIFT` buttons (auto-saved to `overlay_layout.json`).
4. To test offline with simulated OCR and hitboxes:

```powershell
.\build\FortniteOverlay.exe --demo
```

## Building

Prerequisites: Windows 10/11, Visual Studio 2022/2026 C++ Build Tools (with CMake & Ninja), Node.js, and Microsoft Edge WebView2 Runtime.

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```
