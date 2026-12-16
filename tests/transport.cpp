#include "transport.h"
#include <cassert>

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

int main() {
  for (int legacy = 0; legacy <= 1; ++legacy) {
    Recorder out;
    for (int sw = 0; sw < 6; ++sw) {
      transport::press(out, sw, transport::channel(legacy));
      if (sw < 2) {
        assert(out.count == 0);
        continue;
      }
      assert(out.count == sw - 1);
      assert(out.status == (legacy ? 0xb0 : 0xbd));
      assert(out.cc == 58 + sw && out.value == 127);
    }
  }
}
