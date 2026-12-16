#pragma once

// During the startup greeting, SW1 selects legacy AUM sessions for this
// power cycle. Never broadcast both channels. A spare CC may control a plugin.
namespace transport {
constexpr unsigned char channel(bool legacy) { return legacy ? 1 : 14; }
constexpr int controller(int sw) { return sw >= 2 && sw <= 5 ? 58 + sw : -1; }

template<class Midi>
void press(Midi &midi, int sw, unsigned char ch) {
  const int cc = controller(sw);
  if (cc >= 0) midi.sendControlChange(cc, 127, ch);
}
}
