// Fuzz target for the scan: any bytes are a log, and one fixed query runs over them through scan at
// 1 and 3 threads. The query ends in an aggregation, so the Aggregator and its merge run too. The
// two thread counts must print the same bytes.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <string_view>

#include "compiler.h"
#include "lexer.h"
#include "parser.h"
#include "program.h"
#include "scanner.h"

using namespace std;

namespace {

// Each part of the filter reads the line a different way: time, a string field, a number field,
// and the whole line. With `or`, most lines reach the aggregation.
constexpr string_view kQuery =
    R"(time >= 2026-12-01T00:00:00 or $4 == "ERROR" or not $6 < 500 or line contains "timeout")"
    R"( | sum $6 by $5)";

string scan_and_print(string_view log, const Program& program, int threads) {
  ostringstream output;
  write_result(output, scan(log, program, threads));
  return output.str();
}

}  // namespace

// libFuzzer finds this function by its name, so it can't follow the naming rules.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data,  // NOLINT(readability-identifier-naming)
                                      size_t size) {
  const string_view log(reinterpret_cast<const char*>(data), size);
  const Program program = compile(parse(tokenize(kQuery)));
  if (scan_and_print(log, program, 1) != scan_and_print(log, program, 3)) {
    std::abort();  // libFuzzer saves the input on which the thread counts disagreed
  }
  return 0;
}
