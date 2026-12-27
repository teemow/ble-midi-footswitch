#pragma once

#include <stdint.h>

// Runs for a while after start(), so that nothing has to wait for it. Times are
// millis(), 32 bits on the ESP32, so they wrap.
class Countdown {
 public:
  void start(uint32_t now, uint32_t ms) {
    since_ = now;
    ms_ = ms;
  }
  bool running(uint32_t now) {
    if (now - since_ >= ms_) ms_ = 0;
    return ms_ != 0;
  }

 private:
  uint32_t since_ = 0;
  uint32_t ms_ = 0;
};
