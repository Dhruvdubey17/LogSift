// Aggregate: takes the lines a query matched and gives back the count, sum, min or max after the
// '|'. sum, min and max read their field as a number and skip lines where it isn't one.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "parser.h"

struct Totals {
  std::int64_t count_ = 0;  // lines for count; numbers added for sum, min and max
  double sum_ = 0;
  double min_ = 0;  // min_ and max_ mean something once count_ > 0
  double max_ = 0;
};

class Aggregator {
 public:
  explicit Aggregator(const Aggregation& aggregation);

  void add_line(std::string_view line);

  // The text logsift prints, ending in a newline. Empty when min or max found no numbers.
  [[nodiscard]] std::string result() const;

 private:
  Aggregation aggregation_;
  Totals all_;
};
