#include "hotkey_manager.hpp"

namespace fn_overlay {

HotkeyManager::~HotkeyManager() {
  UnregisterAll();
}

void HotkeyManager::UpdateState(bool overlayActive, bool textInputFocused) noexcept {
  if (!hwnd_ || !IsWindow(hwnd_)) return;

  if (!overlayActive) {
    UnregisterAll();
    return;
  }

  if (!addRegistered_) {
    addRegistered_ = RegisterHotKey(hwnd_, kHotkeyAdd1000, MOD_NOREPEAT, VK_ADD) != FALSE;
  }
  if (!f2Registered_) {
    f2Registered_ = RegisterHotKey(hwnd_, kHotkeyToggleShop, MOD_NOREPEAT, VK_F2) != FALSE;
  }

  const bool wantDrawerHotkey = !textInputFocused;
  if (wantDrawerHotkey && !drawerRegistered_) {
    drawerRegistered_ = RegisterHotKey(
        hwnd_, kHotkeyToggleDrawer, MOD_SHIFT | MOD_NOREPEAT, 'V') != FALSE;
  } else if (!wantDrawerHotkey && drawerRegistered_) {
    UnregisterHotKey(hwnd_, kHotkeyToggleDrawer);
    drawerRegistered_ = false;
  }
}

void HotkeyManager::UnregisterAll() noexcept {
  if (!hwnd_) return;
  if (addRegistered_) {
    UnregisterHotKey(hwnd_, kHotkeyAdd1000);
    addRegistered_ = false;
  }
  if (f2Registered_) {
    UnregisterHotKey(hwnd_, kHotkeyToggleShop);
    f2Registered_ = false;
  }
  if (drawerRegistered_) {
    UnregisterHotKey(hwnd_, kHotkeyToggleDrawer);
    drawerRegistered_ = false;
  }
}

}  // namespace fn_overlay
