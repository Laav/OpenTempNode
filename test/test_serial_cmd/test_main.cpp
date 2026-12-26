#include <ArduinoJson.h>
#include <unity.h>

#include "app/serial_cmd.h"

using namespace otn;

void test_serial_cmd_matches_otn_ap() {
  SerialCommandReader r;
  const char* cmd = "OTN?AP\r\n";
  bool triggered = false;
  for (const char* p = cmd; *p; ++p) {
    if (r.feedByte(*p)) triggered = true;
  }
  TEST_ASSERT_TRUE(triggered);

  // Unknown command must not trigger
  const char* other = "HELLO\n";
  triggered = false;
  for (const char* p = other; *p; ++p) {
    if (r.feedByte(*p)) triggered = true;
  }
  TEST_ASSERT_FALSE(triggered);

  // Oversized line must be discarded cleanly, then next valid line works
  for (int i = 0; i < 64; ++i) TEST_ASSERT_FALSE(r.feedByte('A'));
  TEST_ASSERT_FALSE(r.feedByte('\n'));
  const char* cmd2 = "OTN?AP\n";
  triggered = false;
  for (const char* p = cmd2; *p; ++p) {
    if (r.feedByte(*p)) triggered = true;
  }
  TEST_ASSERT_TRUE(triggered);
}

void test_format_ap_info_serial_line_valid_json() {
  const std::string line = formatApInfoSerialLine("OpenTempNode-12345678", "AbCdEf2345", "OTN-1.2.1");
  TEST_ASSERT_TRUE(line.rfind("OTN:AP ", 0) == 0);
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, line.substr(7)));
  TEST_ASSERT_EQUAL_STRING("OpenTempNode-12345678", doc["ssid"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("AbCdEf2345", doc["password"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("http://192.168.4.1/", doc["url"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("OTN-1.2.1", doc["fw"].as<const char*>());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_serial_cmd_matches_otn_ap);
  RUN_TEST(test_format_ap_info_serial_line_valid_json);
  return UNITY_END();
}
