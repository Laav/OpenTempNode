// Regression test for "Ongeldige manifest JSON" on ESP8266 (OTN-1.5.1 and OTN-1.5.2): the response
// body stayed empty because the receiving stream reported no free space.
#include <algorithm>
#include <string>

#include <unity.h>

#include "hal/bounded_string_stream.h"
#include "hal/http_body_reader.h"

using otn::hal::BoundedStringStream;

namespace {

struct CopyResult {
  size_t written = 0;
  uint32_t idleRounds = 0;  // Rounds without progress; the real core waits for its time-out here
};

// Same decisions as Stream::SendGenericPeekBuffer() in the ESP8266 core.
CopyResult coreCopy(const std::string& body, Stream& to, size_t packet = 536) {
  CopyResult r;
  while (r.written < body.size()) {
    size_t w = static_cast<size_t>(to.availableForWrite());
    if (w == 0 && !to.outputCanTimeout()) break;
    w = std::min({w, packet, body.size() - r.written});
    if (w > 0) w = to.write(reinterpret_cast<const uint8_t*>(body.data()) + r.written, w);
    r.written += w;
    if (w == 0 && ++r.idleRounds >= 100) break;
  }
  return r;
}

// Network client with the behaviour of WiFiClient in ESP8266 core 3.1.2: packets are only processed
// during a yield, and available() yields after it found an empty buffer but still returns that 0.
struct CoreClient {
  std::string incoming;      // Arrives in one yield, together with the close when closeWithData
  uint32_t yieldsUntilData = 0;
  bool closeWithData = true;
  std::string buffer;
  bool open = true;
  uint32_t clock = 0;

  void yieldToNetwork() {
    ++clock;
    if (yieldsUntilData > 0 && --yieldsUntilData > 0) return;
    buffer += incoming;
    incoming.clear();
    if (closeWithData) open = false;
  }
  int available() {
    const int result = static_cast<int>(buffer.size());
    if (result == 0) yieldToNetwork();
    return result;
  }
  bool connected() { return open; }
  int read(uint8_t* out, size_t size) {
    const size_t n = std::min(size, buffer.size());
    std::copy(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(n), out);
    buffer.erase(0, n);
    return static_cast<int>(n);
  }
  // Env
  uint32_t nowMs() const { return clock; }
  void idle() { yieldToNetwork(); }
};

// The end-of-input decision of Stream::SendGenericPeekBuffer(): empty and not connected means done.
size_t coreReceive(CoreClient& c, size_t length) {
  size_t got = 0;
  uint8_t tmp[256];
  while (got < length) {
    const int avail = c.available();
    if (avail == 0 && !c.connected()) break;
    if (avail > 0) got += static_cast<size_t>(c.read(tmp, sizeof(tmp)));
  }
  return got;
}

}  // namespace

// OTN-1.5.3 on a real NodeMCU: "Antwoord onvolledig ontvangen (0 B, code -10)".
void test_body_that_arrives_together_with_the_close() {
  const std::string body(928, 'x');
  for (uint32_t yields = 1; yields <= 6; ++yields) {
    CoreClient c;
    c.incoming = body;
    c.yieldsUntilData = yields;
    std::string out;
    TEST_ASSERT_EQUAL_UINT32(928, otn::hal::readHttpBody(c, 928, 4096, 1000, c, out));
    TEST_ASSERT_TRUE(out == body);
  }
  CoreClient c;
  c.incoming = body;
  c.yieldsUntilData = 1;
  TEST_ASSERT_EQUAL_UINT32(0, coreReceive(c, 928));  // The core loses the body in this situation
}

void test_reader_reports_early_close_and_time_out() {
  CoreClient closed;
  closed.incoming = std::string(100, 'x');
  std::string out;
  TEST_ASSERT_EQUAL_UINT32(100, otn::hal::readHttpBody(closed, 928, 4096, 1000, closed, out));

  CoreClient silent;
  silent.closeWithData = false;
  out.clear();
  TEST_ASSERT_EQUAL_UINT32(0, otn::hal::readHttpBody(silent, 928, 4096, 1000, silent, out));
  TEST_ASSERT_UINT32_WITHIN(5, 1000, silent.clock);
}

void test_reader_keeps_a_preview_and_stops_at_the_length() {
  CoreClient c;
  c.incoming = std::string(512, 'a') + std::string(1000, 'b') + "next";
  std::string out;
  TEST_ASSERT_EQUAL_UINT32(1512, otn::hal::readHttpBody(c, 1512, 512, 1000, c, out));
  TEST_ASSERT_TRUE(out == std::string(512, 'a'));
  TEST_ASSERT_TRUE(c.buffer == "next");
}

void test_body_arrives_complete_and_without_waiting() {
  const std::string body(3000, 'x');
  std::string out;
  BoundedStringStream sink(out, 4096, true);
  const CopyResult r = coreCopy(body, sink);
  TEST_ASSERT_EQUAL_UINT32(0, r.idleRounds);
  TEST_ASSERT_TRUE(out == body);
  TEST_ASSERT_FALSE(sink.failed());
}

void test_exact_limit_is_accepted_and_one_more_is_refused() {
  std::string out;
  BoundedStringStream exact(out, 1000, true);
  coreCopy(std::string(1000, 'x'), exact);
  TEST_ASSERT_FALSE(exact.failed());
  TEST_ASSERT_EQUAL_UINT32(1000, out.size());

  out.clear();
  BoundedStringStream over(out, 1000, true);
  const CopyResult r = coreCopy(std::string(1001, 'x'), over);
  TEST_ASSERT_TRUE(over.failed());
  TEST_ASSERT_EQUAL_UINT32(0, out.size());
  TEST_ASSERT_LESS_OR_EQUAL(1, r.idleRounds);  // Stops at once
}

void test_preview_keeps_the_start_and_drains_the_rest() {
  std::string out;
  BoundedStringStream sink(out, 512, false);
  const CopyResult r = coreCopy(std::string(512, 'a') + std::string(5000, 'b'), sink);
  TEST_ASSERT_EQUAL_UINT32(5512, r.written);
  TEST_ASSERT_TRUE(out == std::string(512, 'a'));
  TEST_ASSERT_FALSE(sink.failed());
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_body_that_arrives_together_with_the_close);
  RUN_TEST(test_reader_reports_early_close_and_time_out);
  RUN_TEST(test_reader_keeps_a_preview_and_stops_at_the_length);
  RUN_TEST(test_body_arrives_complete_and_without_waiting);
  RUN_TEST(test_exact_limit_is_accepted_and_one_more_is_refused);
  RUN_TEST(test_preview_keeps_the_start_and_drains_the_rest);
  return UNITY_END();
}
