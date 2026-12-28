// Regression test for "Ongeldige manifest JSON" on ESP8266 (OTN-1.5.1 and OTN-1.5.2): the response
// body stayed empty because the receiving stream reported no free space.
#include <algorithm>
#include <string>

#include <unity.h>

#include "hal/bounded_string_stream.h"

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

}  // namespace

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
  RUN_TEST(test_body_arrives_complete_and_without_waiting);
  RUN_TEST(test_exact_limit_is_accepted_and_one_more_is_refused);
  RUN_TEST(test_preview_keeps_the_start_and_drains_the_rest);
  return UNITY_END();
}
