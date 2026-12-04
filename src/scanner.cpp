#include "scanner.h"

#include <cstddef>
#include <ostream>
#include <string_view>

#include "program.h"
#include "vm.h"

using namespace std;

ScanResult scan(string_view text, const Program& program) {
  Vm vm(program);
  ScanResult result;
  if (program.aggregation_.has_value()) {
    result.aggregator_.emplace(*program.aggregation_);
  }
  size_t start = 0;
  // The last line counts even when the file doesn't end in a newline.
  while (start < text.size()) {
    size_t end = text.find('\n', start);
    if (end == string_view::npos) {
      end = text.size();
    }
    const string_view line = text.substr(start, end - start);
    if (vm.run_on_line(line)) {
      if (result.aggregator_.has_value()) {
        result.aggregator_->add_line(line);
      } else {
        result.matches_.push_back(line);
      }
    }
    start = end + 1;
  }
  return result;
}

void write_result(ostream& out, const ScanResult& result) {
  if (result.aggregator_.has_value()) {
    out << result.aggregator_->result();
    return;
  }
  for (const string_view line : result.matches_) {
    out << line << '\n';
  }
}
