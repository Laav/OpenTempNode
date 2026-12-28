#pragma once

#include <string>

// OTN_STR("text") is a std::string whose characters stay in flash. ESP8266 copies ordinary string
// literals to RAM at boot, where every byte is needed for TLS buffers. Other targets read literals
// from flash (or host memory) directly.
#if defined(OTN_TARGET_ESP8266)
#include <pgmspace.h>

namespace otn {
inline void assignFromFlash(std::string& target, PGM_P text) {
  target.resize(strlen_P(text));
  memcpy_P(&target[0], text, target.size());
}
inline std::string stringFromFlash(PGM_P text) {
  std::string out;
  assignFromFlash(out, text);
  return out;
}
}  // namespace otn
#define OTN_STR(text) (::otn::stringFromFlash(PSTR(text)))
// Same as target = OTN_STR(text), without a temporary on the small ESP8266 stack.
#define OTN_ASSIGN(target, text) (::otn::assignFromFlash((target), PSTR(text)))
#else
#define OTN_STR(text) (std::string(text))
#define OTN_ASSIGN(target, text) ((target) = (text))
#endif
