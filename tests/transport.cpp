#include "transport.h"
#include <cassert>
#include <initializer_list>
#include <vector>

struct Recorder {
  std::vector<int> channels;
  int cc;
  void sendControlChange(int number, int value, int channel) {
    assert(value == 127 && (channels.empty() || number == cc));
    channels.push_back(channel);
    cc = number;
  }
};

// A press sends its CC once on each of its channels.
void presses() {
  const int expected[6] = {85, 86, 60, 61, 62, 63};
  for (int sw = 0; sw < 6; ++sw) {
    Recorder out;
    transport::press(out, sw);
    assert(out.cc == expected[sw]);
    assert(out.channels == (sw < 2 ? std::vector<int>{14} : std::vector<int>{1, 14, 16}));
  }
}

// Every message is distinct and none is a defined controller roadie or a
// plugin could already listen to (1 modulation, 11 expression, 64 sustain).
void distinct() {
  int seen[128] = {};
  for (int sw = 0; sw < 6; ++sw) ++seen[transport::controller(sw)];
  ++seen[transport::kKeep];
  for (int cc = 0; cc < 128; ++cc) assert(seen[cc] <= 1);
  assert(!seen[1] && !seen[11] && !seen[64]);
  for (int cc : {transport::kNext, transport::kPrevious, transport::kKeep}) {
    assert((cc >= 85 && cc <= 87) || cc == 89 || cc == 90);
  }
}

// A hold fires once, only at the threshold, and never without a press.
void holds() {
  transport::Hold hold;
  assert(!hold.due(true, 5000));

  hold.press(1000);
  assert(!hold.due(true, 1799) && hold.due(true, 1800));
  assert(!hold.due(true, 9000));

  // A short press: released before the threshold, nothing fires later.
  hold.press(2000);
  assert(!hold.due(false, 2100));
  assert(!hold.due(true, 2000 + transport::kHoldMs));

  // millis() wraps after about 49 days.
  hold.press(0xffffff00u);
  assert(!hold.due(true, 0x10u));
  assert(hold.due(true, static_cast<uint32_t>(0xffffff00u + transport::kHoldMs)));

  Recorder out;
  transport::keep(out);
  assert(out.cc == 87 && out.channels == std::vector<int>{14});
}

int main() {
  presses();
  distinct();
  holds();
}
