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
  double iconDiameterPx = 19.5;  // 1.81vh at 1080p
  double fontSizePx = 16.5;      // 1.53vh at 1080p
  double iconGapPx = 6.0;        // 0.55vh at 1080p
  double coverWidthPx = 115.0;   // 10.65vh at 1080p
  double textXOffsetPx = 0.0;    // -20.0..20.0px horizontal digit offset
  double textYOffsetPx = 0.0;    // -8.0..8.0px vertical baseline offset
};

struct OverlayLayout {
  NormalizedRect vbucks{55.8, 4.9, 7.2, 2.2};
  NormalizedRect purchaseBtn{5.5, 61.5, 18.5, 6.2};
  NormalizedRect giftBtn{5.5, 68.8, 18.5, 5.4};
  VbucksTypography typography{};
  double shopVbucksXPct = 91.8;
  double shopVbucksYPct = 4.25;
  double shopTextXOffsetPx = 0.0;
  std::string customFontPath;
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
