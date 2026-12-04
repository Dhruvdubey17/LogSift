// Entry point. `logsift --explain '<query>'` prints the bytecode a query compiles to, and
// `logsift [--threads N] '<query>' <file>` prints what the query finds in the file.
#include <algorithm>
#include <charconv>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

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

int read_thread_count(string_view text) {
  int threads = 0;
  const from_chars_result result = from_chars(text.data(), text.data() + text.size(), threads);
  if (result.ec != errc{} || result.ptr != text.data() + text.size() || threads < 1) {
    throw runtime_error("--threads needs a whole number of at least 1");
  }
  return threads;
}

// hardware_concurrency() is 0 when the machine can't say.
int default_thread_count() { return static_cast<int>(max(1U, thread::hardware_concurrency())); }

int run(string_view query, string_view path, int threads) {
  const Program program = compile(parse(tokenize(query)));
  const MappedFile file{string(path)};
  write_result(cout, scan(file.bytes(), program, threads));
  return 0;
}

}  // namespace

// shortcut: one file, fixed argument positions, and exit code 0 whether or not anything matched.
// M9 replaces this with the cli module.
int main(int argc, char** argv) {
  try {
    const vector<string_view> args(argv + 1, argv + argc);
    if (args.size() == 2 && args[0] == "--explain") {
      cout << disassemble(compile(parse(tokenize(args[1]))));
      return 0;
    }
    if (args.size() == 2) {
      return run(args[0], args[1], default_thread_count());
    }
    if (args.size() == 4 && args[0] == "--threads") {
      return run(args[2], args[3], read_thread_count(args[1]));
    }
    cerr << "usage: logsift [--threads N] '<query>' <file>\n"
            "       logsift --explain '<query>'\n";
    return 2;
  } catch (const QueryError& error) {
    cerr << "error: " << error.message_ << " at column " << error.column_ << '\n';
    return 2;
  } catch (const exception& error) {
    // Anything else, such as a file that can't be read, still ends with an error line and exit
    // code 2.
    cerr << "error: " << error.what() << '\n';
    return 2;
  }
}
