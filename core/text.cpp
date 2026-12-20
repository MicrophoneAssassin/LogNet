#include "text.h"

#include <cstdint>

namespace {

// Length of the valid UTF-8 character at `at`, or 0 if there isn't one.
size_t charLength(const std::string& text, size_t at) {
  auto byte = [&](size_t i) -> uint8_t {
    return i < text.size() ? static_cast<uint8_t>(text[i]) : 0;
  };
  uint8_t first = byte(at);
  if (first < 0x80) return 1;
  if (first < 0xc2 || first > 0xf4) return 0;
  size_t length = first >= 0xf0 ? 4 : first >= 0xe0 ? 3 : 2;
  for (size_t i = 1; i < length; i++) {
    if ((byte(at + i) & 0xc0) != 0x80) return 0;
  }
  uint8_t second = byte(at + 1);
  if (first == 0xe0 && second < 0xa0) return 0;   // longer than needed
  if (first == 0xed && second >= 0xa0) return 0;  // half of a surrogate pair
  if (first == 0xf0 && second < 0x90) return 0;   // longer than needed
  if (first == 0xf4 && second >= 0x90) return 0;  // past the end of Unicode
  return length;
}

std::string clean(const std::string& raw, size_t maxChars, bool block) {
  std::string out;
  size_t chars = 0;
  for (size_t at = 0; at < raw.size() && chars < maxChars;) {
    size_t length = charLength(raw, at);
    char c = raw[at];
    bool control = length == 1 && (static_cast<uint8_t>(c) < 0x20 || c == 0x7f);
    bool keep = length > 0 && (!control || (block && (c == '\n' || c == '\t')));
    if (!block && out.empty() && c == ' ') keep = false;
    if (keep) {
      out.append(raw, at, length);
      chars++;
    }
    at += length ? length : 1;
  }
  return out;
}

}  // namespace

std::string cleanLine(const std::string& raw, size_t maxChars) {
  std::string out = clean(raw, maxChars, false);
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

std::string cleanBlock(const std::string& raw, size_t maxChars) {
  return clean(raw, maxChars, true);
}

std::string cleanName(const std::string& raw) { return cleanLine(raw, 16); }
