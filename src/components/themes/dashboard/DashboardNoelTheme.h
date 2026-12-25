#pragma once

#if defined(CROSSINK_NOEL_EDITION)

#include "DashboardTheme.h"

namespace DashboardNoelMetrics {
constexpr ThemeMetrics makeValues() { return DashboardMetrics::values; }

constexpr ThemeMetrics values = makeValues();
}  // namespace DashboardNoelMetrics

class DashboardNoelTheme : public DashboardTheme {
 public:
  void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle = nullptr,
                  bool readerContext = false, bool showStatus = true, bool filenameTitle = false) const override;

 protected:
  void drawDashboardHeaderDecoration(const GfxRenderer& renderer, const Rect& rect, bool black) const override;
  void drawBookCoverDecoration(const GfxRenderer& renderer, const Rect& coverRect, bool black) const override;
  void drawDashboardFooterDecoration(const GfxRenderer& renderer, const Rect& coverRect, int dividerY,
                                             int footerCenterY, bool black) const override;
};

#endif  // CROSSINK_NOEL_EDITION
