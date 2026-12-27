#include "screen.h"
#include <cassert>

const Picture kSmile{Picture::Smile, 0}, kKeep{Picture::Letter, 'K'}, kThree{Picture::Number, 3};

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

void flashes() {
  Screen screen;
  assert(screen.at(0, 3) == kThree);

  screen.flash(kSmile, 1000, 900);
  assert(screen.at(1000, 3) == kSmile && screen.at(1899, 3) == kSmile);
  assert(screen.at(1900, 3) == kThree);

  // The next one takes the place of the one that is still up.
  screen.flash(kSmile, 3000, 900);
  screen.flash(kKeep, 3100, 500);
  assert(screen.at(3100, 3) == kKeep && screen.at(3599, 3) == kKeep);
  assert(screen.at(3600, 3) == kThree);
}

int main() {
  countdown();
  flashes();
}
