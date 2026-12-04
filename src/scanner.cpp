#include "scanner.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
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

// Adds one chunk's result to the chunks' results before it.
void append_result(ScanResult& merged, const ScanResult& result) {
  if (merged.aggregator_.has_value() && result.aggregator_.has_value()) {
    merged.aggregator_->merge(*result.aggregator_);
  }
  merged.matches_.insert(merged.matches_.end(), result.matches_.begin(), result.matches_.end());
  merged.matched_lines_ += result.matched_lines_;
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

void scan_in_order(string_view bytes, const Program& program, int threads,
                   const function<void(const ScanResult&)>& on_chunk) {
  if (threads < 1) {
    throw invalid_argument("the thread count must be at least 1");
  }
  const vector<string_view> chunks = split_into_chunks(bytes, kChunkCount);
  // One promise per chunk, kept by the worker that scans it, so nothing is shared or locked.
  vector<promise<ScanResult>> results(chunks.size());
  vector<future<ScanResult>> ready;
  ready.reserve(chunks.size());
  for (promise<ScanResult>& result : results) {
    ready.push_back(result.get_future());
  }
  const size_t workers = min(static_cast<size_t>(threads), chunks.size());
  // Declared after the promises, so the workers join before the promises go away, even when a
  // chunk's exception leaves early. A jthread joins when it goes out of scope.
  vector<jthread> running;
  running.reserve(workers);
  for (size_t worker = 0; worker < workers; ++worker) {
    running.emplace_back([&, worker] {
      for (size_t i = worker; i < chunks.size(); i += workers) {
        try {
          results[i].set_value(scan_chunk(chunks[i], program));
        } catch (...) {
          results[i].set_exception(current_exception());
        }
      }
    });
  }
  // Waits for each chunk in turn while the workers scan on ahead.
  for (future<ScanResult>& result : ready) {
    on_chunk(result.get());
  }
}

// Starts from an empty result, so an empty file still gives `count` its 0.
ScanResult scan(string_view bytes, const Program& program, int threads) {
  ScanResult merged = empty_result(program);
  scan_in_order(bytes, program, threads,
                [&merged](const ScanResult& result) { append_result(merged, result); });
  return merged;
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
