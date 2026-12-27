#include "ble_events.h"

#include <NimBLEDevice.h>

#include "fw_version.h"
#include "host_link.h"
#include "starts.h"

namespace bleevents {
namespace {

// Not from NimBLE's list of link events: the host read a value.
constexpr uint8_t kRead = 200;

struct Entry {
  uint32_t ms;
  uint8_t type;
  int value;        // status, reason, MTU, notify flag or what was read
  bool haveLink;    // peer, ota and sec_state below are set
  ble_addr_t peer;  // identity address
  ble_addr_t ota;   // over-the-air address
  bool encrypted;
  bool bonded;
};

constexpr size_t kCapacity = 48;
Entry entries[kCapacity];
size_t next = 0;
uint32_t total = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

void record(uint8_t type, int value, uint16_t connHandle,
            const ble_gap_conn_desc *link) {
  Entry e{};
  e.ms = millis();
  e.type = type;
  e.value = value;
  ble_gap_conn_desc found;
  if (link == nullptr && connHandle != BLE_HS_CONN_HANDLE_NONE &&
      ble_gap_conn_find(connHandle, &found) == 0) {
    link = &found;
  }
  if (link != nullptr) {
    e.haveLink = true;
    e.peer = link->peer_id_addr;
    e.ota = link->peer_ota_addr;
    e.encrypted = link->sec_state.encrypted;
    e.bonded = link->sec_state.bonded;
  }
  portENTER_CRITICAL(&mux);
  entries[next] = e;
  next = (next + 1) % kCapacity;
  total++;
  portEXIT_CRITICAL(&mux);
}

HostLink hostLink;

int onGapEvent(ble_gap_event *event, void *) {
  switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
      record(event->type, event->connect.status, event->connect.conn_handle,
             nullptr);
      break;
    case BLE_GAP_EVENT_DISCONNECT:
      hostLink.disconnected();
      record(event->type, event->disconnect.reason, BLE_HS_CONN_HANDLE_NONE,
             &event->disconnect.conn);
      break;
    case BLE_GAP_EVENT_ENC_CHANGE:
      hostLink.encrypted(event->enc_change.status == 0);
      record(event->type, event->enc_change.status,
             event->enc_change.conn_handle, nullptr);
      break;
    case BLE_GAP_EVENT_REPEAT_PAIRING:
      record(event->type, 0, event->repeat_pairing.conn_handle, nullptr);
      break;
    case BLE_GAP_EVENT_IDENTITY_RESOLVED:
      record(event->type, 0, event->identity_resolved.conn_handle, nullptr);
      break;
    case BLE_GAP_EVENT_SUBSCRIBE:
      // Only MIDI notifies. A host subscribes to "service changed" as well, but
      // for indications: no change here.
      if (event->subscribe.prev_notify != event->subscribe.cur_notify) {
        hostLink.subscribed(event->subscribe.cur_notify);
      }
      record(event->type, event->subscribe.cur_notify,
             event->subscribe.conn_handle, nullptr);
      break;
    case BLE_GAP_EVENT_MTU:
      record(event->type, event->mtu.value, event->mtu.conn_handle, nullptr);
      break;
    case BLE_GAP_EVENT_CONN_UPDATE:
      record(event->type, event->conn_update.status,
             event->conn_update.conn_handle, nullptr);
      break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
      record(event->type, event->adv_complete.reason, BLE_HS_CONN_HANDLE_NONE,
             nullptr);
      break;
    default:
      break;
  }
  return 0;
}

// Notes each read of a characteristic and hands reads and writes on to the
// callbacks it had. What was read is the characteristic's 16-bit UUID, 0 for
// MIDI, whose UUID is a long one.
class ReadLog : public NimBLECharacteristicCallbacks {
 public:
  explicit ReadLog(NimBLECharacteristic *of)
      : before(of->getCallbacks()),
        what(of->getUUID().bitSize() == 16 ? of->getUUID().getNative()->u16.value
                                           : 0) {}

  void onRead(NimBLECharacteristic *c) override { before->onRead(c); }
  void onRead(NimBLECharacteristic *c, ble_gap_conn_desc *link) override {
    record(kRead, what, link->conn_handle, link);
    before->onRead(c, link);
  }
  void onWrite(NimBLECharacteristic *c) override { before->onWrite(c); }
  void onWrite(NimBLECharacteristic *c, ble_gap_conn_desc *link) override {
    before->onWrite(c, link);
  }

