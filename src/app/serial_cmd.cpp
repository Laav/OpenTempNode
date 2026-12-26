#include "app/serial_cmd.h"

#include <ArduinoJson.h>
#include <cstring>

namespace otn {

bool SerialCommandReader::feedByte(char c) {
  if (c == '\r') return false;
  if (c == '\n') {
    if (overflow_) {
      reset();
      return false;
    }
    buf_[len_] = '\0';
    const bool match = (std::strcmp(buf_, "OTN?AP") == 0);
    len_ = 0;
    return match;
  }
  if (overflow_) return false;
  if (len_ < kMaxLineLen) {
    buf_[len_++] = c;
  } else {
    overflow_ = true;
  }
  return false;
}

void SerialCommandReader::reset() {
  len_ = 0;
  overflow_ = false;
  buf_[0] = '\0';
}

std::string formatApInfoSerialLine(const std::string& ssid,
                                   const std::string& password,
                                   const std::string& fwVersion) {
  JsonDocument doc;
  doc["ssid"] = ssid;
  doc["password"] = password;
  doc["url"] = "http://192.168.4.1/";
  doc["fw"] = fwVersion;
  std::string json;
  serializeJson(doc, json);
  return std::string("OTN:AP ") + json;
}

}  // namespace otn
