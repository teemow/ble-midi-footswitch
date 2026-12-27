#include <Arduino.h>

// WiFi + OTA. WiFi is best-effort: we try the known networks with a short
// timeout, then any captive-portal credential, and only open the portal when SW0
// (upper red) is held at boot. OTA + mDNS come up only when connected.
//
// The footswitch travels between fixed places. WiFiMulti scans on boot and joins
// the strongest reachable known AP, so the same firmware works at every one with
// no reconfiguration. Credentials come from the environment at build time
// (scripts/secrets_from_env.py), never from a file.
#include <WiFi.h>
#include <WiFiMulti.h>
#include <atomic>
#include <esp_timer.h>
#include <mutex>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <Preferences.h>

// bluetooth midi
#include <BLEMIDI_Transport.h>
#include <hardware/BLEMIDI_ESP32_NimBLE.h>

#include "button.h"
#include "digits.h"
#include "greeting.h"
#include "screen.h"
#include "stage.h"
#include "transport.h"

// Recent BLE link events for GET /ble (see include/ble_events.h).
#include "ble_events.h"

// Why the pedal started, for GET /ble too.
#include "starts.h"

// Device Information Service: iPadOS reconnects a peripheral with it.
#include "device_info.h"

// LED pins (red, red, green, green, blue, blue). GPIO12 must be low when the
// chip starts, or the flash gets 1.8 V; its LED to ground keeps it there.
const int led_pins[6] = {26, 25, 14, 27, 13, 12};

// Button pins. SW2 (GPIO0) held while switching on starts the chip's serial
// loader instead of the firmware, so SW0 opens the WiFi portal.
const int btn_pins[6] = {16, 17, 0, 4, 15, 2};

// The name the footswitch advertises, and its model number.
static const char BLE_NAME[] = "ThreeFoot";

// Connect to first server found
BLEMIDI_CREATE_INSTANCE(BLE_NAME, MIDI);

#ifndef LED_BUILTIN
#define LED_BUILTIN 5 //modify for match with your board
#endif

// --- WiFi / OTA configuration ---------------------------------------------
// Passwords are kept out of this public repo: scripts/secrets_from_env.py
// defines them from THREEFOOT_* environment variables at build time. The
// placeholders below only keep a build without them compiling; that build is
// never uploaded.
#ifndef OTA_PASSWORD
#define OTA_PASSWORD "changeme-ota"   // OTA upload auth (THREEFOOT_OTA_PASSWORD)
#endif
#ifndef AP_PASSWORD
#define AP_PASSWORD "changeme-ap"     // captive portal passphrase (THREEFOOT_AP_PASSWORD)
#endif

static const char *OTA_HOSTNAME = "three";      // -> three.local for espota
static const char *AP_SSID = "THREE";            // captive portal SSID
static const unsigned long WIFI_CONNECT_TIMEOUT_MS = 8000;

// Known networks the footswitch should roam between.
// Defined at build time from THREEFOOT_WIFI_NETWORKS as a WIFI_NET(ssid, pass)
// X-macro, so real SSIDs/passwords stay out of this public repo. Empty without
// it: the device then relies on a captive-portal credential / the portal itself.
struct WifiNetwork { const char *ssid; const char *pass; };
static const WifiNetwork kWifiNetworks[] = {
#ifdef WIFI_NETWORKS
#define WIFI_NET(ssid, pass) {ssid, pass},
  WIFI_NETWORKS
#undef WIFI_NET
#endif
};
static const size_t kWifiNetworkCount =
    sizeof(kWifiNetworks) / sizeof(kWifiNetworks[0]);

// Scans on boot and connects to the strongest reachable network from the list
// above. Lets one firmware roam between locations without reconfiguration.
WiFiMulti wifiMulti;

// OTA and HTTP are up: from then on loop() serves them.
std::atomic<bool> wifiReady{false};

Button buttons[6];

// The set and the place in it. loop() and the MIDI task both change them, send
// and save, so all of that happens under stageMux.
stage::Stage pedal;
std::mutex stageMux;

// What the pedal runs and holds, over WiFi at home. Plain HTTP on the trusted
// home network, same trust model as OTA.
WebServer httpServer(80);

transport::Hold holds[6];

// Only setup() and then loop() draw and light: a picture or an LED runs on a
// Countdown, and nothing waits for it.
Screen screen;
Greeting greeting;
Countdown lights[6];

// 8x8 led matrix. The data/clock pins (D7=GPIO23, D5=GPIO18) are provided as
// build flags in platformio.ini so the WEMOS_Matrix_GFX library compiles too.
#include <Adafruit_GFX.h>
#include <WEMOS_Matrix_GFX.h>

