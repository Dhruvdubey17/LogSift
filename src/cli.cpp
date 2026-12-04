#include "cli.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <exception>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include "aggregate.h"
#include "compiler.h"
#include "disassembler.h"
#include "lexer.h"
#include "mapped_file.h"
#include "parser.h"
#include "program.h"
#include "query_error.h"
#include "scanner.h"

using namespace std;

namespace {

constexpr string_view kUsage = R"(usage: logsift [--threads N] '<query>' <file>...
       logsift --explain '<query>'

Prints the lines in each file that match the query. A query that ends in '| count', 'sum',
'min' or 'max' prints one result for all the files instead.

options:
  --threads N  number of worker threads (default: the number of hardware threads)
  --explain    print the bytecode the query compiles to, and read no files
  -h, --help   print this help
  --           end of the options, so the query can start with '-'

examples:
  logsift '$4 == "ERROR" and $6 >= 500' app.log
  logsift '$4 == "ERROR" | count by $5' app.log

Exits with 0 when a line matched, 1 when none did, and 2 on any error.
)";

constexpr string_view kThreadsEquals = "--threads=";

// A mistake in how logsift was called, such as a missing file. It's printed with the usage.
struct UsageError {
  string message_;
};

// hardware_concurrency() is 0 when the machine can't say.
int default_thread_count() { return static_cast<int>(max(1U, thread::hardware_concurrency())); }

int read_thread_count(string_view text) {
  int threads = 0;
  const from_chars_result result = from_chars(text.data(), text.data() + text.size(), threads);
  if (result.ec != errc{} || result.ptr != text.data() + text.size() || threads < 1) {
    throw runtime_error("--threads needs a whole number of at least 1");
  }
  return threads;
}

struct Options {
  int threads_ = default_thread_count();
  bool explain_ = false;
  bool help_ = false;
  string_view query_;
  vector<string> files_;
};

// Options come first and end at the first argument that doesn't start with '-', or after "--".
// The query comes next, then the files.
Options read_options(const vector<string_view>& args) {
  Options options;
  size_t next = 0;
  while (next < args.size() && args[next].starts_with('-')) {
    const string_view arg = args[next];
    ++next;
    if (arg == "--") {
      break;
    }
    if (arg == "-h" || arg == "--help") {
      options.help_ = true;
    } else if (arg == "--explain") {
      options.explain_ = true;
    } else if (arg == "--threads") {
      options.threads_ = read_thread_count(next < args.size() ? args[next] : "");
      ++next;
    } else if (arg.starts_with(kThreadsEquals)) {
      options.threads_ = read_thread_count(arg.substr(kThreadsEquals.size()));
    } else {
      throw UsageError{"unknown option '" + string(arg) + "'"};
    }
  }
  if (options.help_) {
    return options;
  }
  if (next == args.size()) {
    throw UsageError{"missing the query"};
  }
  options.query_ = args[next];
  options.files_.assign(args.begin() + static_cast<ptrdiff_t>(next) + 1, args.end());
  if (options.files_.empty() && !options.explain_) {
    throw UsageError{"no file to search"};
  }
  return options;
}

// The error line, then the query with a caret under the column that's wrong.
void print_query_error(const QueryError& error, string_view query) {
  cerr << "error: " << error.message_ << " at column " << error.column_ << '\n'
       << query << '\n'
       << string(error.column_ - 1, ' ') << "^\n";
}

// Empty after printing the error when the query is bad.
optional<Program> compile_query(string_view query) {
  try {
    return compile(parse(tokenize(query)));
  } catch (const QueryError& error) {
    print_query_error(error, query);
    return nullopt;
  }
}

// Prints each chunk's matching lines as soon as the chunks before it are done, while their bytes
// are still in memory, or adds the chunk's totals to `all_files`. Gives back how many lines
// matched. With more than one file, each line starts with its path, as grep does.
size_t search_file(const string& path, const Program& program, const Options& options,
                   optional<Aggregator>& all_files) {
  const MappedFile file(path);
  const bool name_files = options.files_.size() > 1;
  size_t matched_lines = 0;
  scan_in_order(file.bytes(), program, options.threads_, [&](const ScanResult& chunk) {
    matched_lines += chunk.matched_lines_;
    if (all_files.has_value() && chunk.aggregator_.has_value()) {
      all_files->merge(*chunk.aggregator_);
    }
    for (const string_view line : chunk.matches_) {
      if (name_files) {
        cout << path << ':';
      }
      cout << line << '\n';
    }
  });
  return matched_lines;
}

// Searches the files in order. A file that can't be read is reported and the rest are still
// searched. An aggregation merges every file's totals in file order and prints once at the end.
// Exits as grep does: 2 on any error, else 0 when a line matched and 1 when none did, even when
// an aggregation prints something such as a count of 0.
int search_files(const Program& program, const Options& options) {
  optional<Aggregator> all_files;
  if (program.aggregation_.has_value()) {
    all_files.emplace(*program.aggregation_);
  }
  size_t matched_lines = 0;
  bool failed = false;
  for (const string& path : options.files_) {
    try {
      matched_lines += search_file(path, program, options, all_files);
    } catch (const exception& error) {
      cerr << "error: " << error.what() << '\n';
      failed = true;
    }
  }
  if (all_files.has_value()) {
    cout << all_files->result();
  }
  if (failed) {
    return 2;
  }
  return matched_lines > 0 ? 0 : 1;
}

int run(const Options& options) {
  if (options.help_) {
    cout << kUsage;
    return 0;
  }
  const optional<Program> program = compile_query(options.query_);
  if (!program.has_value()) {
    return 2;
  }
  if (options.explain_) {
    cout << disassemble(*program);
    return 0;
  }
  return search_files(*program, options);
}

}  // namespace

int run_cli(int argc, const char* const* argv) {
  try {
    return run(read_options(vector<string_view>(argv + 1, argv + argc)));
  } catch (const UsageError& error) {
    cerr << "error: " << error.message_ << "\n\n" << kUsage;
    return 2;
  } catch (const exception& error) {
    // Anything else, such as a bad --threads, ends here.
    cerr << "error: " << error.what() << '\n';
    return 2;
  }
}
