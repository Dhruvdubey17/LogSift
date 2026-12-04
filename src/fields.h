// Fields: reads the parts of a log line that queries name. The VM and the aggregations both use it,
// so a field means the same thing in a filter and after the '|'.
#pragma once

#include <optional>
#include <string_view>

// Fields are the runs of characters between spaces and tabs, counted from 1. Empty when the line
// has fewer fields than that.
std::optional<std::string_view> find_field(std::string_view line, int number);

// Text is a number when it's written the way a query writes one: an optional minus, digits, and an
// optional fraction. Empty for anything else, and for a number too large for a double.
std::optional<double> read_number(std::string_view text);
