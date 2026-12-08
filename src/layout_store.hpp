#pragma once

#include <string>
#include <string_view>

namespace fn_overlay {

struct NormalizedRect {
  double xPct = 0.0;
  double yPct = 0.0;
  double wPct = 0.0;
  double hPct = 0.0;
};

struct VbucksTypography {
  double iconDiameterPx = 25.5;  // ~2.38vh at 1080p
  double fontSizePx = 23.0;      // ~2.15vh at 1080p
  double iconGapPx = 7.0;        // ~0.68vh at 1080p
};

struct OverlayLayout {
  NormalizedRect vbucks{85.8, 3.6, 6.2, 3.2};
  NormalizedRect purchaseBtn{5.5, 61.5, 18.5, 6.2};
  NormalizedRect giftBtn{5.5, 68.8, 18.5, 5.4};
  VbucksTypography typography{};
};

// Pure helpers for testing & serialization
std::string SerializeLayoutJson(
    const OverlayLayout& layout,
    std::string_view messageType = "layoutState");
bool ParseLayoutJson(std::string_view json, OverlayLayout& inOutLayout) noexcept;
NormalizedRect ClampNormalizedRect(NormalizedRect rect) noexcept;
VbucksTypography ClampTypography(VbucksTypography typo) noexcept;

class LayoutStore {
 public:
  LayoutStore() = default;

  void Initialize();
  const OverlayLayout& Current() const noexcept { return layout_; }
  const std::wstring& FilePath() const noexcept { return path_; }

  bool Load();
  bool Save(const OverlayLayout& next);
  bool UpdateFromJson(std::string_view json);

 private:
  std::wstring ResolvePath() const;

  OverlayLayout layout_{};
  std::wstring path_;
};

}  // namespace fn_overlay
