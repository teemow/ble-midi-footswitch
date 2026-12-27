#pragma once

#include <stdint.h>

// A switch that bounces: its pin counts once it has been steady for longer than
// kSteadyMs. Times are millis(), 32 bits on the ESP32, so they wrap.
class Button {
 public:
  // Polled with the pin, down or not; true once per press.
  bool pressed(bool pin, uint32_t now) {
    if (pin != pin_) since_ = now;
    pin_ = pin;
    if (pin == down_ || now - since_ <= kSteadyMs) return false;
    down_ = pin;
    return down_;
  }
  bool down() const { return down_; }

  // Down already, so that this press doesn't count.
  void ignore() { pin_ = down_ = true; }

 private:
  static constexpr uint32_t kSteadyMs = 30;
  bool pin_ = false;
  bool down_ = false;
  uint32_t since_ = 0;
};
