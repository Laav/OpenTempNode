#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace otn {
namespace hal {

// Downloads a file of known size in pieces (HTTP Range) and continues where it stopped after an
// interruption.
//
// Why pieces on the ESP8266: a TLS record can carry 16 KB and must fit in the receive buffer as a
// whole, but there is only room for a buffer of 2 to 4 KB. A server without Maximum Fragment Length
// support may put a large file in records that are too big, and BearSSL then ends the connection.
// A record is never larger than the response it belongs to, so small responses always fit.

enum class DownloadResult : uint8_t { kOk, kHttpError, kWrongSize, kIncomplete, kStopped };

struct PieceResponse {
  int status = 0;               // HTTP status, or <= 0 when there was no response
  long contentLength = -1;
  const char* contentRange = "";  // Valid until the next request
};

constexpr size_t kMinPieceBytes = 512;
constexpr uint8_t kMaxFailuresPerPiece = 5;

// True for exactly "bytes <start>-<start+length-1>/<total>".
inline bool contentRangeMatches(const char* value, size_t start, size_t length, size_t total) {
  unsigned long first = 0, last = 0, size = 0;
  int end = 0;
  if (std::sscanf(value, "bytes %lu-%lu/%lu%n", &first, &last, &size, &end) != 3) return false;
  return value[end] == '\0' && first == start && last == start + length - 1 && size == total;
}

inline bool isPermanentHttpError(int status) {
  return status >= 300 && status < 500 && status != 408 && status != 429;
}

// Source:
//   PieceResponse request(size_t start, size_t length);
//   size_t read(size_t length, OnData onData);  // As readHttpBodyChunks()
//   void finish(bool complete);  // Not complete: the connection must be closed
//   void waitBeforeRetry(uint8_t failures);
// onData(const uint8_t*, size_t) receives every byte once and in order; false stops the download.
// `received` and `lastStatus` describe where it ended. The caller must verify the content.
template <typename Source, typename OnData>
DownloadResult downloadInPieces(Source& source, size_t total, size_t pieceBytes, OnData onData,
                                size_t& received, int& lastStatus) {
  received = 0;
  lastStatus = 0;
  uint8_t failures = 0;
  while (received < total) {
    size_t want = std::min(std::max(pieceBytes, kMinPieceBytes), total - received);
    const PieceResponse res = source.request(received, want);
    lastStatus = res.status;

    bool usable = false;
    if (res.status == 206) {
      usable = res.contentLength == static_cast<long>(want) &&
               contentRangeMatches(res.contentRange, received, want, total);
      if (!usable) {
        source.finish(false);
        return DownloadResult::kWrongSize;
      }
    } else if (res.status == 200) {
      // The server ignores Range and sends the whole file; that only helps at the start
      if (res.contentLength != static_cast<long>(total)) {
        source.finish(false);
        return DownloadResult::kWrongSize;
      }
      if (received > 0) {
        source.finish(false);
        return DownloadResult::kIncomplete;
      }
      want = total;
      usable = true;
    } else if (isPermanentHttpError(res.status)) {
      source.finish(false);
      return DownloadResult::kHttpError;
    }

    if (usable) {
      bool stopped = false;
      const size_t got = source.read(want, [&](const uint8_t* data, size_t n) {
        stopped = !onData(data, n);
        return !stopped;
      });
      received += got;
      source.finish(got == want && !stopped);
      if (stopped) return DownloadResult::kStopped;
      if (got == want) {
        failures = 0;
        continue;
      }
    } else {
      source.finish(false);
    }

    if (++failures >= kMaxFailuresPerPiece) {
      return res.status > 0 && !usable ? DownloadResult::kHttpError : DownloadResult::kIncomplete;
    }
    // One failure can be an idle connection that the server closed; after that, try smaller pieces
    if (failures > 1) pieceBytes = std::max(pieceBytes / 2, kMinPieceBytes);
    source.waitBeforeRetry(failures);
  }
  return DownloadResult::kOk;
}

}  // namespace hal
}  // namespace otn
