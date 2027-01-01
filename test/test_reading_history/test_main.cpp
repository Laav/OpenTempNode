#include <ArduinoJson.h>
#include <unity.h>

#include "sensors/reading_history.h"

using namespace otn;

void setUp() {}
void tearDown() {}

namespace {

constexpr uint32_t kSlot = ReadingHistory::kSlotSec;
constexpr uint32_t kEpoch = 1800000000UL;

TempStats reading(float temperature, float humidity = -1.0f, float pressurePa = -1.0f) {
  TempStats s;
  s.hasValidReading = true;
  s.currentC = temperature;
  s.hasHumidity = humidity >= 0.0f;
  s.humidityPct = humidity;
  s.hasPressure = pressurePa >= 0.0f;
  s.pressurePa = pressurePa;
  return s;
}

ReadingHistory filled(size_t capacity, uint32_t slots, uint32_t offsetSec = 10) {
  ReadingHistory h;
  h.begin(capacity);
  for (uint32_t i = 0; i < slots; ++i) h.add(i * kSlot + offsetSec, reading(static_cast<float>(i)));
  return h;
}

}  // namespace

void test_nothing_happens_without_memory_or_reading() {
  ReadingHistory h;
  h.add(10, reading(20));
  TEST_ASSERT_TRUE(h.at(10, 0).empty());
  TEST_ASSERT_FALSE(h.begin(0));
  TEST_ASSERT_TRUE(h.begin(8));
  h.add(10, TempStats{});
  TEST_ASSERT_EQUAL_UINT32(0, h.length(10));
  TEST_ASSERT_TRUE(h.serialize(kEpoch, 10).empty());
}

void test_average_per_quarter() {
  ReadingHistory h;
  h.begin(8);
  h.setSensorType(SensorType::Dht22);
  h.add(0, reading(20.0f, 40.0f));
  h.add(30, reading(21.0f, 50.0f));
  h.add(kSlot - 1, reading(22.0f, 60.0f));
  h.add(kSlot, reading(-5.25f, 0.0f));
  TEST_ASSERT_EQUAL_INT16(2100, h.at(kSlot, 1).temperatureCenti);
  TEST_ASSERT_EQUAL_UINT16(500, h.at(kSlot, 1).second);
  TEST_ASSERT_EQUAL_INT16(-525, h.at(kSlot, 0).temperatureCenti);
  TEST_ASSERT_EQUAL_UINT16(0, h.at(kSlot, 0).second);
}

void test_outage_is_a_gap_and_old_quarters_disappear() {
  ReadingHistory h = filled(8, 4);
  const uint32_t later = 6 * kSlot + 10;
  h.add(later, reading(6));
  TEST_ASSERT_EQUAL_INT16(600, h.at(later, 0).temperatureCenti);
  TEST_ASSERT_TRUE(h.at(later, 1).empty());
  TEST_ASSERT_TRUE(h.at(later, 2).empty());
  TEST_ASSERT_EQUAL_INT16(300, h.at(later, 3).temperatureCenti);
  TEST_ASSERT_EQUAL_UINT32(7, h.length(later));
  // The sensor fails: the window moves on without new measurements
  TEST_ASSERT_TRUE(h.at(later + 5 * kSlot, 0).empty());
  TEST_ASSERT_EQUAL_INT16(600, h.at(later + 5 * kSlot, 5).temperatureCenti);
  TEST_ASSERT_EQUAL_UINT32(6, h.length(later + 5 * kSlot));
  TEST_ASSERT_EQUAL_UINT32(0, h.length(later + 8 * kSlot));
  // After a very long gap nothing old may show up again
  h.add(later + 1000 * kSlot, reading(1));
  TEST_ASSERT_EQUAL_UINT32(1, h.length(later + 1000 * kSlot));
}

