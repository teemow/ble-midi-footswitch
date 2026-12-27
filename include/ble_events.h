#pragma once

#include <Arduino.h>

// The footswitch's recent BLE link events (connects, disconnect reasons,
// encryption results, repeat pairing, subscriptions), with their time since
// boot, kept in RAM. GET /ble prints them with the bonds NVS holds, so a power-on
// shows whether a central tried to reconnect and why a link failed, without a
// serial cable.
namespace bleevents {

// Starts recording. Call once, after NimBLE is up (MIDI.begin()).
void begin();

// True while what the pedal sends arrives: a host has subscribed to its MIDI and
// the link is encrypted. NimBLE drops everything before that.
bool hostListens();

// The report: uptime, starts, bonds, then the events, oldest first.
String report();

}  // namespace bleevents
