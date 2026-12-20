#include "transport.h"
#include <cassert>
#include <initializer_list>

struct Recorder {
  int count = 0;
  int status, cc, value;
  void sendControlChange(int number, int v, int channel) {
    ++count;
    status = 0xb0 | (channel - 1);
    cc = number;
    value = v;
  }
};

// SW2-SW5 send CC 60-63 on press whatever the scene store holds.
void transportUnchanged() {
  for (int legacy = 0; legacy <= 1; ++legacy) {
    for (int stored = 0; stored <= 1; ++stored) {
      Recorder out;
      for (int sw = 2; sw < 6; ++sw) {
        assert(transport::press(out, sw, transport::channel(legacy), stored));
        assert(out.count == sw - 1);
        assert(out.status == (legacy ? 0xb0 : 0xbd));
        assert(out.cc == 58 + sw && out.value == 127);
      }
    }
  }
}

// With an empty store SW0 sends next and SW1 previous; with scenes stored
// they send nothing (the firmware replays a scene instead).
void navigation() {
  for (int legacy = 0; legacy <= 1; ++legacy) {
    Recorder out;
    assert(!transport::press(out, 0, transport::channel(legacy), true));
    assert(!transport::press(out, 1, transport::channel(legacy), true));
    assert(out.count == 0);

    assert(transport::press(out, 0, transport::channel(legacy), false));
    assert(out.count == 1 && out.cc == 85 && out.value == 127);
    assert(out.status == (legacy ? 0xb0 : 0xbd));
    assert(transport::press(out, 1, transport::channel(legacy), false));
    assert(out.count == 2 && out.cc == 86 && out.value == 127);
  }
  Recorder out;
  assert(!transport::press(out, 6, 14, false) && !transport::press(out, -1, 14, false));
  assert(out.count == 0);
}

// Every message is distinct and none is a defined controller roadie or a
// plugin could already listen to (1 modulation, 11 expression, 64 sustain).
void distinct() {
  int seen[128] = {};
  for (int sw = 0; sw < 6; ++sw) ++seen[transport::controller(sw, false)];
  ++seen[transport::kKeep];
  for (int cc = 0; cc < 128; ++cc) assert(seen[cc] <= 1);
  assert(!seen[1] && !seen[11] && !seen[64]);
  for (int cc : {transport::kNext, transport::kPrevious, transport::kKeep}) {
    assert((cc >= 85 && cc <= 87) || cc == 89 || cc == 90);
  }
}

// Keep fires once per hold, only at the threshold, and never without a press.
void keepHold() {
  transport::Hold hold;
  assert(!hold.due(true, 5000));

  hold.press(1000);
  assert(!hold.due(true, 1000 + transport::kHoldMs - 1));
  assert(hold.due(true, 1000 + transport::kHoldMs));
  assert(!hold.due(true, 1000 + 10 * transport::kHoldMs));

  // A short press: released before the threshold, nothing fires later.
  hold.press(2000);
  assert(!hold.due(false, 2100));
  assert(!hold.due(true, 2000 + transport::kHoldMs));

  // millis() wraps after about 49 days.
  hold.press(0xffffff00u);
  assert(!hold.due(true, 0x10u));
  assert(hold.due(true, static_cast<uint32_t>(0xffffff00u + transport::kHoldMs)));

  Recorder out;
  transport::keep(out, transport::channel(false));
  assert(out.count == 1 && out.status == 0xbd && out.cc == 87 && out.value == 127);
  transport::keep(out, transport::channel(true));
  assert(out.count == 2 && out.status == 0xb0 && out.cc == 87);
}

int main() {
  transportUnchanged();
  navigation();
  distinct();
  keepHold();
}
