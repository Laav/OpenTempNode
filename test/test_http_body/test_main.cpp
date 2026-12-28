// Regression test for "Ongeldige manifest JSON" on ESP8266 (OTN-1.5.1 and OTN-1.5.2): the response
// body stayed empty because the receiving stream reported no free space.
#include <algorithm>
#include <string>

#include <unity.h>

#include "hal/bounded_string_stream.h"
#include "hal/http_body_reader.h"
#include "hal/piece_download.h"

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

// HTTPS server and connection as seen by the pull-OTA. Without MFLN the server puts up to 16 KB in a
// record; a record larger than the receive buffer ends the connection without delivering its data.
struct FakeSource {
  std::string file;
  size_t rxBuffer = 2048;
  size_t headerBytes = 900;
  bool ranges = true;
  int forcedStatus = 0;
  size_t totalInHeader = 0;         // 0: the real size
  size_t cutAfter = 0;              // Drops the connection once after this many body bytes
  uint32_t dropEvery = 0;           // Every n-th request gets no response
  uint32_t requests = 0, unclean = 0, waits = 0;
  size_t start = 0, length = 0;
  std::string range;

  otn::hal::PieceResponse request(size_t from, size_t count) {
    otn::hal::PieceResponse r;
    ++requests;
    start = ranges ? from : 0;
    length = ranges ? count : file.size();
    if (dropEvery && requests % dropEvery == 0) return r;
    r.status = forcedStatus ? forcedStatus : (ranges ? 206 : 200);
    r.contentLength = static_cast<long>(length);
    const size_t total = totalInHeader ? totalInHeader : file.size();
    range = "bytes " + std::to_string(start) + "-" + std::to_string(start + length - 1) + "/" +
            std::to_string(total);
    r.contentRange = range.c_str();
    return r;
  }
  template <typename OnData>
  size_t read(size_t want, OnData onData) {
    if (std::min<size_t>(headerBytes + want, 16384) > rxBuffer) return 0;
    size_t got = 0;
    while (got < want) {
      size_t n = std::min<size_t>(256, want - got);
      if (cutAfter && start + got + n > cutAfter) {
        cutAfter = 0;
        break;
      }
      if (!onData(reinterpret_cast<const uint8_t*>(file.data()) + start + got, n)) break;
      got += n;
    }
    return got;
  }
  void finish(bool complete) { unclean += complete ? 0 : 1; }
  void waitBeforeRetry(uint8_t) { ++waits; }
};

std::string testFile(size_t size) {
  std::string f(size, 0);
  for (size_t i = 0; i < size; ++i) f[i] = static_cast<char>((i * 31 + i / 251) & 0xFF);
  return f;
}

struct Download {
  std::string out;
  size_t received = 0;
  int status = 0;
  otn::hal::DownloadResult result;
  Download(FakeSource& s, size_t piece, size_t stopAt = SIZE_MAX) {
    result = otn::hal::downloadInPieces(
        s, s.file.size(), piece,
        [&](const uint8_t* d, size_t n) {
          if (out.size() + n > stopAt) return false;
          out.append(reinterpret_cast<const char*>(d), n);
          return true;
        },
        received, status);
  }
};

}  // namespace

using otn::hal::DownloadResult;

// OTN-1.5.3 and OTN-1.5.4 on a real NodeMCU: "OTA download onvolledig".
void test_small_pieces_fit_where_the_whole_file_does_not() {
  FakeSource whole;
  whole.file = testFile(670179);
  whole.ranges = false;
  Download failed(whole, 1024);
  TEST_ASSERT_TRUE(failed.result == DownloadResult::kIncomplete);
  TEST_ASSERT_EQUAL_UINT32(0, failed.received);

  FakeSource s;
  s.file = testFile(670179);
  Download d(s, 1024);
  TEST_ASSERT_TRUE(d.result == DownloadResult::kOk);
  TEST_ASSERT_TRUE(d.out == s.file);
  TEST_ASSERT_EQUAL_UINT32(0, s.unclean);
}

void test_piece_size_shrinks_until_it_fits() {
  FakeSource s;
  s.file = testFile(50000);
  s.headerBytes = 1300;
  Download d(s, 3072);
  TEST_ASSERT_TRUE(d.result == DownloadResult::kOk);
  TEST_ASSERT_TRUE(d.out == s.file);
}

