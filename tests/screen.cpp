#include "screen.h"
#include <cassert>

const Picture kFrown{Picture::Frown, 0}, kDash{Picture::Number, 0}, kKeep{Picture::Letter, 'K'};
const Picture kThree{Picture::Number, 3}, kTwelve{Picture::Number, 12};

void countdown() {
  Countdown c;
  assert(!c.running(0) && !c.running(5000));

  c.start(1000, 250);
  assert(c.running(1000) && c.running(1249) && !c.running(1250));
  // Once over it stays over, also when millis() comes round again.
  assert(!c.running(1000));

  // Started again before it is over: the later end counts.
  c.start(2000, 250);
  c.start(2200, 250);
  assert(c.running(2449) && !c.running(2450));

  // millis() wraps after about 49 days.
  c.start(0xffffff00u, 0x200);
  assert(c.running(0xffffffffu) && c.running(0x80) && !c.running(0x100));
}

void lasting() {
  Screen screen;
  assert(screen.at(0, true, 3) == kThree && screen.at(0, true, 12) == kTwelve);
  assert(screen.at(0, true, 0) == kDash);

  // No host: the frown for as long as that is so, whatever song is on.
  for (uint32_t now = 0; now < 100000; now += 100) assert(screen.at(now, false, 3) == kFrown);
  assert(screen.at(100000, true, 3) == kThree);
}

void flashes() {
  Screen screen;
  screen.flash(kDash, 1000, 500);
  assert(screen.at(1000, true, 3) == kDash && screen.at(1499, true, 3) == kDash);
  assert(screen.at(1500, true, 3) == kThree);

  // Nothing covers the frown.
  screen.flash(kDash, 2000, 500);
  assert(screen.at(2100, false, 3) == kFrown && screen.at(2200, true, 3) == kDash);

  // The next one takes the place of the one that is still up.
  screen.flash(kDash, 3000, 500);
  screen.flash(kKeep, 3100, 500);
  assert(screen.at(3100, true, 3) == kKeep && screen.at(3599, true, 3) == kKeep);
  assert(screen.at(3600, true, 3) == kThree);
}

int main() {
  countdown();
  lasting();
  flashes();
}
