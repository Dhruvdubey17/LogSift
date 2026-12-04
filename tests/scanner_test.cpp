#include "scanner.h"

#include <doctest.h>

#include <sstream>
#include <string>

#include "compiler.h"
#include "golden.h"
#include "lexer.h"
#include "parser.h"
#include "query_error.h"

using namespace std;

namespace {

string run_query(const string& query, const string& log) {
  try {
    ostringstream output;
    write_result(output, scan(log, compile(parse(tokenize(query)))));
    return output.str();
  } catch (const QueryError& error) {
    return error_line(error);
  }
}

}  // namespace

TEST_CASE("run golden files") { check_golden_runs("run", run_query); }