void test_ring_keeps_the_newest() {
  const ReadingHistory h = filled(8, 100);
  const uint32_t now = 99 * kSlot + 10;
  TEST_ASSERT_EQUAL_UINT32(8, h.length(now));
  for (size_t back = 0; back < 8; ++back) {
    TEST_ASSERT_EQUAL_INT16(static_cast<int16_t>((99 - back) * 100), h.at(now, back).temperatureCenti);
  }
}

void test_two_years_of_uptime() {
  ReadingHistory h = filled(8, 1);
  const uint32_t now = 2UL * 365UL * 86400UL;
  h.add(now, reading(3));
  h.add(now + kSlot, reading(4));
  TEST_ASSERT_EQUAL_INT16(400, h.at(now + kSlot, 0).temperatureCenti);
  TEST_ASSERT_EQUAL_INT16(300, h.at(now + kSlot, 1).temperatureCenti);
  TEST_ASSERT_EQUAL_UINT32(2, h.length(now + kSlot));
}

void test_other_sensor_starts_over() {
  ReadingHistory h = filled(8, 4);
  h.setSensorType(SensorType::Ds18b20);
  TEST_ASSERT_EQUAL_UINT32(4, h.length(3 * kSlot + 10));
  h.setSensorType(SensorType::Bmp280);
  TEST_ASSERT_EQUAL_UINT32(0, h.length(3 * kSlot + 10));
}

