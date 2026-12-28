#include "ota/fw_image_check.h"
#include "flash_string.h"

#include <cctype>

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

const char* esp8266FlashSizeLabel(uint8_t nibble) {
  switch (nibble) {
    case 0: return "512 KB";
    case 1: return "256 KB";
    case 2: return "1 MB";
    case 3: return "2 MB";
    case 4: return "4 MB";
    case 5: return "2 MB-c1";
    case 6: return "4 MB-c1";
    case 8: return "8 MB";
    case 9: return "16 MB";
    default: return "onbekend";
  }
}

}  // namespace

bool isValidSha256Hex(const std::string& hex) {
  if (hex.size() != 64) return false;
  for (char c : hex) {
    if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

bool validateFirmwareImageHeader(const uint8_t* data, size_t len,
                                 const std::string& targetHwName,
                                 std::string& outError) {
  outError.clear();
  if (!data || len < 24) {
    outError = OTN_STR("Firmwarebestand is te klein of leeg");
    return false;
  }

  if (data[0] == 0x1F && data[1] == 0x8B) {
    outError = OTN_STR("Gecomprimeerd bestand (.gz) wordt hier niet ondersteund; upload de .bin");
    return false;
  }

  if (data[0] == 0xFF) {
    outError = OTN_STR("Dit lijkt een -merged.bin of leeg bestand (alleen voor eerste USB-installatie)");
    return false;
  }

  if (data[0] != 0xE9) {
    outError = OTN_STR("Ongeldig firmwarebestand (geen geldige ESP-imageheader)");
    return false;
  }

  const uint8_t segmentCount = data[1];
  const uint8_t flashSizeNibble = static_cast<uint8_t>((data[3] >> 4) & 0x0F);
  const uint32_t entryAddr = readLe32(data + 4);
  const uint16_t chipId = readLe16(data + 12);
  const bool hasAppDescMagic =
      (len >= kFwHeaderCheckBytes &&
       data[32] == 0x32 && data[33] == 0x54 && data[34] == 0xCD && data[35] == 0xAB);

  const bool targetIsEsp8266 = (targetHwName == "esp8266-nodemcu" || targetHwName == "esp8266-1m");
  const bool targetIsEsp32 = (targetHwName == "esp32");
  const bool targetIsEsp32S3 = (targetHwName == "esp32-s3");

  if (hasAppDescMagic) {
    if (segmentCount == 0 || segmentCount > 16) {
      outError = OTN_STR("Ongeldig firmwarebestand: ongeldig aantal ESP32-segmenten");
      return false;
    }
    if (chipId == 0x0000) {
      if (!targetIsEsp32) {
        outError = OTN_STR("Verkeerd firmwarebestand: dit bestand is voor ESP32 (esp32dev), maar dit bord is ") + targetHwName;
        return false;
      }
      if (flashSizeNibble < 2) {
        outError = OTN_STR("Verkeerd firmwarebestand: ESP32-image is geconfigureerd voor minder dan 4 MB flash");
        return false;
      }
      return true;
    }
    if (chipId == 0x0009) {
      if (!targetIsEsp32S3) {
        outError = OTN_STR("Verkeerd firmwarebestand: dit bestand is voor ESP32-S3 (esp32s3), maar dit bord is ") + targetHwName;
        return false;
      }
      if (flashSizeNibble < 2) {
        outError = OTN_STR("Verkeerd firmwarebestand: ESP32-S3-image is geconfigureerd voor minder dan 4 MB flash");
        return false;
      }
      return true;
    }
    outError = OTN_STR("Verkeerd firmwarebestand: onbekend ESP32-chiptype (id=") + std::to_string(chipId) + ")";
    return false;
  }

  // ESP8266 app images do not carry esp_app_desc_t at 0x20 and enter in IRAM (0x4010xxxx)
  // or flash (0x4020xxxx).
  const bool looksLikeEsp8266Entry =
      ((entryAddr >= 0x40100000UL && entryAddr < 0x40110000UL) ||
       (entryAddr >= 0x40200000UL && entryAddr < 0x40300000UL));
  if (looksLikeEsp8266Entry) {
    if (!targetIsEsp8266) {
      outError = OTN_STR("Verkeerd firmwarebestand: dit bestand is voor ESP8266, maar dit bord is ") + targetHwName;
      return false;
    }
    if (targetHwName == "esp8266-nodemcu") {
      // NodeMCU / D1 mini target requires 4 MB or larger flash layout (4/6/8/9).
      // Reject 1 MB (esp8266-1m), 512 KB, 256 KB, and 2 MB images.
      if (flashSizeNibble != 4 && flashSizeNibble != 6 &&
          flashSizeNibble != 8 && flashSizeNibble != 9) {
        outError = OTN_STR("Verkeerde ESP8266-flashvariant: image is voor ") +
                   esp8266FlashSizeLabel(flashSizeNibble) +
                   OTN_STR(" flash (bijv. esp8266-1m), maar dit bord verwacht esp8266-nodemcu (4 MB+)");
        return false;
      }
    } else if (targetHwName == "esp8266-1m") {
      if (flashSizeNibble != 2) {
        outError = OTN_STR("Verkeerde ESP8266-flashvariant: image is voor ") +
                   esp8266FlashSizeLabel(flashSizeNibble) +
                   OTN_STR(" flash, maar dit bord verwacht esp8266-1m (1 MB)");
        return false;
      }
    }
    return true;
  }

  // ESP32/ESP32-S3 bootloaders and -merged.bin images starting at 0x0 carry wp_pin=0xEE
  // and a valid chip_id, but lack esp_app_desc_t magic at offset 0x20.
  if (data[8] == 0xEE && (chipId == 0x0000 || chipId == 0x0009)) {
    outError = OTN_STR("Dit lijkt een bootloader of -merged.bin bestand (alleen voor eerste USB-installatie)");
    return false;
  }

  outError = OTN_STR("Ongeldig firmwarebestand: header komt niet overeen met ") + targetHwName;
  return false;
}

}  // namespace ota
}  // namespace otn
