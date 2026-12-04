// Scanner: takes a log's bytes and a Program, and gives back the lines that match in file order,
// or, when the query has an aggregation, its result.
#pragma once

#include <cstddef>
#include <optional>
#include <ostream>
#include <string_view>
#include <vector>

#include "aggregate.h"
#include "program.h"

struct ScanResult {
  std::vector<std::string_view> matches_;  // views into the bytes, without their newlines
  std::optional<Aggregator> aggregator_;   // set when the query has an aggregation
};

// Cuts the bytes into at most `count` chunks of about equal size. Each chunk but the last ends just
// after a newline, so no line is split between chunks.
std::vector<std::string_view> split_into_chunks(std::string_view bytes, std::size_t count);

ScanResult scan(std::string_view text, const Program& program);

// Prints what logsift prints: the aggregation's result, or each matching line and a newline.
void write_result(std::ostream& out, const ScanResult& result);
