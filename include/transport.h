#pragma once

#include <stdint.h>

// Every message here is a CC with value 127, sent on press; nothing is sent on
// release (AUM latches 127 and 0). The README lists them with their channels.
namespace transport {
// MIDI 1.0 undefined controllers.
constexpr int kNext = 85;
constexpr int kPrevious = 86;
constexpr int kKeep = 87;

// Next, previous and keep are roadie's alone.
constexpr int kRoadieChannel = 14;
// An AUM project hears the transport, CC 60 to 63, on one of these.
constexpr int kTransportChannels[] = {1, kRoadieChannel, 16};

// Keep is a long press of SW3 (CC 61, Stop/Rewind). Its press side still
// sends CC 61, which on a stopped transport only rewinds. SW4's CC 62 would
// start playback.
constexpr int kKeepSwitch = 3;
constexpr uint32_t kHoldMs = 800;

// The CC a press of SW0 to SW5 sends.
constexpr int controller(int sw) {
  return sw == 0 ? kNext : sw == 1 ? kPrevious : 58 + sw;
}

template<class Midi>
void press(Midi &midi, int sw) {
  if (sw < 2) {
    midi.sendControlChange(controller(sw), 127, kRoadieChannel);
    return;
  }
  for (int channel : kTransportChannels) midi.sendControlChange(controller(sw), 127, channel);
}

template<class Midi>
void keep(Midi &midi) {
  midi.sendControlChange(kKeep, 127, kRoadieChannel);
}

// Hold fires once per press of a switch held for kHoldMs. It never touches
// the press's own message, which the caller sends on press. Times are
// millis(), 32 bits on the ESP32, so they wrap.
class Hold {
 public:
  void press(uint32_t now) {
    armed_ = true;
    since_ = now;
  }
  // Polled with the switch's debounced state; true once, at the threshold.
  bool due(bool down, uint32_t now) {
    if (!down) armed_ = false;
    if (!armed_ || now - since_ < kHoldMs) return false;
    armed_ = false;
    return true;
  }

 private:
  bool armed_ = false;
  uint32_t since_ = 0;
};
}  // namespace transport
