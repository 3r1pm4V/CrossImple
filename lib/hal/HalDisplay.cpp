#include <HalDisplay.h>
#include <HalGPIO.h>
#include <Logging.h>
#include <XteinkDetect.h>

#include "HalSpiBus.h"

namespace {
// Some SDK revisions omit the optional Quick Resume baseline restore API.
// Keep this check dependent on the display type so those revisions still build.
template <typename Display>
bool restoreVisibleFrameIfSupported(Display& display) {
  if constexpr (requires { display.restoreVisibleFrame(); }) {
    return display.restoreVisibleFrame();
  }
  // Older SDK revisions rely on the normal wake refresh instead.
  return false;
}
}  // namespace

// Global HalDisplay instance
HalDisplay display;

#define SD_SPI_MISO 7

HalDisplay::HalDisplay() : einkDisplay(EPD_SCLK, EPD_MOSI, EPD_CS, EPD_DC, EPD_RST, EPD_BUSY) {}

HalDisplay::~HalDisplay() {}

void HalDisplay::startBegin() {
#if !defined(SIMULATOR) && (FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || FREEINK_DEVICE_METALIO_EINK4)
  if (hardwareReady || beginDone) return;
  beginDone = xSemaphoreCreateBinaryStatic(&beginDoneStorage);
  // Initialization uses a temporary 6 KiB stack; it is returned before rendering.
  if (xTaskCreate(
          [](void* context) {
            auto* self = static_cast<HalDisplay*>(context);
            self->beginHardware();
            xSemaphoreGive(self->beginDone);
            vTaskDelete(nullptr);
          },
          "displayInit", 6144, this, 1, nullptr) != pdPASS) {
    beginDone = nullptr;
    LOG_ERR("HAL", "Display init task unavailable; using synchronous startup");
  }
#endif
}

void HalDisplay::beginHardware() {
  HalSpiBus::Lock spiLock;
#if !defined(SIMULATOR) && !FREEINK_MCU_C3
  freeink::applyXteinkDisplayController();
#endif
  if (gpio.deviceIsX3()) einkDisplay.setDisplayX3();
  einkDisplay.begin();
  hardwareReady = true;
}

void HalDisplay::wakeFromLightSleep() {
  HalSpiBus::Lock spiLock;
  einkDisplay.wakeFromDeepSleep();
  einkDisplay.skipInitialResync();
}

void HalDisplay::begin(bool seamless) {
#ifndef SIMULATOR
  if (beginDone) {
    xSemaphoreTake(beginDone, portMAX_DELAY);
    beginDone = nullptr;
  }
#endif
  if (!hardwareReady) beginHardware();
  HalSpiBus::Lock spiLock;
  if (seamless) {
    // Defuse the SDK's X3 _x3InitialFullSyncsRemaining counter (no-op on X4)
    // so the first paint isn't promoted to FULL (~770ms). Skips the wakeup-
    // gated requestResync() below for the same reason.
    einkDisplay.skipInitialResync();
    x3PendingInitialWakeClear = gpio.deviceIsX3();
    return;
  }
  x3PendingInitialWakeClear = false;
  // Request resync after specific wakeup events to ensure clean display state.
  const auto wakeupReason = gpio.getWakeupReason();
  if (wakeupReason == HalGPIO::WakeupReason::PowerButton || wakeupReason == HalGPIO::WakeupReason::AfterFlash ||
      wakeupReason == HalGPIO::WakeupReason::Other) {
    einkDisplay.requestResync();
  }
}

void HalDisplay::clearScreen(uint8_t color) const { einkDisplay.clearScreen(color); }

void HalDisplay::drawImage(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           bool fromProgmem) const {
  einkDisplay.drawImage(imageData, x, y, w, h, fromProgmem);
}

void HalDisplay::drawImageTransparent(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                      bool fromProgmem) const {
  einkDisplay.drawImageTransparent(imageData, x, y, w, h, fromProgmem);
}

