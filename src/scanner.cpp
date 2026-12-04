#include "scanner.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

#include "program.h"
#include "vm.h"

using namespace std;

namespace {

// Every file is cut into this many chunks whatever the thread count, and the chunks' results merge
// in chunk order. Sums then add in the same order at any thread count, down to the last digit.
constexpr size_t kChunkCount = 256;

// An empty result: no matches yet, and no totals yet when the query has an aggregation.
ScanResult empty_result(const Program& program) {
  ScanResult result;
  if (program.aggregation_.has_value()) {
    result.aggregator_.emplace(*program.aggregation_);
  }
  return result;
}

ScanResult scan_chunk(string_view chunk, const Program& program) {
  Vm vm(program);
  ScanResult result = empty_result(program);
  size_t start = 0;
  // The last line counts even when the file doesn't end in a newline.
  while (start < chunk.size()) {
    size_t end = chunk.find('\n', start);
    if (end == string_view::npos) {
      end = chunk.size();
    }
    const string_view line = chunk.substr(start, end - start);
    if (vm.run_on_line(line)) {
      ++result.matched_lines_;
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

// Starts from an empty result, so an empty file still gives `count` its 0.
ScanResult merge_in_order(const vector<ScanResult>& results, const Program& program) {
  ScanResult merged = empty_result(program);
  for (const ScanResult& result : results) {
    if (merged.aggregator_.has_value() && result.aggregator_.has_value()) {
      merged.aggregator_->merge(*result.aggregator_);
    }
    merged.matches_.insert(merged.matches_.end(), result.matches_.begin(), result.matches_.end());
    merged.matched_lines_ += result.matched_lines_;
  }
  return merged;
}

}  // namespace

vector<string_view> split_into_chunks(string_view bytes, size_t count) {
  vector<string_view> chunks;
  size_t start = 0;
  for (size_t i = 1; i <= count && start < bytes.size(); ++i) {
    // Aim for an equal share, then carry on to the end of the line it lands in.
    const size_t target = max(start, bytes.size() * i / count);
    const size_t newline = bytes.find('\n', target);
    const size_t end = (i == count || newline == string_view::npos) ? bytes.size() : newline + 1;
    chunks.push_back(bytes.substr(start, end - start));
    start = end;
  }
  return chunks;
}

ScanResult scan(string_view bytes, const Program& program, int threads) {
  if (threads < 1) {
    throw invalid_argument("the thread count must be at least 1");
  }
  const vector<string_view> chunks = split_into_chunks(bytes, kChunkCount);
  vector<ScanResult> results(chunks.size());
  const size_t workers = min(static_cast<size_t>(threads), chunks.size());
  vector<exception_ptr> errors(workers);
  {
    // Each worker writes only its own chunks' results, so nothing is shared and nothing is locked.
    // A jthread joins when it goes out of scope, even if starting the next one throws.
    vector<jthread> running;
    running.reserve(workers);
    for (size_t worker = 0; worker < workers; ++worker) {
      running.emplace_back([&, worker] {
        try {
          for (size_t i = worker; i < chunks.size(); i += workers) {
            results[i] = scan_chunk(chunks[i], program);
          }
        } catch (...) {
          errors[worker] = current_exception();
        }
      });
    }
  }
  for (const exception_ptr& error : errors) {
    if (error != nullptr) {
      rethrow_exception(error);
    }
  }
  return merge_in_order(results, program);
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