void test_json() {
  ReadingHistory h;
  h.begin(8);
  h.setSensorType(SensorType::Bmp280);
  h.add(100, reading(21.37f, 55.0f, 101325.0f));  // BME280: the pressure counts, not the humidity
  h.add(2 * kSlot + 100, reading(-0.5f, -1.0f, 99870.0f));
  JsonDocument doc;
  TEST_ASSERT_TRUE(deserializeJson(doc, h.toJson(2 * kSlot + 130, 600)) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_INT(900, doc["slot_sec"].as<int>());
  TEST_ASSERT_EQUAL_INT(130, doc["current_slot_age_sec"].as<int>());
  TEST_ASSERT_EQUAL_INT(600, doc["interval_sec"].as<int>());
  TEST_ASSERT_EQUAL_STRING("pressure", doc["second"].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32(3, doc["temp_centi"].size());
  TEST_ASSERT_EQUAL_INT(2137, doc["temp_centi"][0].as<int>());
  TEST_ASSERT_TRUE(doc["temp_centi"][1].isNull());
  TEST_ASSERT_EQUAL_INT(-50, doc["temp_centi"][2].as<int>());
  TEST_ASSERT_EQUAL_INT(10133, doc["second_deci"][0].as<int>());
  // Empty, and a sensor with temperature only
  ReadingHistory empty;
  empty.begin(8);
  TEST_ASSERT_TRUE(deserializeJson(doc, empty.toJson(5, 900)) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_UINT32(0, doc["temp_centi"].size());
  TEST_ASSERT_TRUE(deserializeJson(doc, filled(8, 3).toJson(2 * kSlot + 10, 900)) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_UINT32(3, doc["temp_centi"].size());
  TEST_ASSERT_EQUAL_UINT32(0, doc["second_deci"].size());
}

void test_restart_keeps_history_at_the_right_time() {
  const ReadingHistory before = filled(20, 10);
  const uint32_t savedUptime = 9 * kSlot + 10;
  const std::string file = before.serialize(kEpoch, savedUptime);
  // Every downtime: the saved newest quarter lands within half a quarter of its real age
  for (uint32_t down : {0UL, 5UL, 400UL, 899UL, 900UL, 5000UL, 10UL * kSlot, 25UL * kSlot}) {
    for (uint32_t uptime : {20UL, 700UL, 1000UL, 4000UL}) {
      ReadingHistory h;
      h.begin(20);
      const uint32_t nowEpoch = kEpoch + down + uptime;
      TEST_ASSERT_TRUE(h.restore(file, nowEpoch, uptime));
      for (size_t back = 0; back < 20; ++back) {
        const ReadingHistory::Point p = h.at(uptime, back);
        if (p.empty()) continue;
        const int32_t savedBack = 9 - p.temperatureCenti / 100;
        const int32_t realAge = static_cast<int32_t>(down + uptime) + 10 + savedBack * static_cast<int32_t>(kSlot);
        const int32_t shownAge = static_cast<int32_t>(uptime % kSlot + back * kSlot);
        TEST_ASSERT_INT_WITHIN(kSlot / 2 + 1, realAge, shownAge);
      }
      const bool allGone = down + uptime >= 20 * kSlot;
      TEST_ASSERT_EQUAL(allGone, h.length(uptime) == 0);
    }
  }
}

void test_measurements_after_the_restart_win() {
  const std::string file = filled(20, 10).serialize(kEpoch, 9 * kSlot + 10);
  ReadingHistory h;
  h.begin(20);
  h.add(5, reading(50));
  TEST_ASSERT_TRUE(h.restore(file, kEpoch + 30, 30));
  TEST_ASSERT_EQUAL_INT16(5000, h.at(30, 0).temperatureCenti);
  TEST_ASSERT_EQUAL_INT16(800, h.at(30, 1).temperatureCenti);
  h.add(40, reading(52));  // The average goes on as if nothing happened
  TEST_ASSERT_EQUAL_INT16(5100, h.at(40, 0).temperatureCenti);
}

void test_smaller_ring_and_refused_files() {
  const std::string file = filled(20, 20).serialize(kEpoch, 19 * kSlot + 10);
  ReadingHistory small;
  small.begin(4);
  TEST_ASSERT_TRUE(small.restore(file, kEpoch, 10));
  TEST_ASSERT_EQUAL_UINT32(4, small.length(10));

  ReadingHistory h;
  h.begin(20);
  TEST_ASSERT_FALSE(h.restore("", kEpoch, 10));
  TEST_ASSERT_FALSE(h.restore(file, kEpoch - 1, 10));  // From the future
  for (size_t cut = 0; cut < file.size(); ++cut) TEST_ASSERT_FALSE(h.restore(file.substr(0, cut), kEpoch, 10));
  for (size_t i = 0; i < file.size(); ++i) {
    std::string bad = file;
    bad[i] = static_cast<char>(bad[i] ^ 0x10);
    TEST_ASSERT_FALSE(h.restore(bad, kEpoch, 10));
  }
  h.setSensorType(SensorType::Dht22);
  TEST_ASSERT_FALSE(h.restore(file, kEpoch, 10));
  TEST_ASSERT_EQUAL_UINT32(0, h.length(10));
}

void test_second_temperature_can_be_below_zero() {
  ReadingHistory h;
  h.begin(4);
  TempStats s;
  s.hasValidReading = true;
  s.currentC = 20.0f;
  h.add(10, s);
  TEST_ASSERT_TRUE(h.toJson(20, 900).find("\"second\":\"\"") != std::string::npos);
  s.hasSecond = true;
  s.secondC = -5.0f;
  h.add(910, s);
  s.secondC = -5.4f;
  h.add(920, s);
  const std::string json = h.toJson(930, 900);
  TEST_ASSERT_TRUE(json.find("\"second\":\"temperature_2\"") != std::string::npos);
  TEST_ASSERT_TRUE(json.find("\"second_deci\":[null,-52]") != std::string::npos);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_happens_without_memory_or_reading);
  RUN_TEST(test_average_per_quarter);
  RUN_TEST(test_outage_is_a_gap_and_old_quarters_disappear);
  RUN_TEST(test_ring_keeps_the_newest);
  RUN_TEST(test_two_years_of_uptime);
  RUN_TEST(test_other_sensor_starts_over);
  RUN_TEST(test_json);
  RUN_TEST(test_restart_keeps_history_at_the_right_time);
  RUN_TEST(test_measurements_after_the_restart_win);
  RUN_TEST(test_smaller_ring_and_refused_files);
  RUN_TEST(test_second_temperature_can_be_below_zero);
  return UNITY_END();
}
