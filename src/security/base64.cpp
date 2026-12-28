#include "security/base64.h"

namespace otn {
namespace security {

namespace {

int base64CharValue(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return (c - 'a') + 26;
  if (c >= '0' && c <= '9') return (c - '0') + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

}  // namespace

bool decodeBase64Strict(const std::string& input, std::vector<uint8_t>& out) {
  out.clear();
  if (input.empty() || (input.size() % 4) != 0) return false;

  const size_t n = input.size();
  out.reserve((n / 4) * 3);

  for (size_t i = 0; i < n; i += 4) {
    const char c0 = input[i];
    const char c1 = input[i + 1];
    const char c2 = input[i + 2];
    const char c3 = input[i + 3];

    const int v0 = base64CharValue(c0);
    const int v1 = base64CharValue(c1);
    if (v0 < 0 || v1 < 0) return false;

    const bool pad2 = (c2 == '=');
    const bool pad3 = (c3 == '=');
    if (pad2 && !pad3) return false;
    if ((pad2 || pad3) && (i + 4 != n)) return false;

    const int v2 = pad2 ? 0 : base64CharValue(c2);
    const int v3 = pad3 ? 0 : base64CharValue(c3);
    if (v2 < 0 || v3 < 0) return false;

    out.push_back(static_cast<uint8_t>((v0 << 2) | (v1 >> 4)));
    if (!pad2) {
      out.push_back(static_cast<uint8_t>(((v1 & 0x0F) << 4) | (v2 >> 2)));
    } else if ((v1 & 0x0F) != 0) {
      // Non-canonical trailing pad bits.
      out.clear();
      return false;
    }
    if (!pad3) {
      out.push_back(static_cast<uint8_t>(((v2 & 0x03) << 6) | v3));
    } else if (!pad2 && (v2 & 0x03) != 0) {
      // Non-canonical trailing pad bits.
      out.clear();
      return false;
    }
  }
  return true;
}

}  // namespace security
}  // namespace otn
