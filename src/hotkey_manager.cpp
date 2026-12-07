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

  for (auto& slot : slots_) {
    const bool want = !(slot.skipOnTextInput && textInputFocused);
    if (want && !slot.registered) {
      slot.registered = RegisterHotKey(hwnd_, slot.id, slot.mods, slot.vk) != FALSE;
    } else if (!want && slot.registered) {
      UnregisterHotKey(hwnd_, slot.id);
      slot.registered = false;
    }
  }
}

void HotkeyManager::UnregisterAll() noexcept {
  if (!hwnd_) return;
  for (auto& slot : slots_) {
    if (slot.registered) {
      UnregisterHotKey(hwnd_, slot.id);
      slot.registered = false;
    }
  }
}

}  // namespace fn_overlay
