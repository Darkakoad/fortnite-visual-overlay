# Fortnite In-Game Visual Overlay

Client-side Windows overlay built with **C++20, Win32 API, DirectComposition, and Microsoft Edge WebView2**. Attaches directly onto the live `FortniteClient-Win64-Shipping.exe` window (with no memory reading/writing, no DLL injection, and no real transactions) to render a persistent V-Bucks HUD badge, an interactive Item Shop (`SHOP` tab / `F2`), hold-to-purchase flows, and multi-step gifting UI over the live game frame.

## Features

- **Real-Time Window Attachment**: Tracks `FortniteClient-Win64-Shipping.exe` via `FindWindow` / `SetWinEventHook` / `EnumWindows`, locks `WS_POPUP | WS_EX_LAYERED | WS_EX_TOOLWINDOW` to exact client coordinates and Per-Monitor V2 DPI scaling, and hides automatically when minimized or unfocused.
- **Smart Click-Through (`WS_EX_TRANSPARENT`)**: Keeps the lobby click-through in `PLAY` mode except for the top-right V-Bucks pill (`WS_EX_NOACTIVATE` preserved so clicks don't steal game focus) and the invisible `SHOP` navigation trigger.
- **V-Bucks Counter & Hidden Controls**:
  - Double-click or right-click the V-Bucks coin icon to silently add `+2,800`.
  - `NumPad +` silently adds `+1,000`.
  - `Shift + V` toggles the bottom-right control drawer (custom exact amount, `+1,000` / `+2,800` / `+5,000` / `+13,500` presets, `RESET OWNED`, and `ALIGN HUD` position/scale sliders).
- **Item Shop, Inspection & Gifting**:
  - `F2` or the top nav `SHOP` trigger toggles the Item Shop (`23:59:59` countdown, *Featured*, *Daily*, *Icon Series*, *Bundles*, 14 cosmetic cards, hover sheen, `OWNED` badges).
  - `1.2s` hold-to-confirm (`Mouse` or `Space`) for `PURCHASE` and `SEND GIFT`, insufficient V-Bucks red shake + notice, purchase celebration screen, and custom-username gifting flow with 4 gift wrap themes.

## Usage

1. Run Fortnite in **Windowed Fullscreen (Borderless)** or **Windowed** mode.
2. Launch `FortniteOverlay.exe` (match elevation if Fortnite runs as Administrator).
3. To preview without Fortnite running, launch demo mode:

```powershell
.\build\FortniteOverlay.exe --demo
```

Optional flags: `--no-tray`, `--target-process <exe>`, `--target-title <title>`.

## Building

Prerequisites: Windows 10/11, Visual Studio 2022/2026 C++ Build Tools (with CMake & Ninja), Node.js, and Microsoft Edge WebView2 Runtime.

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

`build.ps1` restores npm packages and the `Microsoft.Web.WebView2` (`1.0.4370.26`) NuGet SDK automatically if missing, runs Vitest (`ui`), `tsc --noEmit`, Vite single-file bundling (`ui/dist/index.html`), Ninja Release compilation, and `ctest` (`FortniteOverlayTests.exe`).
