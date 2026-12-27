#pragma once

#include "screen.h"

// Hello, when the pedal is switched on: its LEDs one after the other, then a
// smile, a wink and a heart. Nothing waits for it, and a press ends it.
class Greeting {
 public:
  void start(uint32_t now) {
    since_ = now;
    running_.start(now, kLeds * kLedMs + 3 * kFaceMs);
  }
  void end() { running_ = Countdown(); }
  bool running(uint32_t now) { return running_.running(now); }

  // While it runs: the LED that is lit, none from kLeds on, and the picture.
  int led(uint32_t now) const { return (now - since_) / kLedMs; }
  Picture picture(uint32_t now) const {
    if (led(now) < kLeds) return {Picture::Letter, ' '};
    switch ((now - since_ - kLeds * kLedMs) / kFaceMs) {
      case 0: return {Picture::Smile, 0};
      case 1: return {Picture::Wink, 0};
      default: return {Picture::Heart, 0};
    }
  }

  static constexpr int kLeds = 6;

 private:
  static constexpr uint32_t kLedMs = 100;
  static constexpr uint32_t kFaceMs = 1000;
  uint32_t since_ = 0;
  Countdown running_;
};
