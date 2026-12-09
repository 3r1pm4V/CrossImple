#pragma once

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <GfxRenderer.h>

#include <string>
#include <vector>

#include "activities/UiListActivity.h"

class MappedInputManager;

// Metalio E-Ink 4 Bluetooth Audio AT controller screen: switch between
// Mode 1 (Speaker) and Mode 2 (BT Headset TX),
// scan for nearby Bluetooth audio devices, and connect.
class MetalioBtAudioActivity final : public UiListActivity {
 public:
  explicit MetalioBtAudioActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("MetalioBtAudio", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;

 private:
  int listCount() const override { return static_cast<int>(rows.size()); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
  void onBackButton() override;

  enum class View { Menu, Scan };
  View view = View::Menu;

  void showView(View target);
  void refresh();

  std::vector<freeink::ui::ListItem> rows;
  std::vector<std::string> labels;
  std::vector<std::string> values;
  unsigned long lastPollMs = 0;
  std::string lastStatus;
  size_t lastDeviceCount = 0;
};

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
