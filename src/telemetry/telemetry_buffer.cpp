#include "telemetry/telemetry_buffer.h"

#include <cmath>
#include <new>

#include "security/hmac_helper.h"

namespace otn {

namespace {

constexpr char kMagic[] = "OTNBUF1";  // 7 characters
constexpr size_t kMagicLen = 7;
constexpr size_t kRecordBytes = 13;
constexpr size_t kChecksumLen = 64;
// Sensor type of a record that holds the number of lost measurements. Older versions skip it.
constexpr uint8_t kLostRecord = 0xFF;
// A DS18B20 has no pressure: its field holds the second temperature, marked by this bit. Older
// versions ignore it.
constexpr uint32_t kSecondTemperatureFlag = 0x10000;

void putLe(std::string& out, uint32_t v, size_t bytes) {
  for (size_t i = 0; i < bytes; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

uint32_t getLe(const char* p, size_t bytes) {
  uint32_t v = 0;
  for (size_t i = 0; i < bytes; ++i) v |= static_cast<uint32_t>(static_cast<uint8_t>(p[i])) << (8 * i);
  return v;
}

}  // namespace

TelemetrySample makeTelemetrySample(const TempStats& stats, SensorType type) {
  TelemetrySample s;
  s.epoch = stats.lastValidEpoch;
  s.uptimeSec = stats.lastValidUptimeSec;
  s.temperatureCenti = static_cast<int16_t>(std::lround(stats.currentC * 100.0f));
  if (stats.hasHumidity) s.humidityDeci = static_cast<uint16_t>(std::lround(std::fmax(stats.humidityPct, 0.0f) * 10.0f));
  if (stats.hasPressure) s.pressurePa = static_cast<uint32_t>(std::lround(std::fmax(stats.pressurePa, 0.0f)));
  if (stats.hasSecond) s.temperature2Centi = static_cast<int16_t>(std::lround(stats.secondC * 100.0f));
  s.sensorType = type;
  return s;
}

bool TelemetryBuffer::enable(size_t capacity) {
  if (samples_) return true;
  if (capacity == 0) return false;
  samples_.reset(new (std::nothrow) TelemetrySample[capacity]);
  if (!samples_) return false;
  capacity_ = capacity;
  head_ = 0;
  count_ = 0;
  return true;
}

void TelemetryBuffer::disable() {
  clear();
  samples_.reset();
  capacity_ = 0;
}

void TelemetryBuffer::clear() {
  frontSeq_ += static_cast<uint32_t>(count_);
  count_ = 0;
}

void TelemetryBuffer::push(const TelemetrySample& sample) {
  if (!samples_) return;
  if (count_ == capacity_) {
    pop(frontSeq_);
    ++dropped_;
  }
  at(count_) = sample;
  ++count_;
}

bool TelemetryBuffer::front(TelemetrySample& out, uint32_t& outSeq) const {
  if (count_ == 0) return false;
  out = at(0);
  outSeq = frontSeq_;
  return true;
}

void TelemetryBuffer::pop(uint32_t seq) {
  if (count_ == 0 || seq != frontSeq_) return;
  head_ = (head_ + 1) % capacity_;
  --count_;
  ++frontSeq_;
}

void TelemetryBuffer::resolveEpoch(TelemetrySample& s, uint32_t nowEpoch, uint32_t nowUptimeSec) {
  if (s.epoch == 0 && nowUptimeSec >= s.uptimeSec) s.epoch = nowEpoch - (nowUptimeSec - s.uptimeSec);
}

void TelemetryBuffer::resolveEpochs(uint32_t nowEpoch, uint32_t nowUptimeSec) {
  for (size_t i = 0; i < count_; ++i) resolveEpoch(at(i), nowEpoch, nowUptimeSec);
}

size_t TelemetryBuffer::countWithoutTime() const {
  size_t n = 0;
  for (size_t i = 0; i < count_; ++i) n += at(i).epoch == 0 ? 1 : 0;
  return n;
}

std::string TelemetryBuffer::serialize(const std::string& deviceId) const {
  std::string body;
  for (size_t i = 0; i < count_; ++i) {
    const TelemetrySample& s = at(i);
    if (s.epoch == 0) continue;
    putLe(body, s.epoch, 4);
    putLe(body, s.temperature2Centi == TelemetrySample::kNoTemperature
                    ? s.pressurePa
                    : kSecondTemperatureFlag | static_cast<uint16_t>(s.temperature2Centi), 4);
    putLe(body, static_cast<uint16_t>(s.temperatureCenti), 2);
    putLe(body, s.humidityDeci, 2);
    putLe(body, static_cast<uint8_t>(s.sensorType), 1);
  }
  const uint32_t lost = static_cast<uint32_t>(countWithoutTime());
  if (lost > 0) {
    putLe(body, lost, 4);
    putLe(body, 0, 4);
    putLe(body, 0, 4);
    putLe(body, kLostRecord, 1);
  }
  if (body.empty()) return "";
  return std::string(kMagic) + security::sha256Hex(deviceId + "\n" + body) + body;
}

bool TelemetryBuffer::restore(const std::string& data, const std::string& deviceId) {
  const size_t header = kMagicLen + kChecksumLen;
  if (!samples_ || data.size() <= header || data.compare(0, kMagicLen, kMagic) != 0) return false;
  const std::string body = data.substr(header);
  if (body.size() % kRecordBytes != 0 ||
      security::sha256Hex(deviceId + "\n" + body) != data.substr(kMagicLen, kChecksumLen)) {
    return false;
  }
  for (size_t off = 0; off < body.size(); off += kRecordBytes) {
    const char* p = body.data() + off;
    if (getLe(p + 12, 1) == kLostRecord) {
      dropped_ += getLe(p, 4);
      continue;
    }
    if (getLe(p + 12, 1) > static_cast<uint32_t>(SensorType::Bmp280)) continue;
    TelemetrySample s;
    s.epoch = getLe(p, 4);
    s.pressurePa = getLe(p + 4, 4);
    s.temperatureCenti = static_cast<int16_t>(getLe(p + 8, 2));
    s.humidityDeci = static_cast<uint16_t>(getLe(p + 10, 2));
    s.sensorType = static_cast<SensorType>(getLe(p + 12, 1));
    if (s.sensorType == SensorType::Ds18b20 && (s.pressurePa & kSecondTemperatureFlag)) {
      s.temperature2Centi = static_cast<int16_t>(s.pressurePa & 0xFFFF);
      s.pressurePa = 0;
    }
    push(s);
  }
  return true;
}

}  // namespace otn
