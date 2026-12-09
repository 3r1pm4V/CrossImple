#include "AudioPlayerActivity.h"

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <GfxRenderer.h>
#include <I18n.h>
#include <MetalioAudio.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "MetalioAudioPlayer.h"
#include "activities/settings/MetalioBtAudioActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "fontIds.h"

void AudioPlayerActivity::onEnter() {
  Activity::onEnter();
  auto& player = MetalioAudioPlayer::instance();
  if (!filePath_.empty() && (!player.isActive() || player.currentPath() != filePath_)) {
    player.playFile(filePath_);
  }
  requestUpdate();
}

void AudioPlayerActivity::loop() {
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();  // Keep playing in background
    return;
  }

  auto& player = MetalioAudioPlayer::instance();
  const Layout l = computeLayout();

  int tapX = 0, tapY = 0;
  const bool tapped = mappedInput.wasScreenTapped(tapX, tapY);
  auto hit = [&](const Rect& r) {
    return tapped && tapX >= r.x && tapX < (r.x + r.width) && tapY >= r.y && tapY < (r.y + r.height);
  };

  bool changed = false;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) || hit(l.playRect)) {
    if (player.isActive()) {
      player.togglePause();
    } else if (!filePath_.empty()) {
      player.playFile(filePath_);
    } else if (!player.currentPath().empty()) {
      player.playFile(player.currentPath());
    }
    changed = true;
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Left) || hit(l.prevRect)) {
    if (player.prevTrack()) changed = true;
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Right) || hit(l.nextRect)) {
    if (player.nextTrack()) changed = true;
  } else if (hit(l.seekBackRect)) {
    if (player.isActive()) {
      player.seekBySeconds(-15);
      changed = true;
    }
  } else if (hit(l.seekFwdRect)) {
    if (player.isActive()) {
      player.seekBySeconds(15);
      changed = true;
    }
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Up) || hit(l.volUpRect)) {
    player.setVolume(static_cast<uint8_t>(std::min(100, static_cast<int>(player.volume()) + 10)));
    changed = true;
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Down) || hit(l.volDownRect)) {
    player.setVolume(static_cast<uint8_t>(std::max(0, static_cast<int>(player.volume()) - 10)));
    changed = true;
  } else if (hit(l.btRect)) {
    activityManager.pushActivity(std::make_unique<MetalioBtAudioActivity>(renderer, mappedInput));
    return;
  } else if (hit(l.speedRect)) {
    player.cycleSpeed();
    changed = true;
  } else if (hit(l.stopRect)) {
    if (player.stop()) {
      finish();
    } else {
      requestUpdate();
    }
    return;
  } else if (tapped && tapX >= l.barX && tapX <= (l.barX + l.barW) && tapY >= (l.barY - 18) &&
             tapY <= (l.barY + 18)) {
    if (player.isActive() && l.barW > 0) {
      const int pct = std::clamp(((tapX - l.barX) * 100) / l.barW, 0, 100);
      player.seekToPercent(static_cast<uint8_t>(pct));
      changed = true;
    }
  }

  if (changed) {
    requestUpdate();
    return;
  }

  if (millis() - lastPollMs_ < 500) return;
  lastPollMs_ = millis();

  // Refresh time display every 5 seconds on idle playback to minimize E-ink flicker.
  const uint32_t bucket = player.elapsedSeconds() / 5;
  const uint8_t btMode = static_cast<uint8_t>(freeink::metalio::btAudioMode());
  if (bucket != lastElapsedBucket_ || player.trackIndex() != lastTrackIdx_ ||
      player.isActive() != lastActive_ || player.isPaused() != lastPaused_ || player.volume() != lastVolume_ ||
      btMode != lastBtMode_ || player.speed() != lastSpeed_) {
    requestUpdate();
  }
}

AudioPlayerActivity::Layout AudioPlayerActivity::computeLayout() const {
  Layout l;
  const int w = renderer.getScreenWidth();
  const int h = renderer.getScreenHeight();
  l.header = TouchHeaderBackButton::headerRect(renderer, mappedInput);

  const int top = l.header.y + l.header.height + 10;
  l.titleY = top;

  const int bottom = h - 22;
  const int playR = std::min(42, std::max(30, std::min(w, h) / 11));
  const int sideR = std::max(26, (playR * 3) / 4);
  const int ctrlCy = bottom - playR;
  const int ctrlGap = std::max(26, w / 10);

  l.playRect = Rect{w / 2 - playR, ctrlCy - playR, playR * 2, playR * 2};
  l.prevRect = Rect{w / 2 - playR - ctrlGap - sideR * 2, ctrlCy - sideR, sideR * 2, sideR * 2};
  l.nextRect = Rect{w / 2 + playR + ctrlGap, ctrlCy - sideR, sideR * 2, sideR * 2};

  l.timeY = l.playRect.y - 36;
  l.barX = 28;
  l.barW = w - 56;
  l.barY = l.timeY - 18;

  // Two compact utility rows above the progress bar
  const int row2Y = l.barY - 48;
  const int row1Y = row2Y - 44;
  const int utilH = 34;
  const int smallW = 64;

  // Row 1: [-15s]  [Vol -]  Vol 80%  [Vol +]  [+15s]
  l.seekBackRect = Rect{28, row1Y, smallW, utilH};
  l.volDownRect = Rect{28 + smallW + 8, row1Y, smallW, utilH};
  l.seekFwdRect = Rect{w - 28 - smallW, row1Y, smallW, utilH};
  l.volUpRect = Rect{l.seekFwdRect.x - 8 - smallW, row1Y, smallW, utilH};

  // Row 2: [Out: Spk]  [1.0x]  [Stop]
  l.btRect = Rect{28, row2Y, 110, utilH};
  l.speedRect = Rect{w / 2 - 40, row2Y, 80, utilH};
  l.stopRect = Rect{w - 28 - 80, row2Y, 80, utilH};

  const int discTop = top + 38;
  const int discBottom = row1Y - 12;
  const int availH = std::max(70, discBottom - discTop);
  l.discR = std::min((w - 88) / 2, availH / 2);
  l.discCx = w / 2;
  l.discCy = discTop + availH / 2;
  return l;
}