MLED matrix(7);

static const uint8_t PROGMEM
  heart_bmp[] =
  { B00000000,
    B01100110,
    B10011001,
    B10000001,
    B01000010,
    B00100100,
    B00011000,
    B00000000 },
  smile_bmp[] =
  { B00000000,
    B01100110,
    B01100110,
    B00000000,
    B00000000,
    B01000010,
    B00111100,
    B00000000 },
  wink_bmp[] =
  { B00000000,
    B01100000,
    B01100110,
    B00000000,
    B00000000,
    B01000010,
    B00111100,
    B00000000 },
  frown_bmp[] =
  { B00000000,
    B00000000,
    B01100110,
    B00000000,
    B00000000,
    B00111100,
    B01000010,
    B00000000 };

// Forward declarations
void drawBitmap(const uint8_t *rows);
void drawChar(char c);
void show(Picture picture);
void press(int sw, bool connected, uint32_t now);
void held(int sw, bool connected, uint32_t now);
void showConnection(bool connected, uint32_t now);
void restore();
void readMidi(void *);
void setupOTA();
void setupHTTP();
void startConfigPortal();
void joinWiFi(void *);

// One status line for the HTTP root: how many centrals are connected, how many
// of those links are encrypted, and how many bonds NVS holds. A bond that
// survives a power-off shows up here after the reboot, before any central
// reconnects.
static String bleStatus() {
  size_t connected = 0, encrypted = 0;
  NimBLEServer *server = NimBLEDevice::getServer();
  if (server != nullptr) {
    for (uint16_t handle : server->getPeerDevices()) {
      connected++;
      if (server->getPeerIDInfo(handle).isEncrypted()) {
        encrypted++;
      }
    }
  }
  return "ble: " + String(connected) + " connected, " + String(encrypted) +
         " encrypted, " + String(NimBLEDevice::getNumBonds()) + " bonded\n";
}

void setup() {
  Serial.begin(115200);
  starts::count();
  Serial.print(starts::report());

  // Nothing left over from before a restart.
  show({Picture::Letter, ' '});

  // initialize button pins
  for (int i = 0; i < 6; i++) {
    pinMode(btn_pins[i], INPUT_PULLUP);
  }
  
  // initialize LED pins
  for (int i = 0; i < 6; i++) {
    pinMode(led_pins[i], OUTPUT);
  }

  // Hold SW0 (upper red, GPIO16) at boot to open the WiFi captive portal.
  // Sampled before BLE/WiFi come up. Small settle delay for the pull-up.
  delay(50);
  bool portalRequested = (digitalRead(btn_pins[0]) == LOW);

  // The Device Information Service joins the GATT table before MIDI.begin()
  // starts advertising, and with it the GATT server. MIDI.begin() then reuses
  // this NimBLE instance and server: a second NimBLEDevice::init() does nothing.
  NimBLEDevice::init(BLE_NAME);
  deviceinfo::begin(BLE_NAME);
  MIDI.begin(MIDI_CHANNEL_OMNI);

  // Room for some twenty messages in one packet, so a set comes in a handful.
  NimBLEDevice::setMTU(247);
  bleevents::begin();

  // Bond with the central, so it brings the footswitch back by itself after a
  // power-on. iOS/iPadOS 16+ reconnects a BLE-MIDI peripheral at power-on only
  // if it "supports pairing": the MIDI characteristic needs an encrypted link
  // (lib/BLE-MIDI, READ_ENC/WRITE_ENC), so the central's first access is
  // refused with Insufficient Authentication and the central pairs. A bond
  // alone is not enough: with an open characteristic and a Security Request
  // from the footswitch, iPadOS bonded but still left it "Not Connected" after
  // a power-on. Just Works: no screen or keypad for a code. Bonds persist in
  // NVS across power-offs and OTA updates (CONFIG_BT_NIMBLE_NVS_PERSIST).
  NimBLEDevice::setSecurityAuth(true /* bond */, false /* MITM */, true /* SC */);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  restore();
  xTaskCreatePinnedToCore(readMidi, "MIDI-READ", 4096, NULL, 1, NULL, 1);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  // The portal blocks here (by design) until the user finishes provisioning.
  // A known network is joined in a task of its own: where there is none, that
  // takes ten seconds or more, and the switches don't wait for it.
  if (portalRequested) {
    startConfigPortal();
  } else {
    xTaskCreatePinnedToCore(joinWiFi, "WIFI", 8192, NULL, 1, NULL, 1);
  }
  greeting.start(millis());
}

