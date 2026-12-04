// Aggregate: takes the lines a query matched and gives back the count, sum, min or max after the
// '|', for all of them or for each group of a 'by'. sum, min and max read their field as a number
// and skip lines where it isn't one. Groups come out sorted by key.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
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

  // Adds another Aggregator's totals to these, as if its lines had come after these lines.
  void merge(const Aggregator& other);

  // The text logsift prints: one value, or one "key value" row per group, each ending in a
  // newline. Empty when there's nothing to show, such as min with no numbers.
  [[nodiscard]] std::string result() const;

 private:
  Totals* totals_for(std::string_view line);

  Aggregation aggregation_;
  Totals all_;                                         // without 'by'
  std::map<std::string, Totals, std::less<>> groups_;  // with 'by', keyed by the field's text
};
