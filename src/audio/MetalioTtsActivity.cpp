#include "MetalioTtsActivity.h"

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <GfxRenderer.h>
#include <I18n.h>
#include <MetalioAudio.h>

#include <algorithm>
#include <cstdio>

#include "MetalioTtsService.h"
#include "activities/settings/MetalioBtAudioActivity.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
constexpr int kRowPlayPause = 0;
constexpr int kRowStop = 1;
constexpr int kRowVoice = 2;
constexpr int kRowSpeed = 3;
constexpr int kRowVolUp = 4;
constexpr int kRowVolDown = 5;
constexpr int kRowOutput = 6;
constexpr int kRowStatus = 7;
}  // namespace

void MetalioTtsActivity::onEnter() {
  UiListActivity::onEnter();
  refresh();
  requestUpdate();
}

void MetalioTtsActivity::loop() {
  UiListActivity::loop();
  if (millis() - lastPollMs_ < 400) return;
  lastPollMs_ = millis();

  const auto& tts = MetalioTtsService::instance();
  const std::string err = tts.lastError();
  if (tts.isActive() != lastActive_ || tts.isLoading() != lastLoading_ || tts.isPaused() != lastPaused_ ||
      err != lastError_) {
    refresh();
    requestUpdate();
  }
}

void MetalioTtsActivity::refresh() {
  RenderLock lock(*this);
  rows_.clear();
  labels_.clear();
  values_.clear();

  const auto& tts = MetalioTtsService::instance();
  lastActive_ = tts.isActive();
  lastLoading_ = tts.isLoading();
  lastPaused_ = tts.isPaused();
  lastError_ = tts.lastError();

  const char* playLbl = !lastActive_ ? tr(STR_START_READ_ALOUD) : (lastPaused_ ? tr(STR_RESUME) : tr(STR_PAUSE));
  const char* playVal = lastLoading_ ? tr(STR_LOADING) : (lastActive_ ? (lastPaused_ ? tr(STR_PAUSED) : tr(STR_SPEAKING)) : tr(STR_OFF));

  char spdBuf[16];
  std::snprintf(spdBuf, sizeof(spdBuf), "%.2gx", static_cast<double>(tts.speed()));
  char volBuf[16];
  std::snprintf(volBuf, sizeof(volBuf), "%u%%", static_cast<unsigned>(tts.volume()));
  const bool btOut = freeink::metalio::btAudioMode() == freeink::metalio::BtAudioMode::HeadsetTx;

  labels_.push_back(playLbl);
  values_.push_back(playVal);
  labels_.push_back(tr(STR_STOP_READ_ALOUD));
  values_.push_back(lastActive_ ? tr(STR_STOP) : "-");
  labels_.push_back(tr(STR_VOICE));
  values_.push_back(tts.voiceLabel());
  labels_.push_back(tr(STR_SPEED));
  values_.push_back(spdBuf);
  labels_.push_back(tr(STR_VOLUME_UP));
  values_.push_back(volBuf);
  labels_.push_back(tr(STR_VOLUME_DOWN));
  values_.push_back(volBuf);
  labels_.push_back(tr(STR_AUDIO_OUTPUT));
  values_.push_back(btOut ? tr(STR_BT_HEADSET_OUT) : tr(STR_SPEAKER_OUT));
  labels_.push_back(tr(STR_STATUS));
  values_.push_back(lastError_.empty() ? (lastActive_ ? tr(STR_READY) : tr(STR_IDLE)) : lastError_);

  rows_.resize(labels_.size());
  for (size_t i = 0; i < labels_.size(); ++i) {
    rows_[i].label = labels_[i].c_str();
    rows_[i].value = values_[i].c_str();
    rows_[i].enabled = (i != kRowStatus) && (i != kRowStop || lastActive_);
  }
}

void MetalioTtsActivity::activateIndex(const int index) {
  auto& tts = MetalioTtsService::instance();
  switch (index) {
    case kRowPlayPause:
      if (tts.isActive()) {
        tts.togglePause();
      } else if (!pageText_.empty()) {
        tts.start(pageText_);
      }
      break;
    case kRowStop:
      tts.stop();
      break;
    case kRowVoice:
      tts.cycleVoice();
      break;
    case kRowSpeed:
      tts.cycleSpeed();
      break;
    case kRowVolUp:
      tts.setVolume(static_cast<uint8_t>(std::min(100, static_cast<int>(tts.volume()) + 10)));
      break;
    case kRowVolDown:
      tts.setVolume(static_cast<uint8_t>(std::max(0, static_cast<int>(tts.volume()) - 10)));
      break;
    case kRowOutput:
      activityManager.pushActivity(std::make_unique<MetalioBtAudioActivity>(renderer, mappedInput));
      return;
    default:
      return;
  }
  refresh();
  requestUpdate();
}

void MetalioTtsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.rowProvider = [](void* ctx, const uint16_t index, fui::ListItem& item) {
    item = static_cast<MetalioTtsActivity*>(ctx)->rows_[index];
    item.actionValue = static_cast<int16_t>(index);
  };
  props.rowProviderCtx = this;
  props.count = static_cast<uint16_t>(rows_.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