 private:
  NimBLECharacteristicCallbacks *before;
  int what;
};

void logReads(const char *serviceUuid) {
  NimBLEService *service =
      NimBLEDevice::getServer()->getServiceByUUID(serviceUuid);
  if (service == nullptr) return;
  for (NimBLECharacteristic *c : service->getCharacteristics()) {
    c->setCallbacks(new ReadLog(c));
  }
}

const char *eventName(uint8_t type) {
  switch (type) {
    case kRead: return "read";
    case BLE_GAP_EVENT_CONNECT: return "connect";
    case BLE_GAP_EVENT_DISCONNECT: return "disconnect";
    case BLE_GAP_EVENT_ENC_CHANGE: return "encryption";
    case BLE_GAP_EVENT_REPEAT_PAIRING: return "repeat-pairing";
    case BLE_GAP_EVENT_IDENTITY_RESOLVED: return "identity-resolved";
    case BLE_GAP_EVENT_SUBSCRIBE: return "subscribe";
    case BLE_GAP_EVENT_MTU: return "mtu";
    case BLE_GAP_EVENT_CONN_UPDATE: return "conn-update";
    case BLE_GAP_EVENT_ADV_COMPLETE: return "adv-complete";
    default: return "event";
  }
}

// Same rendering as NimBLEAddress::toString(): most significant byte first.
String formatAddr(const ble_addr_t &addr) {
  char buf[18];
  snprintf(buf, sizeof buf, "%02x:%02x:%02x:%02x:%02x:%02x", addr.val[5],
           addr.val[4], addr.val[3], addr.val[2], addr.val[1], addr.val[0]);
  return String(buf) + "/" + String(addr.type);
}

String seconds(uint32_t ms) {
  char buf[16];
  snprintf(buf, sizeof buf, "%lu.%03lu", (unsigned long)(ms / 1000),
           (unsigned long)(ms % 1000));
  return buf;
}

}  // namespace

void begin() {
  NimBLEDevice::setCustomGapHandler(onGapEvent);
  logReads("180A");                                  // Device Information
  logReads("03b80e5a-ede8-4b33-a751-6ce34ec4c700");  // MIDI
}

bool hostListens() { return hostLink.listens(); }

String report() {
  String out = "firmware: " FW_VERSION "\nuptime: " + seconds(millis()) +
               " s\n" + starts::report();

  int bonds = NimBLEDevice::getNumBonds();
  out += "bonds: " + String(bonds) + "\n";
  for (int i = 0; i < bonds; i++) {
    NimBLEAddress addr = NimBLEDevice::getBondedAddress(i);
    out += "  - " + String(addr.toString().c_str()) + "/" +
           String(addr.getType()) + "\n";
  }

  Entry copy[kCapacity];
  size_t start, count;
  uint32_t seen;
  portENTER_CRITICAL(&mux);
  memcpy(copy, entries, sizeof copy);
  seen = total;
  count = seen < kCapacity ? seen : kCapacity;
  start = (next + kCapacity - count) % kCapacity;
  portEXIT_CRITICAL(&mux);

  // Status and reason values are NimBLE codes: 0 is success, 0x2nn is HCI
  // error nn (0x213 remote user terminated, 0x208 supervision timeout, 0x206
  // PIN or key missing, 0x23d MIC failure), 0x5nn is security manager error nn.
  out += "events: " + String(seen) + " since boot, last " + String(count) +
         " (address/type: 0 public, 1 random)\n";
  for (size_t i = 0; i < count; i++) {
    const Entry &e = copy[(start + i) % kCapacity];
    char value[12];
    snprintf(value, sizeof value, "0x%x", e.value);
    out += "  " + seconds(e.ms) + " " + eventName(e.type) + " " + value;
    if (e.haveLink) {
      out += " peer " + formatAddr(e.peer) + " ota " + formatAddr(e.ota) +
             (e.encrypted ? " encrypted" : " open") +
             (e.bonded ? " bonded" : "");
    }
    out += "\n";
  }
  return out;
}

}  // namespace bleevents
