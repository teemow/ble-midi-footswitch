#include "starts.h"

#include <Preferences.h>
#include <esp32/rom/rtc.h>
#include <esp_system.h>
#include <hal/efuse_hal.h>

namespace starts {
namespace {

const char kNamespace[] = "starts";
constexpr int kReasons = ESP_RST_SDIO + 1;
constexpr int kRawCodes = RTCWDT_RTC_RESET + 1;

const char *reasonName(int reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_SW: return "software (OTA, restart)";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default: return "other";
  }
}

// The names the chip's ROM prints on the serial line.
const char *rawName(int raw) {
  switch (raw) {
    case POWERON_RESET: return "POWERON_RESET";
    case SW_RESET: return "SW_RESET";
    case OWDT_RESET: return "OWDT_RESET";
    case DEEPSLEEP_RESET: return "DEEPSLEEP_RESET";
    case SDIO_RESET: return "SDIO_RESET";
    case TG0WDT_SYS_RESET: return "TG0WDT_SYS_RESET";
    case TG1WDT_SYS_RESET: return "TG1WDT_SYS_RESET";
    case RTCWDT_SYS_RESET: return "RTCWDT_SYS_RESET";
    case INTRUSION_RESET: return "INTRUSION_RESET";
    case TGWDT_CPU_RESET: return "TGWDT_CPU_RESET";
    case SW_CPU_RESET: return "SW_CPU_RESET";
    case RTCWDT_CPU_RESET: return "RTCWDT_CPU_RESET";
    case EXT_CPU_RESET: return "EXT_CPU_RESET";
    case RTCWDT_BROWN_OUT_RESET: return "RTCWDT_BROWN_OUT_RESET";
    case RTCWDT_RTC_RESET: return "RTCWDT_RTC_RESET";
    default: return "?";
  }
}

String key(int reason, int raw) { return String(reason) + "-" + String(raw); }

String describe(int reason, int raw) {
  return String(reasonName(reason)) + " (" + String(reason) + "), raw " +
         rawName(raw) + " (" + String(raw) + ")";
}

}  // namespace

void count() {
  const String k = key(esp_reset_reason(), rtc_get_reset_reason(0));
  Preferences prefs;
  prefs.begin(kNamespace);
  prefs.putUInt(k.c_str(), prefs.getUInt(k.c_str()) + 1);
  prefs.end();
}

String report() {
  const int appCpu = rtc_get_reset_reason(1);
  const uint32_t chip = efuse_hal_chip_revision();
  String out = "reset: " + describe(esp_reset_reason(), rtc_get_reset_reason(0)) +
               ", core 1 " + rawName(appCpu) + " (" + String(appCpu) + ")\n" +
               "chip revision: v" + String(chip / 100) + "." + String(chip % 100) +
               "\nstarts:\n";
  Preferences prefs;
  prefs.begin(kNamespace, true);
  for (int reason = 0; reason < kReasons; reason++) {
    for (int raw = 0; raw < kRawCodes; raw++) {
      const uint32_t n = prefs.getUInt(key(reason, raw).c_str());
      if (n > 0) out += "  " + String(n) + " x " + describe(reason, raw) + "\n";
    }
  }
  prefs.end();
  return out;
}

}  // namespace starts
