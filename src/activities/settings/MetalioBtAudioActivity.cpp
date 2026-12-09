#include "MetalioBtAudioActivity.h"

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <GfxRenderer.h>
#include <I18n.h>
#include <MetalioAudio.h>

#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
constexpr int kRowMode = 0;
constexpr int kRowScan = 1;
constexpr int kRowPlayPause = 2;
constexpr int kRowStatus = 3;
}  // namespace

void MetalioBtAudioActivity::onEnter() {
  UiListActivity::onEnter();
  freeink::metalio::ensureBtUart();
  refresh();
  requestUpdate();
}

void MetalioBtAudioActivity::loop() {
  UiListActivity::loop();
  if (millis() - lastPollMs < 200) return;
  lastPollMs = millis();

  const bool uartUpdated = freeink::metalio::pollBtUart();
  const auto bus = freeink::metalio::btAudioStatus();
  if (uartUpdated || bus.statusText != lastStatus || bus.foundDevices.size() != lastDeviceCount) {
    refresh();
    requestUpdate();
  }
}

const char* MetalioBtAudioActivity::headerTitle() const {
  return view == View::Scan ? tr(STR_SCAN_BT_AUDIO) : tr(STR_BLUETOOTH_AUDIO);
}

void MetalioBtAudioActivity::showView(const View target) {
  {
    RenderLock lock(*this);
    view = target;
    nav.reset();
  }
  refresh();
  requestUpdate();
}

void MetalioBtAudioActivity::onBackButton() {
  if (view == View::Scan) {
    showView(View::Menu);
    return;
  }
  finish();
}

void MetalioBtAudioActivity::refresh() {
  RenderLock lock(*this);
  rows.clear();
  labels.clear();
  values.clear();

  const auto bus = freeink::metalio::btAudioStatus();
  lastStatus = bus.statusText;
  lastDeviceCount = bus.foundDevices.size();

  if (view == View::Menu) {
    const char* modeLabel = tr(STR_BT_MODE_SPEAKER);
    if (bus.btMode == freeink::metalio::BtAudioMode::HeadsetTx) {
      modeLabel = tr(STR_BT_MODE_HEADSET);
    }

    labels.push_back(tr(STR_AUDIO_MODE));
    values.push_back(modeLabel);
    labels.push_back(tr(STR_SCAN_BT_DEVICES));
    values.push_back(bus.btMode == freeink::metalio::BtAudioMode::HeadsetTx ? ">" : tr(STR_MODE_2_ONLY));
    labels.push_back(tr(STR_BT_PLAY_PAUSE));
    values.push_back(bus.btMode == freeink::metalio::BtAudioMode::Speaker ? "-" : tr(STR_SEND));
    labels.push_back(tr(STR_STATUS));
    values.push_back(bus.statusText);

    rows.resize(labels.size());
    for (size_t i = 0; i < labels.size(); ++i) {
      rows[i].label = labels[i].c_str();
      rows[i].value = values[i].c_str();
      rows[i].enabled = (i != kRowStatus) &&
                        (i != kRowScan || bus.btMode == freeink::metalio::BtAudioMode::HeadsetTx) &&
                        (i != kRowPlayPause || bus.btMode != freeink::metalio::BtAudioMode::Speaker);
    }
    return;
  }

  // View::Scan
  labels.push_back(bus.scanning ? tr(STR_SCANNING_RESCAN) : tr(STR_RESCAN_DEVICES));
  values.push_back(std::to_string(bus.foundDevices.size()));
  for (const auto& dev : bus.foundDevices) {
    labels.push_back(dev.name[0] ? dev.name : dev.address);
    values.push_back(dev.name[0] ? dev.address : tr(STR_CONNECT));
  }

  rows.resize(labels.size());
  for (size_t i = 0; i < labels.size(); ++i) {
    rows[i].label = labels[i].c_str();
    rows[i].value = values[i].c_str();
    rows[i].enabled = true;
  }
}

void MetalioBtAudioActivity::activateIndex(const int index) {
  const auto bus = freeink::metalio::btAudioStatus();
  if (view == View::Menu) {
    if (index == kRowMode) {
      using M = freeink::metalio::BtAudioMode;
      const M next = bus.btMode == M::Speaker ? M::HeadsetTx : M::Speaker;
      freeink::metalio::setBtAudioMode(next);
      refresh();
      requestUpdate();
    } else if (index == kRowScan && bus.btMode == freeink::metalio::BtAudioMode::HeadsetTx) {
      freeink::metalio::startBtScan();
      showView(View::Scan);
    } else if (index == kRowPlayPause && bus.btMode != freeink::metalio::BtAudioMode::Speaker) {
      freeink::metalio::toggleBtPlayPause();
      refresh();
      requestUpdate();
    }
    return;
  }

  // View::Scan
  if (index == 0) {
    freeink::metalio::startBtScan();
    refresh();
    requestUpdate();
    return;
  }
  const size_t devIdx = static_cast<size_t>(index - 1);
  if (devIdx < bus.foundDevices.size()) {
    freeink::metalio::connectBtDevice(bus.foundDevices[devIdx].address);
    showView(View::Menu);
  }
}

void MetalioBtAudioActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.rowProvider = [](void* ctx, const uint16_t index, fui::ListItem& item) {
    item = static_cast<MetalioBtAudioActivity*>(ctx)->rows[index];
    item.actionValue = static_cast<int16_t>(index);
  };
  props.rowProviderCtx = this;
  props.count = static_cast<uint16_t>(rows.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
