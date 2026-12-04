#include "fields.h"

#include <charconv>
#include <cstddef>
#include <optional>
#include <string_view>
#include <system_error>

using namespace std;

namespace {

bool is_blank(char c) { return c == ' ' || c == '\t'; }

bool is_digit(char c) { return c >= '0' && c <= '9'; }

void skip_digits(string_view text, size_t& pos) {
  while (pos < text.size() && is_digit(text[pos])) {
    ++pos;
  }
}

}  // namespace

optional<string_view> find_field(string_view line, int number) {
  size_t pos = 0;
  for (int field = 1;; ++field) {
    while (pos < line.size() && is_blank(line[pos])) {
      ++pos;
    }
    if (pos == line.size()) {
      return nullopt;
    }
    const size_t start = pos;
    while (pos < line.size() && !is_blank(line[pos])) {
      ++pos;
    }
    if (field == number) {
      return line.substr(start, pos - start);
    }
  }
}

// from_chars on its own would also take "inf", "nan" and ".5", so the shape is checked first.
optional<double> read_number(string_view text) {
  size_t pos = text.starts_with('-') ? 1 : 0;
  const size_t digits_start = pos;
  skip_digits(text, pos);
  if (pos == digits_start) {
    return nullopt;
  }
  if (pos < text.size() && text[pos] == '.') {
    ++pos;
    const size_t fraction_start = pos;
    skip_digits(text, pos);
    if (pos == fraction_start) {
      return nullopt;
    }
  }
  if (pos != text.size()) {
    return nullopt;
  }
  double number = 0;
  const from_chars_result result = from_chars(text.data(), text.data() + text.size(), number);
  if (result.ec != errc{}) {
    return nullopt;  // too large for a double
  }
  return number;
}
