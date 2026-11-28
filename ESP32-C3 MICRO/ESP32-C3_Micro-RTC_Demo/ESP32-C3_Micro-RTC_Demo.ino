#include <Arduino.h>
#include "soc/rtc.h"
#include "esp_private/esp_clk.h"
#include "esp_sleep.h"

// ------------------------- Board configuration -------------------------
#define LED_PIN        7
#define LED_ON_LEVEL   HIGH   // change to LOW if the LED is active-low
#define LED_OFF_LEVEL  LOW

#define SLEEP_SECONDS       10   // sleep duration per cycle
#define SLEEP_WAKE_CYCLES   3    // number of sleep/wake cycles, then stop
// -----------------------------------------------------------------------

static constexpr uint32_t CAL_CYCLES = 576;

RTC_DATA_ATTR uint32_t wakeCount = 0;
static bool testDone = false;

static bool enableExternal32k() {
  // Power up the 32 kHz crystal oscillator
  rtc_clk_32k_enable(true);

  // Wait for the crystal to start
  uint32_t cal = 0;
  for (int i = 0; i < 20; ++i) {
    cal = rtc_clk_cal(RTC_CAL_32K_XTAL, CAL_CYCLES);
    if (cal != 0) break;
    delay(50);
  }
  if (cal == 0) {
    rtc_clk_32k_enable(false);
    return false;
  }

  // Let the oscillator settle. Stop when two readings agree within ~2 ppm.
  delay(1000);
  uint32_t prev = rtc_clk_cal(RTC_CAL_32K_XTAL, CAL_CYCLES);
  if (prev == 0) prev = cal;

  for (int i = 0; i < 40; ++i) {
    delay(100);
    uint32_t now = rtc_clk_cal(RTC_CAL_32K_XTAL, CAL_CYCLES);
    if (now == 0) continue;
    int32_t diff = (int32_t)now - (int32_t)prev;
    if (diff < 0) diff = -diff;
    if (diff <= 32) break;
    prev = now;
  }

  // Select the crystal as the RTC slow clock
  rtc_clk_slow_src_set(SOC_RTC_SLOW_CLK_SRC_XTAL32K);
  if (rtc_clk_slow_src_get() != SOC_RTC_SLOW_CLK_SRC_XTAL32K) {
    rtc_clk_32k_enable(false);
    return false;
  }

  // Calibrate the selected clock and store the result
  uint32_t calSlow = rtc_clk_cal(RTC_CAL_RTC_MUX, CAL_CYCLES);
  if (calSlow == 0) {
    rtc_clk_slow_src_set(SOC_RTC_SLOW_CLK_SRC_RC_SLOW);
    rtc_clk_32k_enable(false);
    return false;
  }
  esp_clk_slowclk_cal_set(calSlow);
  return true;
}

static void ledBlink(uint8_t times) {
  for (uint8_t i = 0; i < times; ++i) {
    digitalWrite(LED_PIN, LED_ON_LEVEL);
    delay(80);
    digitalWrite(LED_PIN, LED_OFF_LEVEL);
    delay(120);
  }
}

void setup() {
  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();

  // Cold boot or reset: start the cycle counter over.
  // Only timer wakes continue the previous count.
  if (cause != ESP_SLEEP_WAKEUP_TIMER) {
    wakeCount = 0;
  }

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LED_OFF_LEVEL);

  bool ok = enableExternal32k();

  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("=== ESP32-C3 deep sleep with external 32k crystal ===");

  if (cause == ESP_SLEEP_WAKEUP_TIMER) {
    wakeCount++;
    Serial.printf("wake #%lu / %lu\n",
                  (unsigned long)wakeCount,
                  (unsigned long)SLEEP_WAKE_CYCLES);
  } else {
    Serial.println("cold boot");
  }

  Serial.printf("32k enable=%d src=%d freq=%lu Hz\n",
                (int)ok,
                (int)rtc_clk_slow_src_get(),
                (unsigned long)rtc_clk_slow_freq_get_hz());

  if (!ok) {
    Serial.println("32k XTAL failed - halting");
    while (true) {
      ledBlink(1);
      delay(900);
    }
  }

  // Visual confirmation that the board woke up
  ledBlink(3);

  // Stop after the requested number of sleep/wake cycles
  if (wakeCount >= SLEEP_WAKE_CYCLES) {
    Serial.printf("done after %lu sleep/wake cycles\n",
                  (unsigned long)wakeCount);
    testDone = true;
    return;
  }

  Serial.printf("sleeping %lu s...\n", (unsigned long)SLEEP_SECONDS);
  delay(100);

  digitalWrite(LED_PIN, LED_OFF_LEVEL);

  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_SECONDS * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {
  if (testDone) {
    // Finished heartbeat: one short blink every 2 seconds
    digitalWrite(LED_PIN, LED_ON_LEVEL);
    delay(100);
    digitalWrite(LED_PIN, LED_OFF_LEVEL);
    delay(1900);
  } else {
    delay(1000);
  }
}