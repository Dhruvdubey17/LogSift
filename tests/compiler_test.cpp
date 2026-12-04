#include "compiler.h"

#include <doctest.h>

#include <string>

#include "disassembler.h"
#include "golden.h"
#include "lexer.h"
#include "parser.h"
#include "query_error.h"

using namespace std;

namespace {

string run_compiler(const string& query) {
  try {
    return disassemble(compile(parse(tokenize(query))));
  } catch (const QueryError& error) {
    return error_line(error);
  }
}

}  // namespace

TEST_CASE("compiler golden files") { check_golden_queries("compiler", run_compiler); }
