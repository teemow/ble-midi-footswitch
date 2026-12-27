#pragma once

#include <stdint.h>

#include "countdown.h"

// What the 8x8 matrix shows.
struct Picture {
  enum Kind : uint8_t { Number, Letter, Smile, Frown };
  Kind kind;
  uint8_t value;  // Number: 0 is the dash. Letter: the character.

  bool operator==(const Picture &other) const {
    return kind == other.kind && value == other.value;
  }
};

// Picks the picture: a number that stays, and others for a while on top of it.
class Screen {
 public:
  void flash(Picture picture, uint32_t now, uint32_t ms) {
    flash_ = picture;
    flashing_.start(now, ms);
  }
  Picture at(uint32_t now, uint8_t number) {
    return flashing_.running(now) ? flash_ : Picture{Picture::Number, number};
  }

 private:
  Picture flash_{};
  Countdown flashing_;
};
