#include "golden.h"

#include <doctest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <ios>
#include <sstream>
#include <string>
#include <vector>

#include "query_error.h"

using namespace std;
namespace fs = std::filesystem;

namespace {

string read_file(const fs::path& path) {
  const ifstream file(path, ios::binary);
  ostringstream contents;
  contents << file.rdbuf();
  return contents.str();
}

void write_file(const fs::path& path, const string& contents) {
  ofstream file(path, ios::binary);
  file << contents;
}

bool update_requested() {
  const char* value = getenv("LOGSIFT_UPDATE_GOLDEN");
  return value != nullptr && string(value) == "1";
}

string without_final_newline(string text) {
  if (!text.empty() && text.back() == '\n') {
    text.pop_back();
  }
  return text;
}

// Calls run_query on each .query file in the stage's folder and compares what it gives back with
// the .expected file next to it.
void check_golden_files(const string& stage,
                        const function<string(const fs::path& query)>& run_query) {
  // CTest runs the tests from the repo root (see CMakeLists.txt), so this path is relative to it.
  const fs::path folder = fs::path("tests/golden") / stage;
  vector<fs::path> queries;
  for (const fs::directory_entry& entry : fs::directory_iterator(folder)) {
    if (entry.path().extension() == ".query") {
      queries.push_back(entry.path());
    }
  }
  ranges::sort(queries);
  REQUIRE_FALSE(queries.empty());

  for (const fs::path& query : queries) {
    fs::path expected = query;
    expected.replace_extension(".expected");
    const string actual = run_query(query);
    if (update_requested()) {
      write_file(expected, actual);
      continue;
    }
    INFO("golden file: ", expected.string());
    CHECK(actual == read_file(expected));
  }
}

}  // namespace

void check_golden_queries(const string& stage,
                          const function<string(const string& query)>& run_stage) {
  check_golden_files(stage, [&](const fs::path& query) {
    return run_stage(without_final_newline(read_file(query)));
  });
}

void check_golden_runs(const string& stage,
                       const function<string(const string& query, const string& log)>& run) {
  check_golden_files(stage, [&](const fs::path& query) {
    fs::path log = query;
    log.replace_extension(".log");
    return run(without_final_newline(read_file(query)), read_file(log));
  });
}

string error_line(const QueryError& error) {
  return "error: " + error.message_ + " at column " + to_string(error.column_) + "\n";
}
