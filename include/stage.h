#pragma once

#include <stddef.h>
#include <stdint.h>

#include <bitset>

#include "countdown.h"

// The set the pedal holds, the place it is at, and the messages that bring both
// (README, "The set over MIDI").
//
// Times are in ms since the pedal was switched on, in 64 bits: millis() starts
// over after 49 days, and a song from then would look new.
namespace stage {

constexpr uint8_t kMaxSongs = 99;
constexpr uint8_t kNone = 0x7F;  // the place while no song of the set is on

// AUM drops a Program Change that comes while it still loads a song.
constexpr uint32_t kLoadingMs = 15000;

struct Song {
  uint8_t channel;  // of its Program Change, 0 to 15
  uint8_t program;  // 0 to 127
  uint8_t number;   // 1 to 99, for the display
};

// Bytes only and the songs last, so NVS keeps the first size() bytes as they are.
struct Set {
  uint8_t idHigh;
  uint8_t idLow;
  uint8_t count;
  Song songs[kMaxSongs];

  size_t size() const { return offsetof(Set, songs) + count * sizeof(Song); }
};

enum Why : uint8_t { Asked = 0, ByFoot = 1, SetTaken = 2, SetRefused = 3, Told = 4, Nothing = 0xFF };

constexpr size_t kStateSize = 14;
using State = uint8_t[kStateSize];

// How long ago the foot opened a song, in the state's two times 7 bits.
constexpr uint16_t kNotYet = 0x3FFF;
constexpr uint16_t kMaxSeconds = kNotYet - 1;

class Stage {
 public:
  // What NVS kept: the first size bytes of a Set, and the place.
  void restore(const Set &set, size_t size, uint8_t place) {
    if (size < offsetof(Set, songs) || set.count > kMaxSongs || size != set.size()) return;
    set_ = set;
    goTo(place);
  }

  const Set &set() const { return set_; }
  uint8_t place() const { return place_; }

  // The number of the song that is on, 0 for none.
  uint8_t number() const { return place_ == kNone ? 0 : set_.songs[place_].number; }

  // One song on (1) or back (-1). Returns the song to open, or nullptr where
  // there is nothing: at the ends of the set, with no song on, while AUM still
  // loads the last one, and while no host is connected.
  const Song *step(int by, bool connected, uint64_t now) {
    const int to = place_ + by;
    if (!connected || place_ == kNone || to < 0 || to >= set_.count || loading_.running(now)) {
      return nullptr;
    }
    place_ = to;
    loading_.start(now, kLoadingMs);
    hasStepped_ = true;
    steppedAt_ = now;
    return &set_.songs[to];
  }

  // Takes a message from F0 to F7. Returns why it wants state() for an answer,
  // or Nothing.
  Why receive(const uint8_t *message, size_t size, uint64_t now) {
    if (size < 6 || message[0] != 0xF0 || message[1] != 0x7D || message[2] != 0x54 ||
        message[3] != 0x46 || message[size - 1] != 0xF7) {
      return Nothing;
    }
    const uint8_t *arg = message + 5;
    const size_t args = size - 6;
    switch (message[4]) {
      case 0x01:
        if (args == 3) begin(arg);
        return Nothing;
      case 0x02:
        if (args == 4) add(arg);
        return Nothing;
      case 0x03:
        return args == 1 && finish(arg[0]) ? SetTaken : SetRefused;
      case 0x04:
        return Asked;
      case 0x05:
        if (args != 2 || arg[1] > 1) return Nothing;
        goTo(arg[0]);
        if (arg[1] == 1) loading_.start(now, kLoadingMs);
        return Told;
      default:
        return Nothing;
    }
  }

  void state(Why why, uint64_t now, State &out) const {
    const uint16_t ago = secondsSinceStep(now);
    const State message = {0xF0, 0x7D, 0x54, 0x46, 0x41, 2, set_.idHigh, set_.idLow, set_.count,
                           place_, why, uint8_t(ago >> 7), uint8_t(ago & 0x7F), 0xF7};
    for (size_t i = 0; i < kStateSize; i++) out[i] = message[i];
  }

 private:
  void goTo(uint8_t place) { place_ = place < set_.count ? place : kNone; }

  uint16_t secondsSinceStep(uint64_t now) const {
    if (!hasStepped_) return kNotYet;
    const uint64_t seconds = (now - steppedAt_) / 1000;
    return seconds < kMaxSeconds ? seconds : kMaxSeconds;
  }

  void begin(const uint8_t *arg) {
    incoming_ = Set{};
    incoming_.idHigh = arg[0];
    incoming_.idLow = arg[1];
    incoming_.count = arg[2];
    came_.reset();
    check_ = 0;
    receiving_ = arg[2] <= kMaxSongs;
  }

  // A place that makes no sense doesn't count, so finish() refuses the set.
  void add(const uint8_t *arg) {
    if (!receiving_ || arg[0] >= incoming_.count || arg[1] > 15 || arg[3] < 1 || arg[3] > 99) {
      return;
    }
    incoming_.songs[arg[0]] = Song{arg[1], arg[2], arg[3]};
    came_.set(arg[0]);
    check_ ^= arg[0] ^ arg[1] ^ arg[2] ^ arg[3];
  }

  bool finish(uint8_t check) {
    const bool whole = receiving_ && came_.count() == incoming_.count && check == check_;
    receiving_ = false;
    if (!whole) return false;
    const bool same = incoming_.idHigh == set_.idHigh && incoming_.idLow == set_.idLow;
    set_ = incoming_;
    goTo(same ? place_ : kNone);
    return true;
  }

  Set set_{};
  uint8_t place_ = kNone;
  Countdown loading_;
  bool hasStepped_ = false;
  uint64_t steppedAt_ = 0;

  Set incoming_{};
  std::bitset<kMaxSongs> came_;
  uint8_t check_ = 0;
  bool receiving_ = false;
};

// Puts the pedal's messages together from the MIDI stream. The MIDI library's
// own parser takes the F0 after a message that was cut off, as by a lost
// connection, for the end of that one, and then never finds back.
class Reader {
 public:
  // True when byte ends a message; it stands until the next byte.
  bool add(uint8_t byte) {
    if (byte >= 0xF8) return false;  // real time, allowed inside a SysEx
    if (byte == 0xF0) {
      inside_ = true;
      size_ = 0;
    } else if ((byte >= 0x80 && byte != 0xF7) || size_ == sizeof(message_)) {
      inside_ = false;  // broken off, or longer than any of ours
    }
    if (!inside_) return false;
    message_[size_++] = byte;
    inside_ = byte != 0xF7;
    return !inside_;
  }
  const uint8_t *message() const { return message_; }
  size_t size() const { return size_; }

 private:
  uint8_t message_[kStateSize];
  size_t size_ = 0;
  bool inside_ = false;
};

}  // namespace stage
