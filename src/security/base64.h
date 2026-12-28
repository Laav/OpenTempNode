#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace otn {
namespace security {

// Strict RFC 4648 Base64 decoder (rejects whitespace, invalid characters, bad padding).
bool decodeBase64Strict(const std::string& input, std::vector<uint8_t>& out);

}  // namespace security
}  // namespace otn
