#include "HalPowerManager.h"

#include <BoardConfig.h>
#include <Logging.h>
#include <PowerManager.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <soc/soc_caps.h>

#include <cassert>

#include "HalGPIO.h"

HalPowerManager powerManager;  // Singleton instance

namespace {
void disableWiFiBeforeDeepSleep() {
  const wifi_mode_t wifiMode = WiFi.getMode();
  if (wifiMode == WIFI_MODE_NULL) {
    return;
  }

  LOG_DBG("PWR", "Disabling WiFi before deep sleep (mode=%d)", static_cast<int>(wifiMode));
  if (wifiMode & WIFI_MODE_AP) {
    WiFi.softAPdisconnect(true);
  }
  if (wifiMode & WIFI_MODE_STA) {
    WiFi.disconnect(true);
  }
  delay(30);
  WiFi.mode(WIFI_OFF);
  delay(30);
}
}  // namespace

void HalPowerManager::begin() {
  if (BoardConfig::ACTIVE.batteryAdc >= 0) {
    pinMode(BoardConfig::ACTIVE.batteryAdc, INPUT);
  }
  normalFreq = getCpuFrequencyMhz();
  modeMutex = xSemaphoreCreateMutex();
  assert(modeMutex != nullptr);
}

bool HalPowerManager::updateBatteryCalibration() {
  if (BoardConfig::ACTIVE.board != BoardConfig::Board::XteinkX3 &&
      BoardConfig::ACTIVE.board != BoardConfig::Board::XteinkX3Uc8279)
    return false;

  // The SDK performs one best-effort attempt per boot. False is terminal,
  // including I2C failure; an interrupted/failed load is retried next boot.
  const bool wasPending = batteryCalibrationPending;
  batteryCalibrationPending = BatteryMonitor::loadDesignCapacity();
  if (wasPending && !batteryCalibrationPending) {
    _batteryPollStarted = false;  // Sample the corrected gauge on the next battery read.
    LOG_INF("PWR", "X3 battery capacity check finished");
  }
  return batteryCalibrationPending;
}

void HalPowerManager::setPowerSaving(bool enabled) {
  if (normalFreq <= 0) {
    return;  // invalid state
  }

  if (modeMutex != nullptr) {
    xSemaphoreTake(modeMutex, portMAX_DELAY);
  }

  auto wifiMode = WiFi.getMode();
  if (wifiMode != WIFI_MODE_NULL) {
    // Wifi is active, force disabling power saving
    enabled = false;
  }

  const bool locked = lockCount > 0;

  if (!locked && enabled && !isLowPower) {
    LOG_DBG("PWR", "Going to low-power mode");
    if (!setCpuFrequencyMhz(LOW_POWER_FREQ)) {
      LOG_DBG("PWR", "Failed to set CPU frequency = %d MHz", LOW_POWER_FREQ);
      if (modeMutex != nullptr) {
        xSemaphoreGive(modeMutex);
      }
      return;
    }
    isLowPower = true;

  } else if ((!enabled || locked) && isLowPower) {
    LOG_DBG("PWR", "Restoring normal CPU frequency");
    if (!setCpuFrequencyMhz(normalFreq)) {
      LOG_DBG("PWR", "Failed to set CPU frequency = %d MHz", normalFreq);
      if (modeMutex != nullptr) {
        xSemaphoreGive(modeMutex);
      }
      return;
    }
    isLowPower = false;
  }

  if (modeMutex != nullptr) {
    xSemaphoreGive(modeMutex);
  }

  // Otherwise, no change needed
}

