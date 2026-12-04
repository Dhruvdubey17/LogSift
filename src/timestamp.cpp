#include "timestamp.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

using namespace std;

namespace {

// '9' stands for any digit and 'T' for a 'T' or a space. Every other character stands for itself.
constexpr string_view kShape = "9999-99-99T99:99:99";

bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool fits_shape(char c, char shape) {
  if (shape == '9') {
    return is_digit(c);
  }
  if (shape == 'T') {
    return c == 'T' || c == ' ';
  }
  return c == shape;
}

bool starts_with_timestamp(string_view text) {
  if (text.size() < kShape.size()) {
    return false;
  }
  for (size_t i = 0; i < kShape.size(); ++i) {
    if (!fits_shape(text[i], kShape[i])) {
      return false;
    }
  }
  return true;
}

// The caller has checked that these are all digits.
int number_at(string_view text, size_t pos, size_t count) {
  int number = 0;
  for (size_t i = pos; i < pos + count; ++i) {
    number = (number * 10) + (text[i] - '0');
  }
  return number;
}

}  // namespace

optional<int64_t> utc_seconds(string_view text) {
  if (!starts_with_timestamp(text)) {
    return nullopt;
  }
  const chrono::year_month_day date{chrono::year(number_at(text, 0, 4)),
                                    chrono::month(number_at(text, 5, 2)),
                                    chrono::day(number_at(text, 8, 2))};
  const int64_t hour = number_at(text, 11, 2);
  const int64_t minute = number_at(text, 14, 2);
  const int64_t second = number_at(text, 17, 2);
  // ok() checks the month, and the day against the month's length in that year.
  if (!date.ok() || hour > 23 || minute > 59 || second > 59) {
    return nullopt;
  }
  const int64_t days = chrono::sys_days(date).time_since_epoch().count();
  return (days * 86400) + (hour * 3600) + (minute * 60) + second;
}
