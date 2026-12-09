#pragma once

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <GfxRenderer.h>
#include <I18n.h>

#include <string>
#include <vector>

#include "activities/UiListActivity.h"

class MappedInputManager;

class MetalioTtsActivity final : public UiListActivity {
 public:
  explicit MetalioTtsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string pageText = "")
      : UiListActivity("MetalioTts", renderer, mappedInput), pageText_(std::move(pageText)) {}

  void onEnter() override;
  void loop() override;

 private:
  int listCount() const override { return static_cast<int>(rows_.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override { return tr(STR_READ_ALOUD_TITLE); }
  void onBackButton() override { finish(); }

  void refresh();

  std::string pageText_;
  std::vector<freeink::ui::ListItem> rows_;
  std::vector<std::string> labels_;
  std::vector<std::string> values_;
  unsigned long lastPollMs_ = 0;
  bool lastActive_ = false;
  bool lastLoading_ = false;
  bool lastPaused_ = false;
  std::string lastError_;
};

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
