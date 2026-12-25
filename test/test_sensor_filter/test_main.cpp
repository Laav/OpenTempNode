#include <cmath>
#include <unity.h>

#include "sensors/temp_filter.h"

using namespace otn;

void test_valid_temperature() {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::Ok),
                        static_cast<int>(validateDs18b20MilliC(11440, false)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::Ok),
                        static_cast<int>(validateDs18b20MilliC(-12500, false)));
}

void test_rejects_disconnect_and_out_of_range() {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateDs18b20MilliC(-127000, true)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateDs18b20MilliC(130000, true)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateDs18b20MilliC(-60000, true)));
}

void test_rejects_85c_only_before_first_valid_read() {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::PowerOnResetValue),
                        static_cast<int>(validateDs18b20MilliC(85000, false)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::Ok),
                        static_cast<int>(validateDs18b20MilliC(85000, true)));
}

void test_stats_tracking_min_max_and_errors() {
  TempStats s;
  recordTempResult(s, TempSensorStatus::NotFound, 0, 10, 0);
  TEST_ASSERT_FALSE(s.hasValidReading);
  TEST_ASSERT_EQUAL_UINT32(1, s.errorCount);

  recordTempResult(s, TempSensorStatus::Ok, 12500, 20, 1735700000);
  recordTempResult(s, TempSensorStatus::Ok, 8250, 30, 1735700900);
  recordTempResult(s, TempSensorStatus::Ok, 19000, 40, 1735701800);

  TEST_ASSERT_TRUE(s.hasValidReading);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 19.0f, s.currentC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 8.25f, s.minC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 19.0f, s.maxC);
  TEST_ASSERT_EQUAL_UINT32(3, s.validReadCount);
  TEST_ASSERT_EQUAL_UINT32(1, s.errorCount);
}

void test_dht22_validation_and_humidity_tracking() {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::Ok),
                        static_cast<int>(validateDht22(21.5f, 55.2f)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateDht22(NAN, 50.0f)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateDht22(20.0f, 105.0f)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateDht22(95.0f, 40.0f)));

  TempStats s;
  recordDht22Result(s, TempSensorStatus::Ok, 20.0f, 50.0f, 10, 0);
  recordDht22Result(s, TempSensorStatus::Ok, 22.0f, 62.5f, 20, 0);
  TEST_ASSERT_TRUE(s.hasValidReading);
  TEST_ASSERT_TRUE(s.hasHumidity);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 62.5f, s.humidityPct);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, s.humidityMinPct);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 62.5f, s.humidityMaxPct);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_valid_temperature);
  RUN_TEST(test_rejects_disconnect_and_out_of_range);
  RUN_TEST(test_rejects_85c_only_before_first_valid_read);
  RUN_TEST(test_stats_tracking_min_max_and_errors);
  RUN_TEST(test_dht22_validation_and_humidity_tracking);
  return UNITY_END();
}
