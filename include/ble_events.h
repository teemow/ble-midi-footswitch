#pragma once

#include <Arduino.h>

// The footswitch's recent BLE link events (connects, disconnect reasons,
// encryption results, repeat pairing, subscriptions) and what the host read,
// with their time since boot, kept in RAM. GET /ble prints them with the bonds
// NVS holds, so a power-on shows whether a central tried to reconnect and why a
// link failed, without a serial cable. iPadOS reads the maker and the model
// within about a second of connecting. Whether a host uses the pedal for MIDI
// can't be seen here, also with the link connected and encrypted: only the
// host's own MIDI devices show it.
namespace bleevents {

// Starts recording. Call once, after NimBLE is up (MIDI.begin()).
void begin();

// True while what the pedal sends arrives (host_link.h).
bool hostListens();

// The report: uptime, starts, bonds, then the events, oldest first.
String report();

}  // namespace bleevents