void test_download_continues_after_interruptions() {
  FakeSource s;
  s.file = testFile(100001);
  s.cutAfter = 50300;
  s.dropEvery = 7;
  Download d(s, 1024);
  TEST_ASSERT_TRUE(d.result == DownloadResult::kOk);
  TEST_ASSERT_TRUE(d.out == s.file);
  TEST_ASSERT_GREATER_THAN_UINT32(1, s.waits);
}

void test_download_gives_up_and_reports_the_reason() {
  FakeSource gone;
  gone.file = testFile(5000);
  gone.forcedStatus = 404;
  Download notFound(gone, 1024);
  TEST_ASSERT_TRUE(notFound.result == DownloadResult::kHttpError);
  TEST_ASSERT_EQUAL_INT(404, notFound.status);
  TEST_ASSERT_EQUAL_UINT32(1, gone.requests);

  FakeSource busy;
  busy.file = testFile(5000);
  busy.forcedStatus = 503;
  Download unavailable(busy, 1024);
  TEST_ASSERT_TRUE(unavailable.result == DownloadResult::kHttpError);
  TEST_ASSERT_EQUAL_UINT32(otn::hal::kMaxFailuresPerPiece, busy.requests);

  FakeSource silent;
  silent.file = testFile(5000);
  silent.dropEvery = 1;
  Download noAnswer(silent, 1024);
  TEST_ASSERT_TRUE(noAnswer.result == DownloadResult::kIncomplete);

  FakeSource replaced;
  replaced.file = testFile(5000);
  replaced.totalInHeader = 5001;
  Download otherFile(replaced, 1024);
  TEST_ASSERT_TRUE(otherFile.result == DownloadResult::kWrongSize);
  TEST_ASSERT_EQUAL_UINT32(0, otherFile.out.size());
}

void test_writer_can_stop_the_download() {
  FakeSource s;
  s.file = testFile(5000);
  Download d(s, 1024, 2000);
  TEST_ASSERT_TRUE(d.result == DownloadResult::kStopped);
  TEST_ASSERT_EQUAL_UINT32(1, s.unclean);
}

void test_server_without_ranges_still_works_when_it_fits() {
  FakeSource s;
  s.file = testFile(100000);
  s.ranges = false;
  s.rxBuffer = 16384;
  Download d(s, 1024);
  TEST_ASSERT_TRUE(d.result == DownloadResult::kOk);
  TEST_ASSERT_TRUE(d.out == s.file);
  TEST_ASSERT_EQUAL_UINT32(1, s.requests);

  FakeSource cut = s;
  cut.cutAfter = 40000;
  Download interrupted(cut, 1024);
  TEST_ASSERT_TRUE(interrupted.result == DownloadResult::kIncomplete);
}

void test_content_range_must_match_exactly() {
  using otn::hal::contentRangeMatches;
  TEST_ASSERT_TRUE(contentRangeMatches("bytes 1024-2047/670179", 1024, 1024, 670179));
  for (const char* bad : {"", "bytes 0-1023/670179", "bytes 1024-2046/670179", "bytes 1024-2047/670180",
                          "bytes 1024-2047/*", "bytes 1024-2047/670179, x", "1024-2047/670179"}) {
    TEST_ASSERT_FALSE(contentRangeMatches(bad, 1024, 1024, 670179));
  }
}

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
  RUN_TEST(test_small_pieces_fit_where_the_whole_file_does_not);
  RUN_TEST(test_piece_size_shrinks_until_it_fits);
  RUN_TEST(test_download_continues_after_interruptions);
  RUN_TEST(test_download_gives_up_and_reports_the_reason);
  RUN_TEST(test_writer_can_stop_the_download);
  RUN_TEST(test_server_without_ranges_still_works_when_it_fits);
  RUN_TEST(test_content_range_must_match_exactly);
  RUN_TEST(test_body_arrives_complete_and_without_waiting);
  RUN_TEST(test_exact_limit_is_accepted_and_one_more_is_refused);
  RUN_TEST(test_preview_keeps_the_start_and_drains_the_rest);
  return UNITY_END();
}
