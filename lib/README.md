This directory is a vendored, version-pinned copy of NimBLE-Arduino 1.4.3.

Why vendored: lathoub/BLE-MIDI 2.2's ESP32 NimBLE backend uses the NimBLE 1.x
API. PlatformIO cannot constrain BLE-MIDI's unversioned transitive NimBLE
dependency, so it would otherwise pull NimBLE 2.x alongside a pinned 1.4.x and
fail to link (duplicate symbols). A private lib here satisfies that dependency
and prevents the registry copy from being installed.

Source: https://github.com/h2zero/NimBLE-Arduino/tree/1.4.3
Do not bump to 2.x without migrating the BLE-MIDI backend to the NimBLE 2.x API.

`BLE-MIDI/` is lathoub/BLE-MIDI 2.2.0 with three local changes:

- `library.properties` depends on "MIDI Library" only (see `platformio.ini`).
- `src/hardware/BLEMIDI_ESP32_NimBLE.h`: the MIDI I/O characteristic needs an
  encrypted link for reads and writes (`READ_ENC`, `WRITE_ENC`). iOS/iPadOS 16+
  and macOS 13+ reconnect a BLE-MIDI peripheral at power-on only if it
  "supports pairing"; one whose characteristic answers without encryption stays
  "Not Connected" until someone taps it, even when it is bonded.
- `src/hardware/BLEMIDI_ESP32_NimBLE.h`: `write()` notifies its own buffer. Upstream
  puts it into the characteristic's value first, which is also where a message
  from the central waits to be read, in another task: sent and received at the
  same moment, one took the place of the other.
