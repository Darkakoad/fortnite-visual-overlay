#pragma once

#include <Windows.h>
#include <array>

namespace fn_overlay {

class HotkeyManager {
 public:
  static constexpr int kHotkeyAdd1000 = 1;
  static constexpr int kHotkeyToggleIntercept = 2;
  static constexpr int kHotkeyToggleDrawer = 3;
  static constexpr int kHotkeyCalibrate = 4;
  static constexpr int kHotkeyPurchase = 5;
  static constexpr int kHotkeyGift = 6;

  HotkeyManager() = default;
  ~HotkeyManager();

  HotkeyManager(const HotkeyManager&) = delete;
  HotkeyManager& operator=(const HotkeyManager&) = delete;

  void Attach(HWND hwnd) noexcept { hwnd_ = hwnd; }
  void UpdateState(bool overlayActive, bool textInputFocused) noexcept;
  void UnregisterAll() noexcept;

  bool IsMainRegistered() const noexcept {
    return slots_[0].registered || slots_[3].registered || slots_[4].registered || slots_[5].registered;
  }
  bool IsDrawerRegistered() const noexcept { return slots_[2].registered; }

 private:
  struct HotkeySlot {
    int id;
    UINT mods;
    UINT vk;
    bool skipOnTextInput;
    bool registered;
  };

  HWND hwnd_ = nullptr;
  std::array<HotkeySlot, 6> slots_{{
      {kHotkeyAdd1000, MOD_NOREPEAT, VK_ADD, false, false},
      {kHotkeyToggleIntercept, MOD_NOREPEAT, VK_F2, false, false},
      {kHotkeyToggleDrawer, MOD_SHIFT | MOD_NOREPEAT, 'V', true, false},
      {kHotkeyCalibrate, MOD_NOREPEAT, VK_F9, false, false},
      {kHotkeyPurchase, MOD_NOREPEAT, VK_F3, false, false},
      {kHotkeyGift, MOD_NOREPEAT, VK_F4, false, false},
  }};
};

}  // namespace fn_overlay
