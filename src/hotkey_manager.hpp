#pragma once

#include <Windows.h>

namespace fn_overlay {

class HotkeyManager {
 public:
  static constexpr int kHotkeyAdd1000 = 1;
  static constexpr int kHotkeyToggleShop = 2;
  static constexpr int kHotkeyToggleDrawer = 3;

  HotkeyManager() = default;
  ~HotkeyManager();

  HotkeyManager(const HotkeyManager&) = delete;
  HotkeyManager& operator=(const HotkeyManager&) = delete;

  void Attach(HWND hwnd) noexcept { hwnd_ = hwnd; }
  void UpdateState(bool overlayActive, bool textInputFocused) noexcept;
  void UnregisterAll() noexcept;

  bool IsMainRegistered() const noexcept { return addRegistered_ || f2Registered_; }
  bool IsDrawerRegistered() const noexcept { return drawerRegistered_; }

 private:
  HWND hwnd_ = nullptr;
  bool addRegistered_ = false;
  bool f2Registered_ = false;
  bool drawerRegistered_ = false;
};

}  // namespace fn_overlay
