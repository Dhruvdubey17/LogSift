// Fuzz target for the query stages: any bytes go through tokenize, parse, compile and disassemble,
// the path --explain takes. Each input must end in a Program or a QueryError. A crash, a hang or
// any other exception is a bug.
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "compiler.h"
#include "disassembler.h"
#include "lexer.h"
#include "parser.h"
#include "query_error.h"

using namespace std;

// libFuzzer finds this function by its name, so it can't follow the naming rules.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data,  // NOLINT(readability-identifier-naming)
                                      size_t size) {
  const string_view query(reinterpret_cast<const char*>(data), size);
  try {
    disassemble(compile(parse(tokenize(query))));
  } catch (const QueryError&) {
    return 0;  // a bad query is one of the two expected answers
  }
  return 0;
}
