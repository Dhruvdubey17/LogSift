#include "scanner.h"

#include <doctest.h>

#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "compiler.h"
#include "golden.h"
#include "lexer.h"
#include "parser.h"
#include "program.h"
#include "query_error.h"

using namespace std;

namespace {

string run_query(const string& query, const string& log, int threads) {
  try {
    ostringstream output;
    write_result(output, scan(log, compile(parse(tokenize(query))), threads));
    return output.str();
  } catch (const QueryError& error) {
    return error_line(error);
  }
}

// The chunks must rebuild the bytes exactly, and every chunk but the last must end in a newline,
// so no line is ever split between two chunks.
void check_chunks(string_view bytes, size_t count) {
  INFO("bytes: ", bytes, " count: ", count);
  const vector<string_view> chunks = split_into_chunks(bytes, count);
  CHECK(chunks.size() <= count);
  string rebuilt;
  bool lines_whole = true;
  for (size_t i = 0; i < chunks.size(); ++i) {
    const bool is_last = i + 1 == chunks.size();
    lines_whole = lines_whole && !chunks[i].empty() && (is_last || chunks[i].ends_with('\n'));
    rebuilt += chunks[i];
  }
  CHECK(lines_whole);
  CHECK(rebuilt == bytes);
}

// What scan_in_order handed over: how many chunks, their matches joined in the order they came,
// and whether every call was on the calling thread.
struct ChunksSeen {
  size_t chunks_ = 0;
  vector<string_view> matches_;
  bool on_calling_thread_ = true;
};

ChunksSeen see_chunks(string_view log, const Program& program, int threads) {
  ChunksSeen seen;
  const thread::id caller = this_thread::get_id();
  scan_in_order(log, program, threads, [&](const ScanResult& result) {
    ++seen.chunks_;
    seen.matches_.insert(seen.matches_.end(), result.matches_.begin(), result.matches_.end());
    seen.on_calling_thread_ = seen.on_calling_thread_ && this_thread::get_id() == caller;
  });
  return seen;
}

string numbered_lines(int count) {
  string log;
  for (int i = 0; i < count; ++i) {
    log += "line " + to_string(i) + "\n";
  }
  return log;
}

}  // namespace

TEST_CASE("split_into_chunks cuts only after a newline and loses no bytes") {
  for (const string_view bytes : {"a\nbb\nccc\n", "a\nb", "\n\n\n", "one line without a newline"}) {
    for (const size_t count : {1, 2, 3, 4, 8, 256}) {
      check_chunks(bytes, count);
    }
  }
}

TEST_CASE("split_into_chunks gives no chunks for no bytes") {
  CHECK(split_into_chunks("", 4).empty());
}

TEST_CASE("split_into_chunks makes chunks of about equal size") {
  string bytes;
  for (int i = 0; i < 100; ++i) {
    bytes += "abcdefghi\n";
  }
  const vector<string_view> chunks = split_into_chunks(bytes, 4);
  REQUIRE(chunks.size() == 4);
  for (const string_view chunk : chunks) {
    CHECK(chunk.size() >= 240);
    CHECK(chunk.size() <= 260);
  }
}

TEST_CASE("split_into_chunks keeps a line longer than a chunk whole") {
  const string long_line(1000, 'x');
  const string bytes = "a\n" + long_line + "\nb\n";
  check_chunks(bytes, 8);
  bool found = false;
  for (const string_view chunk : split_into_chunks(bytes, 8)) {
    found = found || chunk.find(long_line + "\n") != string_view::npos;
  }
  CHECK(found);
}

// Every golden log, the empty one and the one without a final newline included, must give the
// same bytes at every thread count.
TEST_CASE("run golden files give the same output at 1, 2, 3, 4 and 8 threads") {
  for (const int threads : {1, 2, 3, 4, 8}) {
    INFO("threads: ", threads);
    check_golden_runs("run", [threads](const string& query, const string& log) {
      return run_query(query, log, threads);
    });
  }
}

// Adding doubles in a different order can change the last digits, so the chunks must not depend
// on the thread count.
TEST_CASE("a sum of fractions comes out the same at every thread count") {
  string log;
  for (int i = 0; i < 1000; ++i) {
    log += "x 0." + to_string((i % 7) + 1) + "\n";
  }
  const string one_thread = run_query("$1 == \"x\" | sum $2", log, 1);
  for (const int threads : {2, 3, 4, 8}) {
    INFO("threads: ", threads);
    CHECK(run_query("$1 == \"x\" | sum $2", log, threads) == one_thread);
  }
}

// The exit code depends on it, and an aggregation like min can print nothing though lines matched.
TEST_CASE("scan counts the lines the filter matched, with or without an aggregation") {
  const string log = "a 1\nb x\na y\n";
  for (const int threads : {1, 3}) {
    INFO("threads: ", threads);
    CHECK(scan(log, compile(parse(tokenize(R"($1 == "a")"))), threads).matched_lines_ == 2);
    CHECK(scan(log, compile(parse(tokenize(R"($1 == "a" | min $2)"))), threads).matched_lines_ ==
          2);
    CHECK(scan(log, compile(parse(tokenize(R"($1 == "c" | count)"))), threads).matched_lines_ == 0);
  }
}

// The CLI prints each chunk's matches as soon as the chunks before it are done, while the chunk's
// pages are still in memory, so the chunks must arrive in file order on the calling thread.
TEST_CASE("scan_in_order hands over every chunk's result in file order, on the calling thread") {
  const string log = numbered_lines(2000);
  const Program program = compile(parse(tokenize(R"($1 == "line")")));
  for (const int threads : {1, 3, 8}) {
    INFO("threads: ", threads);
    const ChunksSeen seen = see_chunks(log, program, threads);
    CHECK(seen.chunks_ == split_into_chunks(log, 256).size());
    CHECK(seen.matches_ == scan(log, program, 1).matches_);
    CHECK(seen.on_calling_thread_);
  }
}