void HalPowerManager::startDeepSleep(HalGPIO& gpio) const {
  // Once started, let the SDK exit configuration mode and seal the gauge.
  // Sleep runs on the main task after rendering has stopped. The SDK bounds
  // every wait; ordinary sleep has no delay once the startup check is done.
  while (batteryCalibrationPending && BatteryMonitor::loadDesignCapacity()) {
    delay(20);
  }
  disableWiFiBeforeDeepSleep();

#ifdef ENABLE_SERIAL_LOG
  // Tear down HWCDC so the host sees a clean disconnect and the peripheral
  // doesn't hold power domains that interfere with USB-powered GPIO wake.
  // logSerial is the raw HWCDC reference; Serial is the MySerialImpl proxy
  // (which doesn't expose end()).
  logSerial.end();
#endif

#if !SOC_PM_SUPPORT_EXT1_WAKEUP
  // Release every configured battery latch. BoardConfig owns the pin mapping;
  // the collision guard prevents a stale/mismatched profile from driving a
  // display or SD bus pin low and holding it through sleep.
  for (const int8_t pin : {BoardConfig::ACTIVE.power.latch0, BoardConfig::ACTIVE.power.latch1}) {
    if (pin < 0 || BoardConfig::latchConflictsWithBus(pin)) continue;
    const auto latch = static_cast<gpio_num_t>(pin);
    gpio_hold_dis(latch);
    gpio_set_direction(latch, GPIO_MODE_OUTPUT);
    gpio_set_level(latch, 0);
    gpio_hold_en(latch);
  }
#else
  // Keep configured power latches asserted through deep sleep. The SDK isolates
  // GPIO pads before sleeping, so an unheld latch can float LOW once external
  // power is removed and turn a fast wake into a cold boot. This is deliberately
  // complementary to the C3 path above, where the battery latch must go LOW.
  for (const int8_t pin : {BoardConfig::ACTIVE.power.latch0, BoardConfig::ACTIVE.power.latch1}) {
    if (pin < 0 || BoardConfig::latchConflictsWithBus(pin)) continue;
    const auto latch = static_cast<gpio_num_t>(pin);
    gpio_hold_dis(latch);
    gpio_set_direction(latch, GPIO_MODE_OUTPUT);
    gpio_set_level(latch, 1);
    gpio_hold_en(latch);
  }
#endif

  // Cut the gated peripheral rails (touch/SD/EPD on boards like the Sticky) and
  // hold the enables off through deep sleep — otherwise the GT911 and SD card
  // stay powered all through "off" and drain the battery. No-op on boards with
  // no switched rails (X4/X3). Trade-off: no touch-to-wake; wake is the power
  // button. Must run after display.deepSleep() so the panel controller gets its
  // deep-sleep command while its rail is still up (enterDeepSleep() in main.cpp
  // guarantees that ordering).
  freeink::PowerManager::powerDownRailsForSleep();

#if FREEINK_DEVICE_METALIO_EINK4
  // On battery the power switch cuts the board's power. If USB keeps it alive,
  // wait for a fresh press and reboot because storage and the panel are down.
  freeink::metalio::powerOff();
  constexpr gpio_num_t kPowerPin = GPIO_NUM_3;
  while (gpio_get_level(kPowerPin) == 0) {
    delay(10);
  }
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  gpio_intr_disable(kPowerPin);
  const bool gpioWakeArmed = gpio_wakeup_enable(kPowerPin, GPIO_INTR_LOW_LEVEL) == ESP_OK &&
                            esp_sleep_enable_gpio_wakeup() == ESP_OK;
  while (true) {
    if (gpioWakeArmed && esp_light_sleep_start() == ESP_OK &&
        esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO) {
      break;
    }
    // A press can also arrive before sleep starts and cause sleep rejection.
    if (gpio_get_level(kPowerPin) == 0) break;
    delay(10);
  }
  while (gpio_get_level(kPowerPin) == 0) {
    delay(10);
  }
  esp_restart();
#endif

  // The SDK convenience helper currently isolates every GPIO after arming the
  // wake source. On the ESP32-C3 that overwrites the power pin's sleep input
  // configuration, so short presses can be missed. Isolate first, then restore
  // and arm the board-configured power pin immediately before sleeping.
  // Ported from paperpaw-main (sleeping.rs: HELD_MS = 10000, button_released()):
  // bound the release wait to 10s so a jammed button in a case does not spin
  // the CPU forever or trigger an immediate deep-sleep wake loop.
  const bool powerReleased = freeink::PowerManager::waitForPowerButtonRelease();
  esp_sleep_config_gpio_isolate();
  if (powerReleased) {
    freeink::PowerManager::armPowerButtonWakeup();
  }
#if SOC_PM_SUPPORT_EXT1_WAKEUP
  else {
    const int8_t pin = BoardConfig::ACTIVE.input.power;
    if (pin >= 0) {
      const bool activeHigh = BoardConfig::ACTIVE.input.powerActiveHigh;
      pinMode(pin, activeHigh ? INPUT_PULLDOWN : INPUT_PULLUP);
      freeink::PowerManager::armWakeOnPins(1ULL << pin, /*wakeLow=*/activeHigh);
    }
  }
#endif
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}

