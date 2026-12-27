#include "ota/fw_image_check.h"

namespace otn {
namespace ota {

namespace {

uint16_t readLe16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readLe32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) |
         (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}

}  // namespace

bool validateFirmwareImageHeader(const uint8_t* data, size_t len,
                                 const std::string& targetHwName,
                                 std::string& outError) {
  outError.clear();
  if (!data || len < 24) {
    outError = "Firmwarebestand is te klein of leeg";
    return false;
  }

  if (data[0] == 0x1F && data[1] == 0x8B) {
    outError = "Gecomprimeerd bestand (.gz) wordt hier niet ondersteund; upload de .bin";
    return false;
  }

  if (data[0] == 0xFF) {
    outError = "Dit lijkt een -merged.bin of leeg bestand (alleen voor eerste USB-installatie)";
    return false;
  }

  if (data[0] != 0xE9) {
    outError = "Ongeldig firmwarebestand (geen geldige ESP-imageheader)";
    return false;
  }

  const uint32_t entryAddr = readLe32(data + 4);
  const uint16_t chipId = readLe16(data + 12);
  const bool hasAppDescMagic =
      (len >= kFwHeaderCheckBytes &&
       data[32] == 0x32 && data[33] == 0x54 && data[34] == 0xCD && data[35] == 0xAB);

  const bool targetIsEsp8266 = (targetHwName == "esp8266-nodemcu" || targetHwName == "esp8266-1m");
  const bool targetIsEsp32 = (targetHwName == "esp32");
  const bool targetIsEsp32S3 = (targetHwName == "esp32-s3");

  if (hasAppDescMagic) {
    if (chipId == 0x0000) {
      if (!targetIsEsp32) {
        outError = "Verkeerd firmwarebestand: dit bestand is voor ESP32 (esp32dev), maar dit bord is " + targetHwName;
        return false;
      }
      return true;
    }
    if (chipId == 0x0009) {
      if (!targetIsEsp32S3) {
        outError = "Verkeerd firmwarebestand: dit bestand is voor ESP32-S3 (esp32s3), maar dit bord is " + targetHwName;
        return false;
      }
      return true;
    }
    outError = "Verkeerd firmwarebestand: onbekend ESP32-chiptype (id=" + std::to_string(chipId) + ")";
    return false;
  }

  // ESP8266 app images do not carry esp_app_desc_t at 0x20 and enter in IRAM (0x4010xxxx)
  // or flash (0x4020xxxx).
  const bool looksLikeEsp8266Entry =
      ((entryAddr >= 0x40100000UL && entryAddr < 0x40110000UL) ||
       (entryAddr >= 0x40200000UL && entryAddr < 0x40300000UL));
  if (looksLikeEsp8266Entry) {
    if (!targetIsEsp8266) {
      outError = "Verkeerd firmwarebestand: dit bestand is voor ESP8266, maar dit bord is " + targetHwName;
      return false;
    }
    return true;
  }

  // ESP32/ESP32-S3 bootloaders and -merged.bin images starting at 0x0 carry wp_pin=0xEE
  // and a valid chip_id, but lack esp_app_desc_t magic at offset 0x20.
  if (data[8] == 0xEE && (chipId == 0x0000 || chipId == 0x0009)) {
    outError = "Dit lijkt een bootloader of -merged.bin bestand (alleen voor eerste USB-installatie)";
    return false;
  }

  outError = "Ongeldig firmwarebestand: header komt niet overeen met " + targetHwName;
  return false;
}

}  // namespace ota
}  // namespace otn
