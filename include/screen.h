#pragma once

#include <stdint.h>

#include "countdown.h"

// What the 8x8 matrix shows.
struct Picture {
  enum Kind : uint8_t { Number, Letter, Smile, Wink, Heart, Frown };
  Kind kind;
  uint8_t value;  // Number: 1 to 99, 0 is the dash. Letter: the character.

  bool operator==(const Picture &other) const {
    return kind == other.kind && value == other.value;
  }
};

// Picks the picture: a frown for as long as no host listens, else the
// number of the song that is on, with others for a while in its place.
class Screen {
 public:
  void flash(Picture picture, uint32_t now, uint32_t ms) {
    flash_ = picture;
    flashing_.start(now, ms);
  }
  Picture at(uint32_t now, bool connected, uint8_t number) {
    if (!connected) return {Picture::Frown, 0};
    return flashing_.running(now) ? flash_ : Picture{Picture::Number, number};
  }

 private:
  Picture flash_{};
  Countdown flashing_;
};
