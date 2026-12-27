# ble-midi-footswitch

An ESP32 (Wemos Lolin32) based BLE-MIDI footswitch controller (codename "three").

It is becoming a **standalone scene player**: scenes for songs are authored on a
laptop with [mcp-midi-controller](https://github.com/teemow/mcp-midi-controller)
and pushed into the device, which then replays them live (no laptop in the loop)
to the rig over BLE-MIDI and to a mixer over WiFi/OSC. See
[`docs/roadmap.md`](docs/roadmap.md) for the plan.

## AUM transport

SW2–SW5 send one CC each (60–63, value 127) on channel 14 by default.
Only these four switches change. Scene events and incoming triggers retain
their saved channels.

### Switch messages

Every message is a CC, value 127, on the transport channel (14, or 1 in
legacy mode), sent once on press. Nothing is sent on release.

| Switch | Press | Held 800 ms |
|---|---|---|
| SW0 upper red | replays the next stored scene; with an empty store, CC 85 (next) | — |
| SW1 lower red | replays the previous stored scene; with an empty store, CC 86 (previous) | — |
| SW2 | CC 60 | — |
| SW3 | CC 61 | CC 87 (keep), once, after the press's CC 61; the matrix shows `K` |
| SW4 | CC 62 | — |
| SW5 | CC 63 | — |

- **Transport stays as it was.** A hold never delays, repeats or releases
  CC 60–63, so a host that maps them sees no change.
- **Keep is a hold of SW3**, because its press sends Stop/Rewind, which only
  rewinds a stopped transport. SW4's Toggle Play would start playback.
  A hold also guards keep against a stray tap.
- **85, 86 and 87 are undefined in MIDI 1.0** and mapped by nothing on
  channel 14 in a roadie session with `threefoot: true`. Keep them out of
  AUM's MIDI Control.
- **A recording host** (roadie's Play Along) runs with an empty scene store
  and maps CC 85 to the next section, CC 86 to the previous, CC 60 to redo,
  CC 63 to record or stop and CC 87 to keep. It ignores CC 61 and CC 62.

**Deploy [roadie #866](https://github.com/teemow/roadie/pull/866) first.**
Reload generated ThreeFoot songs to refresh their transport mappings, then
update the pedal from the iOS bonding branch with provisioning in place.
Earlier roadie projects can map channel 14 to plugin parameters. Keep the
pedal disconnected during the transition.

**For a hand-built project mapped to channel 1**, hold SW1 (lower red) from
the wink through the heart during startup. Release it when the matrix shows
`L`. A dot at the top left of each scene digit or dash marks channel 1.
The startup press is consumed. Every reset, including an OTA update,
watchdog restart or brownout, defaults to channel 14 unless SW1 is held
again. Normal startup shows `14`. The serial monitor and HTTP status page
also show the channel. The pedal sends on one channel at a time.

To migrate a personal project, save a copy in AUM and change only the
ThreeFoot transport mappings to channel 14. Keep each CC and action, check
for conflicting parameter mappings, and verify each switch with playback
stopped before using the copy live. roadie leaves personal projects alone.

## Build (PlatformIO)

```bash
pio run -e lolin32 -t upload        # USB build + flash
pio device monitor -e lolin32       # serial monitor (115200)
pio run -e ota -t upload            # OTA flash (device on WiFi, three.local)
```

Toolchain is pinned in `platformio.ini` (`espressif32@6.9.0`, Arduino core
2.0.x). `BLE-MIDI` and `NimBLE-Arduino` 1.4.3 are vendored in `lib/` — see
`lib/README.md` for the (NimBLE 1.x vs 2.x) reason. Do not bump the platform to
the core-3.x line without migrating BLE-MIDI to the NimBLE 2.x API.

## WiFi / OTA

- After its greeting the device joins a known WiFi network in the background;
  the switches don't wait for it. Where there is none it gives up and runs
  **BLE-only** until it is switched on again, and so it does when the network
  goes away later.
- To set/change WiFi: **hold SW0 (bank-up) while powering on** to open the
  captive portal (AP `THREE`), then pick your network.
- OTA is `ArduinoOTA`, advertised as `three.local`, password-protected.
- The captive-portal and OTA passwords and the known WiFi networks are kept
  out of this repo and out of files: the build reads them from environment
  variables (`THREEFOOT_OTA_PASSWORD`, `THREEFOOT_AP_PASSWORD`,
  `THREEFOOT_WIFI_NETWORKS`; see `scripts/secrets_from_env.py`). Set them for
  the one command, for example from a password manager. An upload without
  them is refused.
- For an upload over WiFi the pedal fetches the image from your computer, on
  TCP port 3233: a firewall there has to let it in.

## Starts

`GET /ble` on the pedal's address names why it started, and counts all its
starts by reason, kept over power-offs and updates. `esp_reset_reason()` alone
can't tell a slow start from a hang while playing; the raw code of core 0 can:

| Reason | Raw code | What happened |
|---|---|---|
| 1 | 1 `POWERON_RESET` | switched on, the first try worked |
| 7 | 16 `RTCWDT_RTC_RESET` | switched on, but a try hung before the firmware ran; the watchdog that guards the start reset the chip and the next try worked |
| 7 | 9 `RTCWDT_SYS_RESET` | it hung on the way into a restart or while handling a crash |
| 5, 6 | 12 `SW_CPU_RESET` | the running program hung with its interrupts off, or in Bluetooth or WiFi |
| 4 | 12 `SW_CPU_RESET` | the running program crashed |
| 3 | 12 `SW_CPU_RESET` | a restart it asked for, as after an update |
| 9 | any | the supply voltage fell too low |

Core 0 starts core 1, so core 1 mostly says 14 `EXT_CPU_RESET`.

No watchdog guards the loop that reads the switches and draws. A hang there
restarts nothing: the pedal stays frozen until it is switched off, and the start
after it counts as a normal one.

On chip revisions before v3.0 a first try can hang because the chip reads its
flash before that is ready
([erratum](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32/03-errata-description/esp32/reset-watchdog-reset-due-to-flash-startup-time.html));
`GET /ble` names the revision. No update changes that: the chip's ROM does it,
before anything from the flash runs. The ROM's own watchdog ends such a try
after about a second. A try that takes nine got as far as the bootloader, which
only a USB flash replaces; an update over the network writes the app alone.

Don't hold SW2 while switching on: its pin then starts the chip's serial
loader, and the pedal stays dark until it is switched off and on again.

Material:

 * Aluminium box (1590DD)
 * Wemos Lolin32
 * Wemos LED Matrix 8x8
 * Wemos prototype shield
 * USB-B socket to micro USB
 * 2 MIDI sockets (5 pin)
 * 6 10mm LEDs
 * 6 10mm LED sockets
 * 6 momentary footswitches

## Photos

![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/raw_case.jpg?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/raw_case_with_holes.jpg?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/raw_case_with_holes_back.jpg?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/testing_ble_with_a_switch.mp4?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/painted_case.jpg?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/fully_assembled.jpg?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/fully_assembled_back.jpg?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/testing_leds.mp4?raw=true)
![](https://github.com/teemow/ble-midi-footswitch/blob/main/docs/photos/testing_the_matrix.mp4?raw=true)

