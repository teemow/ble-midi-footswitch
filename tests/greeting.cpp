#include "greeting.h"
#include <cassert>

// Whole, from any start, also while millis() wraps.
void whole(uint32_t start) {
  Greeting greeting;
  assert(!greeting.running(start));
  greeting.start(start);
  for (uint32_t t = 0; t < 3600; t++) {
    const uint32_t now = start + t;
    assert(greeting.running(now));
    const Picture picture = greeting.picture(now);
    if (t < 600) {
      assert(greeting.led(now) == int(t / 100) && picture == (Picture{Picture::Letter, ' '}));
      continue;
    }
    assert(greeting.led(now) >= Greeting::kLeds);
    assert(picture.kind == (t < 1600 ? Picture::Smile : t < 2600 ? Picture::Wink : Picture::Heart));
  }
  assert(!greeting.running(start + 3600) && !greeting.running(start + 100000));
}

void endedByAPress() {
  Greeting greeting;
  greeting.start(1000);
  assert(greeting.running(1700));
  greeting.end();
  assert(!greeting.running(1700) && !greeting.running(1701));
}

int main() {
  whole(0);
  whole(1000);
  whole(0xfffffc00u);
  endedByAPress();
}