EInkDisplay::RefreshMode convertRefreshMode(HalDisplay::RefreshMode mode) {
  switch (mode) {
    case HalDisplay::FULL_REFRESH:
      return EInkDisplay::FULL_REFRESH;
    case HalDisplay::HALF_REFRESH:
      return EInkDisplay::HALF_REFRESH;
    case HalDisplay::FAST_REFRESH:
    default:
      return EInkDisplay::FAST_REFRESH;
  }
}

void HalDisplay::applyX3HalfRefreshResync(const RefreshMode mode, const bool includeFullFallback) {
  const bool firstWakeClear = x3PendingInitialWakeClear;
  x3PendingInitialWakeClear = false;
  // On UC8253 X3 seamless wake (after skipInitialResync() marked DTM1 synced),
  // avoid forcing requestResync() on the initial wake clear so HALF_REFRESH
  // runs UC8253's single-pass _half scrub instead of a ~1.5s full+delay+settle cycle.
  // Subsequent in-session periodic/manual HALF refreshes still call requestResync(1).
  const bool needsResync =
      includeFullFallback ? (mode != RefreshMode::FAST_REFRESH) : (mode == RefreshMode::HALF_REFRESH);
  if (gpio.deviceIsX3() && needsResync && (!firstWakeClear || mode == RefreshMode::FULL_REFRESH)) {
    einkDisplay.requestResync(1);
  }
}

void HalDisplay::displayBuffer(HalDisplay::RefreshMode mode, bool turnOffScreen) {
  HalSpiBus::Lock spiLock;
  applyX3HalfRefreshResync(mode);

  einkDisplay.displayBuffer(convertRefreshMode(mode), turnOffScreen);
}

void HalDisplay::displayWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h, bool turnOffScreen) {
  HalSpiBus::Lock spiLock;
  einkDisplay.displayWindow(x, y, w, h, turnOffScreen);
}

void HalDisplay::setInverted(bool inverted) {
  HalSpiBus::Lock spiLock;
  einkDisplay.setInverted(inverted);
}

bool HalDisplay::restoreVisibleFrame() {
#ifdef SIMULATOR
  return false;
#else
  HalSpiBus::Lock spiLock;
  return restoreVisibleFrameIfSupported(einkDisplay);
#endif
}

void HalDisplay::displayBufferAsync(HalDisplay::RefreshMode mode) {
  applyX3HalfRefreshResync(mode);

  einkDisplay.displayBufferAsyncNoShadow(convertRefreshMode(mode));
}

void HalDisplay::waitRefreshComplete() { einkDisplay.waitRefreshComplete(); }

bool HalDisplay::supportsAsyncRefresh() const { return einkDisplay.supportsAsyncRefresh(); }

HalDisplay::GrayscaleCapabilities HalDisplay::grayscaleCapabilities(GrayscaleMode mode) const {
  return einkDisplay.grayscaleCapabilities(mode);
}

bool HalDisplay::supportsAsyncGrayscaleBase() const { return grayscaleCapabilities().asyncBase; }

bool HalDisplay::combinesGrayscaleBase() const {
  return grayscaleCapabilities().base == freeink::GrayscaleBase::Combined;
}

void HalDisplay::setReaderRefresh(const bool reading) { einkDisplay.setReaderRefresh(reading); }

bool HalDisplay::displayGrayscaleBase(GrayscaleMode mode, RefreshMode fallback, bool turnOffScreen) {
  HalSpiBus::Lock spiLock;
  applyX3HalfRefreshResync(fallback);
  return einkDisplay.displayGrayscaleBase(mode, convertRefreshMode(fallback), turnOffScreen);
}

void HalDisplay::refreshDisplay(HalDisplay::RefreshMode mode, bool turnOffScreen) {
  HalSpiBus::Lock spiLock;
  applyX3HalfRefreshResync(mode);

  einkDisplay.refreshDisplay(convertRefreshMode(mode), turnOffScreen);
}

bool HalDisplay::isInverted() const { return einkDisplay.isInverted(); }

void HalDisplay::powerOffBetweenFrames() {
  HalSpiBus::Lock spiLock;
  einkDisplay.powerOffBetweenFrames();
}

