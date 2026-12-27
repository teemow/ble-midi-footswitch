#include "device_info.h"

#include <NimBLEDevice.h>

#include <string>

#include "fw_version.h"

namespace deviceinfo {

namespace {

void addString(NimBLEService *service, uint16_t uuid, const char *value) {
  // As a string: given a const char *, NimBLE's setValue() stores the pointer,
  // not the text, and the central reads four bytes of garbage.
  service->createCharacteristic(NimBLEUUID(uuid), NIMBLE_PROPERTY::READ)
      ->setValue(std::string(value));
}

}  // namespace

void begin(const char *model) {
  NimBLEService *service =
      NimBLEDevice::createServer()->createService(NimBLEUUID((uint16_t)0x180A));
  addString(service, 0x2A29, "ble-midi-footswitch");  // Manufacturer Name
  addString(service, 0x2A24, model);                  // Model Number
  addString(service, 0x2A27, "WEMOS LOLIN32");        // Hardware Revision
  addString(service, 0x2A26, FW_VERSION);             // Firmware Revision
  service->start();
}

}  // namespace deviceinfo
