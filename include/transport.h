#pragma once

#include <stdint.h>

// During startup SW1 selects legacy AUM sessions until the next reset.
// Never broadcast both channels. A spare CC may control a plugin.
//
// Every message is a CC with value 127 on the transport channel, sent once
// per press; nothing is sent on release (AUM latches 127 and 0). The README's
// switch table lists them.
namespace transport {
constexpr unsigned char channel(bool legacy) { return legacy ? 1 : 14; }

// MIDI 1.0 undefined controllers, mapped by nothing on channel 14.
constexpr int kNext = 85;
constexpr int kPrevious = 86;
constexpr int kKeep = 87;

// Keep is a long press of SW3 (CC 61, Stop/Rewind). Its press side still
// sends CC 61, which on a stopped transport only rewinds. SW4's CC 62 would
// start playback.
constexpr int kKeepSwitch = 3;
constexpr uint32_t kHoldMs = 800;

// The CC a press sends, or -1 for none. SW0 and SW1 replay stored scenes
// and send their own CC only when the store is empty.
constexpr int controller(int sw, bool scenesStored) {
  return sw >= 2 && sw <= 5 ? 58 + sw
         : scenesStored     ? -1
         : sw == 0          ? kNext
         : sw == 1          ? kPrevious
                            : -1;
}

template<class Midi>
bool press(Midi &midi, int sw, unsigned char ch, bool scenesStored) {
  const int cc = controller(sw, scenesStored);
  if (cc >= 0) midi.sendControlChange(cc, 127, ch);
  return cc >= 0;
}

template<class Midi>
void keep(Midi &midi, unsigned char ch) {
  midi.sendControlChange(kKeep, 127, ch);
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