void AudioPlayerActivity::drawCircleOutline(const int cx, const int cy, const int r, const int lineWidth) const {
  if (r <= 1) return;
  renderer.drawRoundedRect(cx - r, cy - r, r * 2, r * 2, lineWidth, r, true);
}

void AudioPlayerActivity::drawTransportIcons(const Layout& l, const bool playing) const {
  const int px = l.prevRect.x + l.prevRect.width / 2;
  const int py = l.prevRect.y + l.prevRect.height / 2;
  const int ps = std::max(9, l.prevRect.width / 5);
  renderer.drawLine(px - ps, py - ps, px - ps, py + ps, 2, true);
  renderer.drawLine(px - ps + 3, py, px + ps, py - ps, 2, true);
  renderer.drawLine(px - ps + 3, py, px + ps, py + ps, 2, true);
  renderer.drawLine(px + ps, py - ps, px + ps, py + ps, 2, true);

  const int cx = l.playRect.x + l.playRect.width / 2;
  const int cy = l.playRect.y + l.playRect.height / 2;
  const int cs = std::max(12, l.playRect.width / 5);
  if (playing) {
    const int gap = std::max(6, cs / 2);
    renderer.fillRect(cx - gap - 3, cy - cs, 5, cs * 2, true);
    renderer.fillRect(cx + gap - 2, cy - cs, 5, cs * 2, true);
  } else {
    renderer.drawLine(cx - cs + 3, cy - cs, cx - cs + 3, cy + cs, 2, true);
    renderer.drawLine(cx - cs + 3, cy - cs, cx + cs + 2, cy, 2, true);
    renderer.drawLine(cx - cs + 3, cy + cs, cx + cs + 2, cy, 2, true);
  }

  const int nx = l.nextRect.x + l.nextRect.width / 2;
  const int ny = l.nextRect.y + l.nextRect.height / 2;
  const int ns = std::max(9, l.nextRect.width / 5);
  renderer.drawLine(nx - ns, ny - ns, nx - ns, ny + ns, 2, true);
  renderer.drawLine(nx - ns, ny - ns, nx + ns - 3, ny, 2, true);
  renderer.drawLine(nx - ns, ny + ns, nx + ns - 3, ny, 2, true);
  renderer.drawLine(nx + ns, ny - ns, nx + ns, ny + ns, 2, true);
}

