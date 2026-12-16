#pragma once

// The standard Device Information Service (0x180A): manufacturer, model,
// hardware and firmware revision, readable without pairing and not advertised.
//
// Apple's accessory design guidelines require it, and iPadOS reads it from the
// BLE-MIDI peripherals it reconnects at power-on by itself (a CME WIDI): its
// BTLEServer reads model and firmware revision, then hands the link to the MIDI
// driver. The footswitch, bonded and encrypted but without the service, was
// left "Not Connected" after a power-on until someone tapped it.
namespace deviceinfo {

// Adds the service to the GATT server, with model as the model number. Call
// after NimBLEDevice::init() and before MIDI.begin(): advertising starts the
// GATT server, and a service added after that resets the GATT table.
void begin(const char *model);

}  // namespace deviceinfo