uint16_t HalPowerManager::getBatteryPercentage() const {
  static const BatteryMonitor battery;
  const bool hasGauge = BoardConfig::ACTIVE.batteryGauge.gaugeAddr != 0;
  const unsigned long now = millis();
  if (_batteryPollStarted && (now - _batteryLastPollMs) < BATTERY_POLL_MS) {
    return hasGauge ? _batteryCachedPercent : _batteryCachedPercent / 10;
  }

  _batteryLastPollMs = now;
  if (hasGauge) {
    _batteryPollStarted = true;
    uint16_t percent = 0;
    if (!battery.readPercentageChecked(percent)) {
      return _batteryCachedPercent;
    }
    _batteryCachedPercent = percent;
    return _batteryCachedPercent;
  }

  // Smooth once per poll, independent of how many times the UI measures or draws it.
  const uint16_t percent = battery.readPercentage();
  if (!_batteryPollStarted) {
    _batteryCachedPercent = 10 * percent;
  } else {
    _batteryCachedPercent = (_batteryCachedPercent * 9 + percent * 10) / 10;
  }
  _batteryPollStarted = true;
  return _batteryCachedPercent / 10;
}

#if CROSSINK_BATTERY_DIAG_LOG
bool HalPowerManager::getBatteryDiagnostics(BatteryDiagnostics& out) const {
  // Function-local like getBatteryPercentage()'s: BoardConfig::ACTIVE is only
  // resolved once HalGPIO::begin() has run the X3/X4 probe, so a file-scope
  // instance could be constructed against an unresolved profile.
  static const BatteryMonitor battery;
  const BatteryMonitor::Status status = battery.readStatus();
  if (!status.supported) {
    LOG_ERR("PWR", "Battery diagnostics unsupported on this board");
    return false;
  }
  out.soc = status.percentage;
  out.millivolts = status.millivolts;
  out.charging = status.charging;
  out.socKnown = status.percentageKnown;
  out.millivoltsKnown = status.millivoltsKnown;
  out.chargingKnown = status.chargingKnown;
  out.externalPower = status.externalPower;
  out.externalPowerKnown = status.externalPowerKnown;
  out.chargeComplete = status.chargeComplete;
  out.chargeCompleteKnown = status.chargeCompleteKnown;
  out.chargerStatus = status.chargerStatus;
  out.displayedKnown = _batteryPollStarted;
  out.displayedPercent =
      BoardConfig::ACTIVE.batteryGauge.gaugeAddr != 0 ? _batteryCachedPercent : _batteryCachedPercent / 10;
  out.sampleAgeMs = millis() - _batteryLastPollMs;
  return true;
}
#endif

HalPowerManager::Lock::Lock() {
  xSemaphoreTake(powerManager.modeMutex, portMAX_DELAY);
  ++powerManager.lockCount;
  xSemaphoreGive(powerManager.modeMutex);
  // Immediately restore normal CPU frequency if currently in low-power mode.
  powerManager.setPowerSaving(false);
}

HalPowerManager::Lock::~Lock() {
  xSemaphoreTake(powerManager.modeMutex, portMAX_DELAY);
  --powerManager.lockCount;
  xSemaphoreGive(powerManager.modeMutex);
}
