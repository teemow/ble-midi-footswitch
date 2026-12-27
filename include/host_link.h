#pragma once

#include <atomic>

// Whether what the pedal sends arrives: its host has subscribed to its MIDI and
// the link is encrypted, in either order. NimBLE drops everything before that.
// There is one link: the pedal advertises only while it has none.
class HostLink {
 public:
  void encrypted(bool on) { encrypted_ = on; }
  void subscribed(bool on) { subscribed_ = on; }
  void disconnected() { encrypted_ = subscribed_ = false; }
  bool listens() const { return encrypted_ && subscribed_; }

 private:
  std::atomic<bool> encrypted_{false};
  std::atomic<bool> subscribed_{false};
};
