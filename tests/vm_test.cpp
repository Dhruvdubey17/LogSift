#include "vm.h"

#include <doctest.h>

#include <string>
#include <string_view>

#include "compiler.h"
#include "lexer.h"
#include "parser.h"
#include "program.h"

using namespace std;

namespace {

// Each test names the opcode it checks. The query is compiled for real, which reads more easily
// than bytecode written out by hand.
bool matches(const string& query, string_view line) {
  const Program program = compile(parse(tokenize(query)));
  Vm vm(program);
  return vm.run_on_line(line);
}

}  // namespace

TEST_CASE("PUSH_FIELD pushes the field with that number, counting from 1") {
  CHECK(matches(R"($1 == "a")", "a b c"));
  CHECK(matches(R"($3 == "c")", "a b c"));
  CHECK_FALSE(matches(R"($2 == "a")", "a b c"));
}

TEST_CASE("PUSH_FIELD splits on runs of spaces and tabs and skips the ones at the start") {
  CHECK(matches(R"($1 == "a")", "  a \t b"));
  CHECK(matches(R"($2 == "b")", "  a \t b"));
}

TEST_CASE("PUSH_CONST and EQ compare strings byte for byte") {
  CHECK(matches(R"($1 == "ERROR")", "ERROR disk full"));
  CHECK_FALSE(matches(R"($1 == "ERROR")", "error disk full"));
  CHECK_FALSE(matches(R"($1 == "ERROR")", "ERRORS disk full"));
}

TEST_CASE("NE is true when two strings differ") {
  CHECK(matches(R"($1 != "INFO")", "ERROR x"));
  CHECK_FALSE(matches(R"($1 != "INFO")", "INFO x"));
}

TEST_CASE("LT, LE, GT and GE order strings by their bytes") {
  CHECK(matches(R"($1 < "b")", "a"));
  CHECK_FALSE(matches(R"($1 < "a")", "a"));
  CHECK(matches(R"($1 <= "a")", "a"));
  CHECK(matches(R"($1 > "a")", "b"));
  CHECK_FALSE(matches(R"($1 > "b")", "b"));
  CHECK(matches(R"($1 >= "b")", "b"));
  // A prefix comes first, and bytes compare unsigned, so UTF-8 sorts after ASCII.
  CHECK(matches(R"($1 < "ab")", "a"));
  CHECK(matches(R"($1 > "z")", "\xC3\xA9"));
}

TEST_CASE("a field past the end of the line makes every comparison false") {
  CHECK_FALSE(matches(R"($3 == "a")", "a b"));
  CHECK_FALSE(matches(R"($3 != "a")", "a b"));
  CHECK_FALSE(matches(R"($3 < "a")", "a b"));
  CHECK_FALSE(matches(R"($3 >= "a")", "a b"));
  CHECK_FALSE(matches(R"($1 == "")", ""));
}