void loop() {

  // Service OTA + the HTTP server when on WiFi (both non-blocking
  // until an update/request actually streams).
  if (wifiReady) {
    ArduinoOTA.handle();
    httpServer.handleClient();
  }

  const uint32_t now = millis();
  const bool connected = bleevents::hostListens();
  showConnection(connected, now);

  for (int i = 0; i < 6; i++) {
    if (buttons[i].pressed(digitalRead(btn_pins[i]) == LOW, now)) press(i, connected, now);
    if (holds[i].due(buttons[i].down(), now)) held(i, connected, now);
  }

  const bool greets = greeting.running(now);
  for (int i = 0; i < 6; i++) {
    digitalWrite(led_pins[i], lights[i].running(now) || (greets && greeting.led(now) == i));
  }
  stageMux.lock();
  const uint8_t number = pedal.number();
  stageMux.unlock();
  show(greets ? greeting.picture(now) : screen.at(now, connected, number));
}

// Every switch sends its CC when pressed, whatever a hold adds.
void press(int sw, bool connected, uint32_t now) {
  greeting.end();
  holds[sw].press(now);
  if (!connected) {
    for (Countdown &light : lights) light.start(now, 100);
    return;
  }
  lights[sw].start(now, 250);
  std::lock_guard<std::mutex> lock(stageMux);
  transport::press(MIDI, sw);
}

// A smile and the blue LEDs when a host connects, the red ones when it is gone.
void showConnection(bool connected, uint32_t now) {
  static bool shown = false;
  if (connected == shown) return;
  shown = connected;
  Serial.println(connected ? "connected" : "not connected");
  const int pair = connected ? 4 : 0;
  lights[pair].start(now, 250);
  lights[pair + 1].start(now, 250);
  if (connected) screen.flash({Picture::Smile, 0}, now, 1000);
}

// --- The set ----------------------------------------------------------------

// Keeps the set and the place over a power-off. NVS leaves alone what didn't
// change. The place goes first: cut off in between, the old set has no song on
// rather than a wrong one.
void save() {
  Preferences prefs;
  prefs.begin("stage");
  prefs.putUChar("place", pedal.place());
  prefs.putBytes("set", &pedal.set(), pedal.set().size());
  prefs.end();
}

void restore() {
  stage::Set set{};
  Preferences prefs;
  prefs.begin("stage", true);
  const size_t size = prefs.getBytes("set", &set, sizeof set);
  pedal.restore(set, size, prefs.getUChar("place", stage::kNone));
  prefs.end();
}

// millis() in 64 bits, for the stage.
uint64_t uptime() { return esp_timer_get_time() / 1000; }

void answer(stage::Why why) {
  stage::State message;
  pedal.state(why, uptime(), message);
  MIDI.sendSysEx(sizeof message, message, true /* with F0 and F7 */);
}

// SW0 and SW1 open the next and the previous song, SW3 sends keep.
void held(int sw, bool connected, uint32_t now) {
  std::lock_guard<std::mutex> lock(stageMux);
  if (sw == transport::kKeepSwitch && connected) {
    transport::keep(MIDI);
    screen.flash({Picture::Letter, 'K'}, now, 500);
  }
  if (sw > 1) return;

  // Not the loop's now: a song the host opened since then would count as long
  // loaded.
  const stage::Song *song = pedal.step(sw == 0 ? 1 : -1, connected, uptime());
  if (song == nullptr) {
    screen.flash({Picture::Number, 0}, now, 500);
    return;
  }
  MIDI.sendProgramChange(song->program, song->channel + 1);
  answer(stage::ByFoot);
  lights[sw].start(now, 500);
  save();
}

// The MIDI task: takes what a host sends.
void readMidi(void *) {
  stage::Reader reader;
  for (;;) {
    while (BLEMIDI.available()) {
      if (!reader.add(BLEMIDI.read())) continue;
      std::lock_guard<std::mutex> lock(stageMux);
      const stage::Why why = pedal.receive(reader.message(), reader.size(), uptime());
      if (why == stage::Nothing) continue;
      answer(why);
      if (why == stage::SetTaken || why == stage::Told) save();
    }
    vTaskDelay(1);
  }
}

// --- WiFi / OTA -------------------------------------------------------------

