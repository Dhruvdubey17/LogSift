// Scanner: takes a log's bytes, a Program and a thread count, and gives back the lines that match
// in file order or, when the query has an aggregation, its result. The bytes are cut into chunks on
// line ends, worker threads scan the chunks, and each chunk's result comes back in file order as
// soon as it and the chunks before it are done.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <ostream>
#include <string_view>
#include <vector>

#include "aggregate.h"
#include "program.h"

struct ScanResult {
  std::vector<std::string_view> matches_;  // views into the bytes, without their newlines
  std::optional<Aggregator> aggregator_;   // set when the query has an aggregation
  std::size_t matched_lines_ = 0;          // lines the filter matched, aggregation or not
};

// Cuts the bytes into at most `count` chunks of about equal size. Each chunk but the last ends just
// after a newline, so no line is split between chunks.
std::vector<std::string_view> split_into_chunks(std::string_view bytes, std::size_t count);

// Calls on_chunk with each chunk's result, in file order, on the calling thread, as soon as that
// chunk and every chunk before it are scanned. The caller can then print a chunk's matches while
// their bytes are still in memory. Throws when `threads` is less than 1, and rethrows a worker's
// exception when its chunk comes up.
void scan_in_order(std::string_view bytes, const Program& program, int threads,
                   const std::function<void(const ScanResult&)>& on_chunk);

// Every chunk's result merged in file order. The output is the same at every thread count.
ScanResult scan(std::string_view bytes, const Program& program, int threads);

// Prints what logsift prints: the aggregation's result, or each matching line and a newline.
void write_result(std::ostream& out, const ScanResult& result);
