#include <string>

#include <unity.h>

#include "telemetry/telemetry_buffer.h"

using namespace otn;

namespace {
TelemetrySample sampleAt(uint32_t epoch, int16_t centi = 2150, uint32_t uptime = 0) {
  TelemetrySample s;
  s.epoch = epoch;
  s.uptimeSec = uptime;
  s.temperatureCenti = centi;
  return s;
}
}  // namespace

void test_sample_from_stats() {
  TempStats st;
  st.currentC = -10.126f;
  st.hasHumidity = true;
  st.humidityPct = 55.55f;
  st.hasPressure = true;
  st.pressurePa = 101325.4f;
  st.lastValidEpoch = 1800000000UL;
  st.lastValidUptimeSec = 42;
  const TelemetrySample s = makeTelemetrySample(st, SensorType::Bmp280);
  TEST_ASSERT_EQUAL_INT16(-1013, s.temperatureCenti);
  TEST_ASSERT_UINT16_WITHIN(1, 555, s.humidityDeci);
  TEST_ASSERT_EQUAL_UINT32(101325, s.pressurePa);
  TEST_ASSERT_EQUAL_UINT32(1800000000UL, s.epoch);
  TEST_ASSERT_EQUAL_UINT32(42, s.uptimeSec);
  TEST_ASSERT_LESS_OR_EQUAL(20, sizeof(TelemetrySample));
}

void test_disabled_buffer_keeps_nothing() {
  TelemetryBuffer b;
  b.push(sampleAt(1));
  TEST_ASSERT_EQUAL_UINT32(0, b.size());
  TelemetrySample s;
  uint32_t seq = 0;
  TEST_ASSERT_FALSE(b.front(s, seq));
  TEST_ASSERT_FALSE(b.enable(0));
}

void test_full_buffer_drops_oldest_and_counts() {
  TelemetryBuffer b;
  TEST_ASSERT_TRUE(b.enable(4));
  for (uint32_t i = 1; i <= 10; ++i) b.push(sampleAt(i));
  TEST_ASSERT_EQUAL_UINT32(4, b.size());
  TEST_ASSERT_EQUAL_UINT32(6, b.droppedCount());
  TelemetrySample s;
  uint32_t seq = 0;
  for (uint32_t expected = 7; expected <= 10; ++expected) {
    TEST_ASSERT_TRUE(b.front(s, seq));
    TEST_ASSERT_EQUAL_UINT32(expected, s.epoch);
    b.pop(seq);
  }
  TEST_ASSERT_EQUAL_UINT32(0, b.size());
}

void test_pop_ignores_sample_that_was_pushed_out() {
  TelemetryBuffer b;
  b.enable(2);
  b.push(sampleAt(1));
  b.push(sampleAt(2));
  TelemetrySample s;
  uint32_t seq = 0;
  b.front(s, seq);      // Transfer of sample 1 starts
  b.push(sampleAt(3));  // Sample 1 is pushed out while it is under way
  b.pop(seq);
  TEST_ASSERT_EQUAL_UINT32(2, b.size());
  b.front(s, seq);
  TEST_ASSERT_EQUAL_UINT32(2, s.epoch);
  b.clear();
  b.push(sampleAt(4));
  b.pop(seq);  // Sequence from before clear()
  TEST_ASSERT_EQUAL_UINT32(1, b.size());
}

void test_time_is_filled_in_once() {
  TelemetryBuffer b;
  b.enable(4);
  b.push(sampleAt(0, 2000, 100));
  b.push(sampleAt(0, 2100, 160));
  b.resolveEpochs(1800000200UL, 300);
  b.resolveEpochs(1800009999UL, 300);  // A later clock correction does not change the timestamp
  TelemetrySample s;
  uint32_t seq = 0;
  b.front(s, seq);
  TEST_ASSERT_EQUAL_UINT32(1800000000UL, s.epoch);
  b.pop(seq);
  b.front(s, seq);
  TEST_ASSERT_EQUAL_UINT32(1800000060UL, s.epoch);
}

void test_snapshot_round_trip() {
  TelemetryBuffer a;
  a.enable(4);
  TelemetrySample full = sampleAt(1800000001UL, -1234, 9);
  full.humidityDeci = 501;
  full.pressurePa = 101325;
  full.sensorType = SensorType::Bmp280;
  a.push(sampleAt(5));
  a.push(sampleAt(6));
  a.push(sampleAt(7));
  a.push(full);
  a.push(sampleAt(0, 2000, 10));  // Time unknown: not kept
  const std::string data = a.serialize("sensor-1");

  TelemetryBuffer b;
  TEST_ASSERT_FALSE(b.restore(data, "sensor-1"));  // Disabled
  b.enable(2);
  TEST_ASSERT_TRUE(b.restore(data, "sensor-1"));  // Smaller buffer keeps the newest
  TEST_ASSERT_EQUAL_UINT32(2, b.size());
  TelemetrySample s;
  uint32_t seq = 0;
  b.front(s, seq);
  TEST_ASSERT_EQUAL_UINT32(7, s.epoch);
  b.pop(seq);
  b.front(s, seq);
  TEST_ASSERT_EQUAL_UINT32(1800000001UL, s.epoch);
  TEST_ASSERT_EQUAL_INT16(-1234, s.temperatureCenti);
  TEST_ASSERT_EQUAL_UINT16(501, s.humidityDeci);
  TEST_ASSERT_EQUAL_UINT32(101325, s.pressurePa);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(SensorType::Bmp280), static_cast<int>(s.sensorType));
  TEST_ASSERT_EQUAL_UINT32(0, s.uptimeSec);
}