void AudioPlayerActivity::render(RenderLock&&) {
  const auto& player = MetalioAudioPlayer::instance();
  const uint32_t elapsed = player.elapsedSeconds();
  const uint32_t total = player.totalSeconds();
  lastElapsedBucket_ = elapsed / 5;
  lastTrackIdx_ = player.trackIndex();
  lastProgress_ = player.progressPercent();
  lastActive_ = player.isActive();
  lastPaused_ = player.isPaused();
  lastVolume_ = player.volume();
  lastBtMode_ = static_cast<uint8_t>(freeink::metalio::btAudioMode());
  lastSpeed_ = player.speed();

  renderer.clearScreen();
  const Layout l = computeLayout();

  // Header ("Music" + back button + battery/status)
  TouchHeaderBackButton::draw(renderer, l.header, tr(STR_MUSIC), false);

  // Track title
  std::string title = player.currentTitle();
  if (title.empty()) title = tr(STR_NO_TRACK);
  const auto lines = renderer.wrappedText(UI_12_FONT_ID, title.c_str(), renderer.getScreenWidth() - 56, 1);
  if (!lines.empty()) {
    renderer.drawText(UI_12_FONT_ID, 28, l.titleY, lines[0].c_str(), true);
  }

  // Vinyl disc illustration
  drawCircleOutline(l.discCx, l.discCy, l.discR, 2);
  if (l.discR > 30) {
    renderer.drawArc((l.discR * 7) / 10, l.discCx, l.discCy, -1, -1, 1, true);
    renderer.drawArc((l.discR * 7) / 10, l.discCx, l.discCy, 1, 1, 1, true);
    drawCircleOutline(l.discCx, l.discCy, (l.discR * 32) / 100, 1);
    drawCircleOutline(l.discCx, l.discCy, std::max(5, (l.discR * 9) / 100), 2);
  }

  auto drawPill = [&](const Rect& r, const char* txt) {
    renderer.drawRoundedRect(r.x, r.y, r.width, r.height, 1, 8, true);
    const int tw = renderer.getTextWidth(UI_10_FONT_ID, txt);
    const int th = renderer.getLineHeight(UI_10_FONT_ID);
    renderer.drawText(UI_10_FONT_ID, r.x + (r.width - tw) / 2, r.y + (r.height - th) / 2, txt, true);
  };

  drawPill(l.seekBackRect, "-15s");
  drawPill(l.volDownRect, "Vol-");
  drawPill(l.volUpRect, "Vol+");
  drawPill(l.seekFwdRect, "+15s");

  char volStr[12];
  std::snprintf(volStr, sizeof(volStr), "%u%%", static_cast<unsigned>(lastVolume_));
  const int volW = renderer.getTextWidth(UI_10_FONT_ID, volStr);
  const int volCenterX = (l.volDownRect.x + l.volDownRect.width + l.volUpRect.x) / 2;
  const int volH = renderer.getLineHeight(UI_10_FONT_ID);
  renderer.drawText(UI_10_FONT_ID, volCenterX - volW / 2, l.volDownRect.y + (l.volDownRect.height - volH) / 2, volStr,
                    true);

  const auto btMode = freeink::metalio::btAudioMode();
  const char* outLabel = (btMode == freeink::metalio::BtAudioMode::HeadsetTx) ? tr(STR_OUT_BT) : tr(STR_OUT_SPK);
  drawPill(l.btRect, outLabel);
  char spdStr[16];
  std::snprintf(spdStr, sizeof(spdStr), "%.2gx", static_cast<double>(player.speed()));
  drawPill(l.speedRect, spdStr);
  drawPill(l.stopRect, tr(STR_STOP));

  // Progress bar + thumb
  renderer.drawLine(l.barX, l.barY, l.barX + l.barW, l.barY, 2, true);
  const int knobX = l.barX + (l.barW * static_cast<int>(lastProgress_)) / 100;
  renderer.fillRoundedRect(knobX - 6, l.barY - 6, 12, 12, 6, Color::Black);

  // Elapsed | Track index (e.g. 1/12) | Total duration
  char elapsedStr[16];
  std::snprintf(elapsedStr, sizeof(elapsedStr), "%02lu:%02lu", static_cast<unsigned long>(elapsed / 60),
                static_cast<unsigned long>(elapsed % 60));
  renderer.drawText(UI_10_FONT_ID, l.barX, l.timeY, elapsedStr, true);

  char midStr[24];
  if (player.trackCount() > 0) {
    std::snprintf(midStr, sizeof(midStr), "%u/%u", static_cast<unsigned>(lastTrackIdx_ + 1),
                  static_cast<unsigned>(player.trackCount()));
  } else {
    std::snprintf(midStr, sizeof(midStr), "%u%%", static_cast<unsigned>(lastProgress_));
  }
  const int midW = renderer.getTextWidth(UI_10_FONT_ID, midStr);
  renderer.drawText(UI_10_FONT_ID, l.barX + (l.barW - midW) / 2, l.timeY, midStr, true);

  char totalStr[24];
  const std::string err = player.lastError();
  if (!err.empty() && !lastActive_) {
    std::snprintf(totalStr, sizeof(totalStr), "%s", err.c_str());
  } else if (total > 0) {
    std::snprintf(totalStr, sizeof(totalStr), "%02lu:%02lu", static_cast<unsigned long>(total / 60),
                  static_cast<unsigned long>(total % 60));
  } else {
    std::snprintf(totalStr, sizeof(totalStr), "%s",
                  lastActive_ ? (lastPaused_ ? tr(STR_PAUSED) : tr(STR_PLAYING)) : tr(STR_STOPPED));
  }
  const int totW = renderer.getTextWidth(UI_10_FONT_ID, totalStr);
  renderer.drawText(UI_10_FONT_ID, l.barX + l.barW - totW, l.timeY, totalStr, true);

  // 3 circular transport buttons
  drawCircleOutline(l.prevRect.x + l.prevRect.width / 2, l.prevRect.y + l.prevRect.height / 2, l.prevRect.width / 2, 2);
  drawCircleOutline(l.playRect.x + l.playRect.width / 2, l.playRect.y + l.playRect.height / 2, l.playRect.width / 2, 2);
  drawCircleOutline(l.nextRect.x + l.nextRect.width / 2, l.nextRect.y + l.nextRect.height / 2, l.nextRect.width / 2, 2);
  drawTransportIcons(l, lastActive_ && !lastPaused_);

  renderer.displayBuffer();
}

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
