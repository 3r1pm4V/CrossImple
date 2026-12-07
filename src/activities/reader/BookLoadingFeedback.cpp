#include "BookLoadingFeedback.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include "components/UITheme.h"

namespace {
constexpr unsigned long kOpeningFeedbackDelayMs = 280;
}

void BookLoadingFeedback::start() {
  pending = true;
  startMs = millis();
}

bool BookLoadingFeedback::showIfPending(GfxRenderer& renderer) {
  if (!renderer.hasFrameBuffer() || !pending) return false;
  if ((millis() - startMs) < kOpeningFeedbackDelayMs) return false;
  finish();
  // A prior notice may have a different size or orientation. Replace its pixels.
  renderer.clearScreen();
  GUI.drawPopup(renderer, tr(STR_LOADING));
  return true;
}

void BookLoadingFeedback::showIndexing(GfxRenderer& renderer) {
  finish();
  if (!renderer.hasFrameBuffer()) return;
  renderer.clearScreen();
  GUI.drawPopup(renderer, tr(STR_INDEXING));
}
