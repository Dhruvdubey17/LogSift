#include "scanner.h"

#include <doctest.h>

#include <string>
#include <string_view>

#include "compiler.h"
#include "golden.h"
#include "lexer.h"
#include "parser.h"
#include "query_error.h"

using namespace std;

namespace {

// What logsift prints for a filter: each matching line, ending in a newline.
string run_query(const string& query, const string& log) {
  try {
    string output;
    for (const string_view line : find_matching_lines(log, compile(parse(tokenize(query))))) {
      output += line;
      output += '\n';
    }
    return output;
  } catch (const QueryError& error) {
    return error_line(error);
  }
}

}  // namespace

TEST_CASE("run golden files") { check_golden_runs("run", run_query); }