void HalDisplay::deepSleep() {
  HalSpiBus::Lock spiLock;
  einkDisplay.deepSleep();
}

uint8_t* HalDisplay::getFrameBuffer() const { return einkDisplay.getFrameBuffer(); }

uint8_t* HalDisplay::lendFrameBufferStorage(uint32_t* sizeOut) { return einkDisplay.lendBuildStorage(sizeOut); }

void HalDisplay::returnFrameBufferStorage() { einkDisplay.returnBuildStorage(); }

void HalDisplay::copyGrayscaleBuffers(const uint8_t* lsbBuffer, const uint8_t* msbBuffer) {
  einkDisplay.copyGrayscaleBuffers(lsbBuffer, msbBuffer);
}

void HalDisplay::displayGrayscaleBase(RefreshMode fallback, bool turnOffScreen) {
  applyX3HalfRefreshResync(fallback, true);

  einkDisplay.displayGrayscaleBase(convertRefreshMode(fallback), turnOffScreen);
}

void HalDisplay::preconditionGrayscale() { einkDisplay.preconditionGrayscale(); }

void HalDisplay::preconditionGrayscale(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  einkDisplay.preconditionGrayscale(x, y, w, h);
}

void HalDisplay::copyGrayscaleLsbBuffers(const uint8_t* lsbBuffer) { einkDisplay.copyGrayscaleLsbBuffers(lsbBuffer); }

void HalDisplay::copyGrayscaleMsbBuffers(const uint8_t* msbBuffer) { einkDisplay.copyGrayscaleMsbBuffers(msbBuffer); }

void HalDisplay::cleanupGrayscaleBuffers(const uint8_t* bwBuffer) { einkDisplay.cleanupGrayscaleBuffers(bwBuffer); }

void HalDisplay::displayGrayBuffer(bool turnOffScreen) {
  HalSpiBus::Lock spiLock;
  einkDisplay.displayGrayBuffer(turnOffScreen);
}

void HalDisplay::writeGrayscalePlaneStrip(bool lsbPlane, const uint8_t* rows, uint16_t yStart, uint16_t numRows) {
  HalSpiBus::Lock spiLock;
  einkDisplay.writeGrayscalePlaneStrip(lsbPlane ? EInkDisplay::GRAY_PLANE_LSB : EInkDisplay::GRAY_PLANE_MSB, rows,
                                       yStart, numRows);
}

bool HalDisplay::shouldSkipImageBlanking() const {
  // CrossInk's extra white-image pass is redundant on UC8179. Its driver
  // always supports async display; the existing query also excludes inverted
  // output, a pending inversion transition, and an uninitialized driver.
  return BoardConfig::ACTIVE.displayController == BoardConfig::DisplayController::UC8179 &&
         einkDisplay.supportsAsyncRefresh();
}

bool HalDisplay::supportsStripGrayscale() const { return einkDisplay.supportsStripGrayscale(); }

const char* HalDisplay::getControllerName() const { return einkDisplay.getControllerName(); }

uint16_t HalDisplay::getDisplayWidth() const { return einkDisplay.getDisplayWidth(); }

uint16_t HalDisplay::getDisplayHeight() const { return einkDisplay.getDisplayHeight(); }

uint16_t HalDisplay::getDisplayWidthBytes() const { return einkDisplay.getDisplayWidthBytes(); }

uint32_t HalDisplay::getBufferSize() const { return einkDisplay.getBufferSize(); }

bool HalDisplay::supportsDeferredGrayscaleBase() const {
#ifdef SIMULATOR
  return false;
#else
  return einkDisplay.supportsDeferredGrayscaleBase();
#endif
}

bool HalDisplay::displayGrayscaleBaseAsync(RefreshMode fallback) {
#ifdef SIMULATOR
  displayGrayscaleBase(fallback);
  return false;
#else
  HalSpiBus::Lock spiLock;
  return einkDisplay.displayGrayscaleBaseAsync(convertRefreshMode(fallback));
#endif
}