void joinWiFi(void *) {
  // Both share one radio, and the host is back within seconds: it goes first.
  delay(4000);
  // Left on, the core scans for a lost or missing network for as long as the
  // pedal is on, beside Bluetooth.
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_STA);

  // 1. Known networks from the build. WiFiMulti scans and joins the strongest
  //    reachable one, so the same firmware roams between locations with no
  //    reconfiguration.
  bool connected = false;
  if (kWifiNetworkCount > 0) {
    for (size_t i = 0; i < kWifiNetworkCount; i++) {
      wifiMulti.addAP(kWifiNetworks[i].ssid, kWifiNetworks[i].pass);
    }
    connected = (wifiMulti.run(WIFI_CONNECT_TIMEOUT_MS) == WL_CONNECTED);
  }

  // 2. Fall back to a credential saved by an earlier captive-portal run (an
  //    ad-hoc network that is not baked into the build).
  if (!connected) {
    WiFi.begin();
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED &&
           (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
      delay(100);
    }
    connected = (WiFi.status() == WL_CONNECTED);
  }

  if (connected) {
    Serial.print("WiFi connected: ");
    Serial.print(WiFi.SSID());
    Serial.print(" @ ");
    Serial.println(WiFi.localIP());
    setupOTA();
    setupHTTP();
    wifiReady = true;
  } else {
    Serial.println("WiFi not connected (BLE-only). Hold SW0 at boot to configure.");
    WiFi.disconnect(true);   // free the radio for BLE if we are not using WiFi
  }
  vTaskDelete(NULL);
}

void startConfigPortal() {
  Serial.println("Starting WiFi config portal (AP THREE)...");
  show({Picture::Letter, 'P'});
  WiFi.mode(WIFI_STA);

  WiFiManager wm;
  wm.setWiFiAutoReconnect(false);  // as in joinWiFi()
  wm.setConfigPortalTimeout(180); // give up after 3 min, fall back to BLE-only
  bool ok = wm.startConfigPortal(AP_SSID, AP_PASSWORD);

  if (ok && WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi configured + connected: ");
    Serial.println(WiFi.localIP());
    setupOTA();
    setupHTTP();
    wifiReady = true;
  } else {
    Serial.println("Config portal timed out; continuing BLE-only.");
    WiFi.disconnect(true);
  }
}

void setupOTA() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);   // registers mDNS three.local
  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    show({Picture::Letter, 'U'});
  });
  ArduinoOTA.onEnd([]() {
    show({Picture::Letter, 'D'});
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    // Cheap heartbeat on the builtin LED during the flash.
    digitalWrite(LED_BUILTIN, (progress / 8192) % 2);
  });
  ArduinoOTA.onError([](ota_error_t error) {
    screen.flash({Picture::Letter, 'E'}, millis(), 2000);
  });

  ArduinoOTA.begin();
  Serial.println("OTA ready (hostname: three.local)");
}

// --- HTTP -------------------------------------------------------------------
//
//   GET /     plain-text status: BLE links and bonds, set and place
//   GET /ble  plain-text BLE report: uptime, this start's reset codes and all
//             starts by reason, bonded addresses and the recent link events
//
// Unauthenticated by design: same trust model as OTA (a private LAN), and the
// repo is public so no endpoint/credential is baked in here.

void handleHttpRoot() {
  String body = "three: BLE-MIDI footswitch\n";
  body += bleStatus();
  std::lock_guard<std::mutex> lock(stageMux);
  const stage::Set &set = pedal.set();
  body += "set: " + String(set.count) + " songs, id " + String(set.idHigh) + " " +
          String(set.idLow) + "\n";
  body += pedal.number() == 0 ? String("no song is on\n")
                              : "song: number " + String(pedal.number()) + ", place " +
                                    String(pedal.place()) + "\n";
  httpServer.send(200, "text/plain", body);
}

void setupHTTP() {
  httpServer.on("/", HTTP_GET, handleHttpRoot);
  httpServer.on("/ble", HTTP_GET, []() {
    httpServer.send(200, "text/plain", bleevents::report());
  });
  httpServer.begin();
  Serial.println("HTTP ready on port 80");
}

// Draws a picture when it is another one than before.
void show(Picture picture) {
  static Picture shown{Picture::Letter, 0};
  if (picture == shown) return;
  shown = picture;

  switch (picture.kind) {
    case Picture::Smile: return drawBitmap(smile_bmp);
    case Picture::Wink: return drawBitmap(wink_bmp);
    case Picture::Heart: return drawBitmap(heart_bmp);
    case Picture::Frown: return drawBitmap(frown_bmp);
    case Picture::Letter: return drawChar(picture.value);
    case Picture::Number: break;
  }
  if (picture.value < 10) return drawChar(picture.value > 0 ? '0' + picture.value : '-');
  uint8_t rows[8];
  twoDigits(picture.value, rows);
  drawBitmap(rows);
}

void drawBitmap(const uint8_t *rows) {
  matrix.clear();
  matrix.drawBitmap(0, 0, rows, 8, 8, LED_ON);
  matrix.writeDisplay();
}

void drawChar(char c) {
  matrix.clear();
  matrix.drawChar(1, 1, c, 1, 0, 1);
  matrix.writeDisplay();
}