void test_snapshot_rejects_damage_and_other_device() {
  TelemetryBuffer a;
  a.enable(4);
  TEST_ASSERT_EQUAL_STRING("", a.serialize("x").c_str());
  a.push(sampleAt(1800000001UL));
  const std::string data = a.serialize("sensor-1");
  TelemetryBuffer b;
  b.enable(4);
  TEST_ASSERT_FALSE(b.restore(data, "sensor-2"));
  TEST_ASSERT_FALSE(b.restore("", "sensor-1"));
  for (size_t i = 0; i < data.size(); ++i) {
    std::string bad = data;
    bad[i] = static_cast<char>(bad[i] ^ 0x01);
    TEST_ASSERT_FALSE(b.restore(bad, "sensor-1"));
    TEST_ASSERT_FALSE(b.restore(data.substr(0, i), "sensor-1"));
  }
  TEST_ASSERT_EQUAL_UINT32(0, b.size());
}

void test_week_long_outage_stays_bounded_and_ordered() {
  // One measurement per minute for a week, one hour of delivery afterwards.
  TelemetryBuffer b;
  b.enable(288);
  const uint32_t start = 1800000000UL;
  for (uint32_t i = 0; i < 7UL * 1440UL; ++i) b.push(sampleAt(start + i * 60UL));
  TEST_ASSERT_EQUAL_UINT32(288, b.size());
  TEST_ASSERT_EQUAL_UINT32(7UL * 1440UL - 288UL, b.droppedCount());
  uint32_t previous = 0;
  TelemetrySample s;
  uint32_t seq = 0;
  while (b.front(s, seq)) {
    TEST_ASSERT_TRUE(s.epoch > previous);
    previous = s.epoch;
    b.pop(seq);
  }
  TEST_ASSERT_EQUAL_UINT32(start + (7UL * 1440UL - 1UL) * 60UL, previous);
}

void setUp() {}
void tearDown() {}

void test_lost_measurements_are_counted_in_the_file() {
  TelemetryBuffer a;
  a.enable(4);
  TelemetrySample known;
  known.epoch = 1800000000UL;
  TelemetrySample unknown;
  unknown.uptimeSec = 10;
  a.push(known);
  a.push(unknown);
  a.push(unknown);
  TEST_ASSERT_EQUAL_UINT32(2, a.countWithoutTime());
  TelemetryBuffer b;
  b.enable(4);
  TEST_ASSERT_TRUE(b.restore(a.serialize("id"), "id"));
  TEST_ASSERT_EQUAL_UINT32(1, b.size());
  TEST_ASSERT_EQUAL_UINT32(2, b.droppedCount());
}

void test_second_temperature_survives_a_restart() {
  TempStats stats;
  stats.currentC = 20.0f;
  stats.hasSecond = true;
  stats.secondC = -4.5f;
  stats.lastValidEpoch = 1800000000UL;
  TelemetryBuffer a;
  a.enable(4);
  a.push(makeTelemetrySample(stats, SensorType::Ds18b20));
  stats.hasSecond = false;
  a.push(makeTelemetrySample(stats, SensorType::Ds18b20));
  TelemetryBuffer b;
  b.enable(4);
  TEST_ASSERT_TRUE(b.restore(a.serialize("id"), "id"));
  TelemetrySample s;
  uint32_t seq = 0;
  TEST_ASSERT_TRUE(b.front(s, seq));
  TEST_ASSERT_EQUAL_INT(-450, s.temperature2Centi);
  TEST_ASSERT_EQUAL_UINT32(0, s.pressurePa);
  b.pop(seq);
  TEST_ASSERT_TRUE(b.front(s, seq));
  TEST_ASSERT_EQUAL_INT(TelemetrySample::kNoTemperature, s.temperature2Centi);
  TEST_ASSERT_LESS_OR_EQUAL(20, sizeof(TelemetrySample));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sample_from_stats);
  RUN_TEST(test_disabled_buffer_keeps_nothing);
  RUN_TEST(test_full_buffer_drops_oldest_and_counts);
  RUN_TEST(test_pop_ignores_sample_that_was_pushed_out);
  RUN_TEST(test_time_is_filled_in_once);
  RUN_TEST(test_snapshot_round_trip);
  RUN_TEST(test_snapshot_rejects_damage_and_other_device);
  RUN_TEST(test_week_long_outage_stays_bounded_and_ordered);
  RUN_TEST(test_lost_measurements_are_counted_in_the_file);
  RUN_TEST(test_second_temperature_survives_a_restart);
  return UNITY_END();
}
