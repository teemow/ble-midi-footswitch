#include "button.h"
#include <cassert>

// Polls every millisecond from the first to before the last; how many presses
// that gives.
int hold(Button &button, bool pin, uint32_t from, uint32_t ms) {
  int presses = 0;
  for (uint32_t i = 0; i < ms; i++) presses += button.pressed(pin, from + i);
  return presses;
}

void twoQuickPresses() {
  Button button;
  assert(hold(button, true, 1000, 50) == 1 && button.down());
  assert(hold(button, false, 1050, 50) == 0 && !button.down());
  assert(hold(button, true, 1100, 50) == 1 && button.down());
}

// However long it is held, and at the threshold, not before.
void oneLongPress() {
  Button button;
  assert(hold(button, true, 1000, 31) == 0 && !button.down());
  assert(button.pressed(true, 1031) && button.down());
  assert(hold(button, true, 1032, 5000) == 0 && button.down());
}

// The contact flutters on the way down and on the way up: one press.
void bounces() {
  Button button;
  uint32_t now = 1000;
  int presses = 0;
  for (int i = 0; i < 10; i++, now += 3) presses += hold(button, i % 2 == 0, now, 3);
  assert(presses == 0 && !button.down());
  presses += hold(button, true, now, 100);
  now += 100;
  for (int i = 0; i < 10; i++, now += 3) presses += hold(button, i % 2 == 1, now, 3);
  assert(button.down());
  presses += hold(button, false, now, 100);
  assert(presses == 1 && !button.down());
}

// Held while switching on it counts as one press, unless it meant something else.
void heldAtTheStart() {
  Button button;
  assert(hold(button, true, 0, 1000) == 1);

  Button other;
  other.ignore();
  assert(hold(other, true, 0, 1000) == 0 && other.down());
  assert(hold(other, false, 1000, 50) == 0 && !other.down());
  assert(hold(other, true, 1050, 50) == 1);
}

// millis() wraps after about 49 days.
void wraps() {
  Button button;
  assert(hold(button, true, 0xfffffff0u, 31) == 0);
  assert(button.pressed(true, 0xfffffff0u + 31));
  assert(hold(button, false, 0xfffffff0u + 32, 50) == 0 && !button.down());
}

int main() {
  twoQuickPresses();
  oneLongPress();
  bounces();
  heldAtTheStart();
  wraps();
}
