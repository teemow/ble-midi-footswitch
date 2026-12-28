# ble-midi-footswitch

An ESP32 (Wemos Lolin32) based BLE-MIDI footswitch, the ThreeFoot (codename
"three"). On stage it takes AUM from song to song by itself:
stagebox, an app on the iPad, gives it the set once, the pedal keeps it, and a
held switch opens the next or the previous song. Nothing else has to run for
that, neither the app nor a server.

## Switches

A press sends its CC, value 127, on [its channels](#channels), at once and
always. Nothing is sent on release.

| Switch | Press | Held 0.8 s, once, after the press's own CC |
|---|---|---|
| SW0 upper red | CC 85 (next) | opens the next song of the set |
| SW1 lower red | CC 86 (previous) | opens the previous song |
| SW2 | CC 60 | — |
| SW3 | CC 61 | CC 87 (keep); the matrix shows `K` |
| SW4 | CC 62 | — |
| SW5 | CC 63 | — |

- **A song opens** by its Program Change, on its own channel, both from the
  set. When a hold counts, the number changes and the switch lights up: lift
  the foot.
- **A hold leads nowhere** at the ends of the set, before a first song is on,
  and for 15 s after a song change, by foot or by finger: AUM drops a Program
  Change while it loads. Nothing is sent then and the place stays.
- **Not connected,** nothing is sent, the place stays, and a press lights all
  LEDs.
- **Keep is a hold of SW3**, because its press sends Stop/Rewind, which only
  rewinds a stopped transport. SW4's Toggle Play would start playback.
  A hold also guards keep against a stray tap.
- **85, 86 and 87 are undefined in MIDI 1.0,** and a roadie session maps them
  to nothing. Keep them out of AUM's MIDI Control.
- **A recording host** (roadie's Play Along) maps CC 85 to the next section,
  CC 86 to the previous, CC 60 to redo, CC 63 to record or stop and CC 87 to
  keep. It ignores CC 61 and CC 62.

## Display

| Shows | Means |
|---|---|
| a number | the song that is on, all the time; from 10 on in two narrow digits |
| a dash | no song of the set is on: open one on the iPad. For half a second: a hold that leads nowhere |
| a sad face | no host is connected, for as long as that is so |
| a smile, for a second | a host has just connected |

Connected means that what the pedal sends arrives: the host has subscribed to
its MIDI over an encrypted link.

Switched on, the pedal says hello: its LEDs light up one after the other, then a
smile, a wink and a heart. Nothing waits for that, the switches work meanwhile,
and a press ends it. The sad face follows until the host is back, then the place
it had. It sends nothing by itself. The set and the place are kept over
power-offs and updates.

## The set over MIDI

SysEx messages to and from the pedal's Bluetooth MIDI port: `F0 7D 54 46`, a
command, its bytes, `F7`. All bytes in between are 7 bits, in hex here. Each
message fits a Bluetooth packet of the smallest size.

| To the pedal | |
|---|---|
| `01` id-high id-low count | A set begins: its id and how many places it has, up to 99. |
| `02` index channel program number | One place, counted from 0: the Program Change that opens its song (channel 0 to 15, program 0 to 127) and the number to show, 1 to 99. |
| `03` check | The set is complete. The check is the XOR of all bytes after the command in all `02` messages. |
| `04` | Asks for the state. |
| `05` index opened | The place is this one now; `7F`, or a place the set doesn't have: no song of the set is on. The pedal goes there and sends nothing to AUM. Opened is 1 when a finger has just opened the song on the iPad, and the pedal waits its 15 s; 0 when nothing loads. |

| From the pedal | |
|---|---|
| `41` version id-high id-low count place why ago-high ago-low | The state, after each `03`, `04` and `05` and after each song change by foot. The version is 2. The place is `7F` while no song is on. Why: 0 asked, 1 by foot, 2 set taken, 3 set refused, 4 told by the iPad. Ago: the whole seconds since the foot last opened a song, up to 16382, which also stands for all that is longer; 16383 (`7F 7F`) when it has opened none since the pedal was switched on. |

- A set counts only if every place came and the check fits. Else the pedal
  refuses it and keeps the one it has.
- A set with the id the pedal already has keeps the place; any other begins with
  no song on. So a set that was changed gets a new id, and the host then says
  with `05` where its song is now.
- Only a step of the foot counts for ago, not a `05`. So a host that was away
  can tell which came later, the foot or a finger on the iPad, and puts the
  other one right.
- A host sends the messages back to back, without pauses: Bluetooth's flow
  control holds it back while the pedal is busy. After `03` it waits for the
  answer; with 3, or with none within two seconds, it sends the set again from
  `01`.

## Channels

A project in AUM hears the pedal on one channel, and which one differs from
project to project. So CC 60 to 63 go out on channels 1, 14 and 16 with every
press, and every project hears the one it listens on, in a set or not. A project
that maps the same switch on two of these channels gets it twice.

CC 85, 86 and 87 are for roadie alone and go out on 14, the channel its songs
listen on: every song roadie writes keeps 14 for the pedal. A song written by a
roadie before release 37 may use it for its plugins' parameters: have roadie load
it once, which writes it anew, rather than connecting the pedal to its MIDI
Control by hand.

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

- Once started, the device joins a known WiFi network in the background; the
  switches don't wait for it. Where there is none it gives up and runs
  **BLE-only** until it is switched on again, and so it does when the network
  goes away later.
- To set/change WiFi: **hold SW0 (upper red) while powering on** to open the
  captive portal (AP `THREE`), then pick your network.
- On WiFi, `GET /` shows links, set and place, and `GET /ble` the
  recent link events, what the host read and [the starts](#starts).
  iPadOS reads the maker and the model within about a second of connecting.
  Whether the host uses the pedal for MIDI this page can't show, also with the
  link connected and encrypted: look at the host's own MIDI devices, in AUM at
  its MIDI routing.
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
| 7 | 16 `RTCWDT_RTC_RESET` | switched on, and the watchdog that guards the start reset the chip once before the firmware ran. On chip revision v0.0 this is the normal power-on |
| 7 | 9 `RTCWDT_SYS_RESET` | it hung on the way into a restart or while handling a crash |
| 5, 6 | 12 `SW_CPU_RESET` | the running program hung with its interrupts off, or in Bluetooth or WiFi |
| 4 | 12 `SW_CPU_RESET` | the running program crashed |
| 3 | 12 `SW_CPU_RESET` | a restart it asked for, as after an update |
| 9 | any | the supply voltage fell too low |

Core 0 starts core 1, so core 1 mostly says 14 `EXT_CPU_RESET`.

No watchdog guards the loop that reads the switches and draws. A hang there
restarts nothing: the pedal stays frozen until it is switched off, and the start
after it counts as a normal one.

A chip of revision v0.0 gets one watchdog reset when it is switched on and
starts normally after it
([erratum RES-3.1](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32/03-errata-description/esp32/reset-spurious-watchdog-reset.html)).
On revisions before v3.0 a first try can also hang because the chip reads its
flash before that is ready
([erratum RES-3.8](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32/03-errata-description/esp32/reset-watchdog-reset-due-to-flash-startup-time.html)).
`GET /ble` names the revision, but can't tell the two apart: the reset clears
the registers, and nothing of the firmware had run. No update changes either:
the chip's ROM does it, before anything from the flash runs. The ROM's own
watchdog ends such a try after about a second. A try that takes nine got as far
as the bootloader, which only a USB flash replaces; an update over the network
writes the app alone.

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

