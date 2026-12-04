// Aggregate: takes the lines a query matched and gives back the count after the '|'.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

class Aggregator {
 public:
  void add_line(std::string_view line);

  // The text logsift prints, ending in a newline.
  [[nodiscard]] std::string result() const;

 private:
  std::int64_t count_ = 0;
};
