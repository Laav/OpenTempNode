#include "sensors/reading_history.h"

#include <algorithm>
#include <cmath>
#include <new>

#include "security/hmac_helper.h"

namespace otn {

namespace {

constexpr char kHistoryMagic[] = "OTNHIS1";  // 7 characters
constexpr size_t kHistoryMagicLen = 7;
constexpr size_t kHistoryChecksumLen = 64;
constexpr size_t kPrefixLen = kHistoryMagicLen + kHistoryChecksumLen;
constexpr size_t kInfoLen = 7;  // Time of saving (4), age of the newest quarter (2), sensor type (1)
constexpr size_t kPointLen = 4;

void putHistoryLe(std::string& out, uint32_t v, size_t bytes) {
  for (size_t i = 0; i < bytes; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

uint32_t getHistoryLe(const char* p, size_t bytes) {
  uint32_t v = 0;
  for (size_t i = 0; i < bytes; ++i) v |= static_cast<uint32_t>(static_cast<uint8_t>(p[i])) << (8 * i);
  return v;
}

}  // namespace

bool ReadingHistory::begin(size_t capacity) {
  if (points_) return true;
  if (capacity == 0) return false;
  points_.reset(new (std::nothrow) Point[capacity]);
  if (!points_) return false;
  capacity_ = capacity;
  clear();
  return true;
}

void ReadingHistory::clear() {
  std::fill(points_.get(), points_.get() + capacity_, Point{});
  newest_ = slotOf(0);
  temperatureSum_ = 0;
  secondSum_ = 0;
  samples_ = 0;
  secondSamples_ = 0;
}

void ReadingHistory::setSensorType(SensorType type) {
  if (type == type_) return;
  type_ = type;
  clear();
}

void ReadingHistory::advance(uint32_t slot) {
  if (slot <= newest_) return;
  const uint32_t steps = std::min<uint32_t>(slot - newest_, static_cast<uint32_t>(capacity_));
  for (uint32_t i = 0; i < steps; ++i) points_[(slot - i) % capacity_] = Point{};
  newest_ = slot;
  temperatureSum_ = 0;
  secondSum_ = 0;
  samples_ = 0;
  secondSamples_ = 0;
}

void ReadingHistory::add(uint32_t uptimeSec, const TempStats& stats) {
  if (!points_ || !stats.hasValidReading) return;
  const uint32_t slot = slotOf(uptimeSec);
  if (slot < newest_) return;
  advance(slot);
  if (samples_ == UINT16_MAX) return;
  Point& p = points_[slot % capacity_];
  temperatureSum_ += static_cast<int32_t>(std::lround(stats.currentC * 100.0f));
  ++samples_;
  p.temperatureCenti = static_cast<int16_t>(std::lround(static_cast<float>(temperatureSum_) / samples_));
  if (stats.hasHumidity || stats.hasPressure || stats.hasSecond) {
    // 0.1 % and 0.1 hPa (= 10 Pa) both fit in 16 bits
    // A BME280 has both; the course shows the pressure, as for a BMP280
    const float tenths = stats.hasPressure   ? stats.pressurePa / 10.0f
                         : stats.hasHumidity ? stats.humidityPct * 10.0f
                                             : stats.secondC * 10.0f + kSecondOffset;
    secondSum_ += static_cast<uint32_t>(std::lround(std::min(std::max(tenths, 0.0f), 65534.0f)));
    ++secondSamples_;
    p.second = static_cast<uint16_t>((secondSum_ + secondSamples_ / 2U) / secondSamples_);
  }
}

ReadingHistory::Point ReadingHistory::at(uint32_t uptimeSec, size_t back) const {
  if (!points_ || back >= capacity_) return Point{};
  const uint32_t slot = slotOf(uptimeSec) - static_cast<uint32_t>(back);
  if (slot > newest_ || newest_ - slot >= capacity_) return Point{};
  return points_[slot % capacity_];
}

size_t ReadingHistory::length(uint32_t uptimeSec) const {
  size_t n = capacity_;
  while (n > 0 && at(uptimeSec, n - 1).empty()) --n;
  return n;
}

std::string ReadingHistory::toJson(uint32_t uptimeSec, uint32_t intervalSec) const {
  const size_t n = length(uptimeSec);
  const bool humidity = type_ == SensorType::Dht22;
  const bool temperature = type_ == SensorType::Ds18b20;
  bool hasSecond = !temperature;
  for (size_t i = 0; i < n && !hasSecond; ++i) hasSecond = at(uptimeSec, i).second != kNoSecond;
  std::string out;
  // Reserved once: growing step by step would need twice the memory on ESP8266
  out.reserve(160 + n * (hasSecond ? 12 : 6));
  out += "{\"slot_sec\":" + std::to_string(kSlotSec) + ",\"capacity\":" + std::to_string(capacity_) +
         ",\"interval_sec\":" + std::to_string(intervalSec) +
         ",\"current_slot_age_sec\":" + std::to_string(uptimeSec % kSlotSec) + ",\"second\":\"";
  out += !hasSecond ? "" : humidity ? "humidity" : temperature ? "temperature_2" : "pressure";
  out += "\",\"temp_centi\":[";
  for (size_t i = n; i-- > 0;) {
    const Point p = at(uptimeSec, i);
    out += p.empty() ? std::string("null") : std::to_string(p.temperatureCenti);
    if (i > 0) out += ',';
  }
  out += "],\"second_deci\":[";
  for (size_t i = hasSecond ? n : 0; i-- > 0;) {
    const Point p = at(uptimeSec, i);
    out += p.second == kNoSecond ? std::string("null") : std::to_string(p.second - (temperature ? kSecondOffset : 0));
    if (i > 0) out += ',';
  }
  out += "]}";
  return out;
}

std::string ReadingHistory::serialize(uint32_t nowEpoch, uint32_t uptimeSec) const {
  const size_t n = length(uptimeSec);
  if (n == 0) return "";
  std::string body;
  body.reserve(kInfoLen + n * kPointLen);
  putHistoryLe(body, nowEpoch, 4);
  putHistoryLe(body, uptimeSec % kSlotSec, 2);
  putHistoryLe(body, static_cast<uint8_t>(type_), 1);
  for (size_t back = 0; back < n; ++back) {
    const Point p = at(uptimeSec, back);
    putHistoryLe(body, static_cast<uint16_t>(p.temperatureCenti), 2);
    putHistoryLe(body, p.second, 2);
  }
  return std::string(kHistoryMagic) + security::sha256Hex(body) + body;
}

bool ReadingHistory::restore(const std::string& data, uint32_t nowEpoch, uint32_t uptimeSec) {
  if (!points_ || data.size() < kPrefixLen + kInfoLen || data.compare(0, kHistoryMagicLen, kHistoryMagic) != 0) {
    return false;
  }
  const std::string body = data.substr(kPrefixLen);
  if ((body.size() - kInfoLen) % kPointLen != 0 ||
      security::sha256Hex(body) != data.substr(kHistoryMagicLen, kHistoryChecksumLen)) {
    return false;
  }
  const uint32_t savedEpoch = getHistoryLe(body.data(), 4);
  if (getHistoryLe(body.data() + 6, 1) != static_cast<uint32_t>(type_) || savedEpoch > nowEpoch) return false;
  const uint32_t elapsed = nowEpoch - savedEpoch;
  if (elapsed >= capacity_ * kSlotSec) return true;  // Valid, but all of it is too old

  const uint32_t current = slotOf(uptimeSec);
  advance(current);
  // Distance between the start of the newest saved quarter and that of the current one, rounded
  const int32_t ageSec = static_cast<int32_t>(elapsed + getHistoryLe(body.data() + 4, 2)) -
                         static_cast<int32_t>(uptimeSec % kSlotSec);
  const int32_t half = static_cast<int32_t>(kSlotSec / 2);
  const size_t shift = ageSec <= 0 ? 0 : static_cast<size_t>((ageSec + half) / static_cast<int32_t>(kSlotSec));
  const size_t count = (body.size() - kInfoLen) / kPointLen;
  for (size_t i = 0; i < count && i + shift < capacity_; ++i) {
    const char* p = body.data() + kInfoLen + i * kPointLen;
    Point saved;
    saved.temperatureCenti = static_cast<int16_t>(getHistoryLe(p, 2));
    saved.second = static_cast<uint16_t>(getHistoryLe(p + 2, 2));
    const size_t back = i + shift;
    Point& target = points_[(current - static_cast<uint32_t>(back)) % capacity_];
    if (target.empty()) target = saved;
  }
  return true;
}

}  // namespace otn
