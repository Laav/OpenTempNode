#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace otn {
namespace hal {

// Reads `length` body bytes from a network client into `out`, keeping at most `maxKeep` of them.
// Returns the number of bytes received; fewer than `length` means closed early or timed out.
//
// ESP8266: WiFiClient::available() looks at the receive buffer first and yields to the network stack
// afterwards. When the last data and the server's close arrive during that yield, it still returns 0
// while connected() is already false. HTTPClient::writeToStream() then gives up with an empty body
// (code -10). Data can never follow a close, so one more look after the close is conclusive.
//
// Client: int available(), connected(), int read(uint8_t*, size_t).
// Env: uint32_t nowMs(), void idle() (called while waiting, must let the network stack run).
template <typename Client, typename Env>
size_t readHttpBody(Client& client, size_t length, size_t maxKeep, uint32_t timeoutMs, Env& env,
                    std::string& out) {
  constexpr size_t kChunk = 256;
  std::unique_ptr<uint8_t[]> buf(new uint8_t[kChunk]);
  size_t received = 0;
  uint32_t lastProgress = env.nowMs();
  while (received < length) {
    int avail = client.available();
    if (avail <= 0) {
      if (!client.connected()) {
        avail = client.available();
        if (avail <= 0) break;
      } else if (env.nowMs() - lastProgress >= timeoutMs) {
        break;
      }
    }
    int got = 0;
    if (avail > 0) {
      got = client.read(buf.get(), std::min({static_cast<size_t>(avail), kChunk, length - received}));
    }
    if (got <= 0) {
      if (env.nowMs() - lastProgress >= timeoutMs) break;
      env.idle();
      continue;
    }
    const size_t n = static_cast<size_t>(got);
    if (out.size() < maxKeep) {
      out.append(reinterpret_cast<const char*>(buf.get()), std::min(n, maxKeep - out.size()));
    }
    received += n;
    lastProgress = env.nowMs();
  }
  return received;
}

}  // namespace hal
}  // namespace otn
