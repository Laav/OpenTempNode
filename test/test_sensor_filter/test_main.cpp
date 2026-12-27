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

void test_context_aware_85c_rejection_and_confirmation() {
  // Before first valid read: unconfirmed 85 C is rejected as POR.
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::PowerOnResetValue),
                        static_cast<int>(validateDs18b20MilliC(85000, false)));
  // After valid read of 21.5 C: unconfirmed jump to 85 C is rejected as POR glitch.
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::PowerOnResetValue),
                        static_cast<int>(validateDs18b20MilliC(85000, true, 21.5f, false)));
  // After valid read of 21.5 C: retry-confirmed 85 C IS accepted (real hot target).
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::Ok),
                        static_cast<int>(validateDs18b20MilliC(85000, true, 21.5f, true)));
  // Gradual rise near 85 C (e.g. previous 78 C) is accepted even without retry.
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::Ok),
                        static_cast<int>(validateDs18b20MilliC(85000, true, 78.0f, false)));
}

void test_recalculate_calibrated_stats_and_stale_detection() {
  TempStats s;
  recordTempResult(s, TempSensorStatus::Ok, 10000, 100, 0, 0.0f);
  recordTempResult(s, TempSensorStatus::Ok, 20000, 200, 0, 0.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.0f, s.minC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 20.0f, s.maxC);

  recalculateCalibratedStats(s, -2.5f, 0.0f, 0.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 7.5f, s.minC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 17.5f, s.maxC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 17.5f, s.currentC);

  // Fresh reading within 2x interval is not stale.
  TEST_ASSERT_FALSE(isReadingStale(s, 500, 900));
  // Reading older than max(2 * interval, 1800) IS stale.
  TEST_ASSERT_TRUE(isReadingStale(s, 2100, 900));
  // Any sensor error immediately flags last reading as stale.
  s.status = TempSensorStatus::CrcError;
  TEST_ASSERT_TRUE(isReadingStale(s, 205, 900));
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

void test_bmp280_validation_and_pressure_tracking() {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::Ok),
                        static_cast<int>(validateBmp280(19.4f, 101325.0f)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateBmp280(NAN, 101325.0f)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(TempSensorStatus::InvalidValue),
                        static_cast<int>(validateBmp280(20.0f, 12000.0f)));

  TempStats s;
  recordBmp280Result(s, TempSensorStatus::Ok, 18.0f, 101200.0f, 10, 0);
  recordBmp280Result(s, TempSensorStatus::Ok, 20.0f, 101500.0f, 20, 0);
  TEST_ASSERT_TRUE(s.hasValidReading);
  TEST_ASSERT_TRUE(s.hasPressure);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 101500.0f, s.pressurePa);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 101200.0f, s.pressureMinPa);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 101500.0f, s.pressureMaxPa);
}

void test_calibration_offsets_and_invalid_values_never_calibrated() {
  TempStats s;
  // Negative offset: 19.4 - 0.4 = 19.0
  recordTempResult(s, TempSensorStatus::Ok, 19400, 10, 0, -0.4f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 19.4f, s.rawCurrentC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 19.0f, s.currentC);

  // Invalid reading MUST NOT alter currentC or rawCurrentC
  recordTempResult(s, TempSensorStatus::InvalidValue, -127000, 20, 0, 5.0f);
  TEST_ASSERT_EQUAL_UINT32(1, s.validReadCount);
  TEST_ASSERT_EQUAL_UINT32(1, s.errorCount);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 19.0f, s.currentC);

  // Positive offset + humidity clamping on DHT22
  TempStats d;
  recordDht22Result(d, TempSensorStatus::Ok, 20.0f, 98.0f, 10, 0, 1.5f, 5.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 20.0f, d.rawCurrentC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 21.5f, d.currentC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 98.0f, d.rawHumidityPct);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, d.humidityPct);

  // Pressure offset on BMP280 (in hPa -> Pa)
  TempStats b;
  recordBmp280Result(b, TempSensorStatus::Ok, 19.0f, 101300.0f, 10, 0, -0.5f, 2.0f);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 101300.0f, b.rawPressurePa);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 101500.0f, b.pressurePa);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 18.5f, b.currentC);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_valid_temperature);
  RUN_TEST(test_rejects_disconnect_and_out_of_range);
  RUN_TEST(test_context_aware_85c_rejection_and_confirmation);
  RUN_TEST(test_recalculate_calibrated_stats_and_stale_detection);
  RUN_TEST(test_stats_tracking_min_max_and_errors);
  RUN_TEST(test_dht22_validation_and_humidity_tracking);
  RUN_TEST(test_bmp280_validation_and_pressure_tracking);
  RUN_TEST(test_calibration_offsets_and_invalid_values_never_calibrated);
  return UNITY_END();
}
