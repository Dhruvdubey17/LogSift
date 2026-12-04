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

TEST_CASE("a field compared with a number is read as a number") {
  CHECK(matches("$2 >= 500", "GET 512"));
  CHECK(matches("$2 >= 500", "GET 500"));
  CHECK_FALSE(matches("$2 >= 500", "GET 499"));
  // As text, "1000" sorts before "500"; as numbers it's larger.
  CHECK(matches("$2 > 500", "GET 1000"));
  CHECK(matches("$2 == 500", "GET 500.0"));
  CHECK(matches("$2 < -2.5", "GET -3"));
  CHECK(matches("$2 > 0.25", "GET 0.5"));
}

TEST_CASE("a field that isn't written like a number makes the comparison false") {
  for (const string_view field : {"500ms", "abc", "-", "1e3", "nan", "inf", "+5", ".5", "5."}) {
    INFO("field: ", field);
    const string line = "GET " + string(field);
    CHECK_FALSE(matches("$2 == 500", line));
    CHECK_FALSE(matches("$2 != 500", line));
    CHECK_FALSE(matches("$2 < 500", line));
  }
}

TEST_CASE("a string compared with a number is read as a number too") {
  CHECK(matches(R"("12" > 5)", "any line"));
  CHECK_FALSE(matches(R"("twelve" > 5)", "any line"));
  CHECK(matches("5 < 12", "any line"));
}

TEST_CASE("PUSH_LINE pushes the whole line, spaces and all") {
  CHECK(matches(R"(line == " a  b")", " a  b"));
  CHECK(matches(R"(line == "")", ""));
}

TEST_CASE("CONTAINS is a plain substring search") {
  CHECK(matches(R"(line contains "timeout")", "12:00 read timeout after 30s"));
  CHECK_FALSE(matches(R"(line contains "timeout")", "12:00 time out"));
  CHECK(matches(R"(line contains "a.c")", "xa.cx"));
  CHECK_FALSE(matches(R"(line contains "a.c")", "xabcx"));
  CHECK(matches(R"($2 contains "err")", "x stderr y"));
  CHECK(matches(R"("abc" contains "b")", "any line"));
  CHECK(matches(R"(line contains "")", ""));
}

TEST_CASE("CONTAINS on a field past the end of the line is false") {
  CHECK_FALSE(matches(R"($3 contains "")", "a b"));
}

TEST_CASE("NOT flips the comparison under it") {
  CHECK_FALSE(matches(R"(not $1 == "a")", "a b"));
  CHECK(matches(R"(not $1 == "a")", "b a"));
  // The comparison on a missing field is false, so its opposite is true.
  CHECK(matches(R"(not $3 == "a")", "a b"));
  CHECK(matches(R"(not not $1 == "a")", "a b"));
}

TEST_CASE("JUMP_IF_FALSE makes and true only when both sides are") {
  const string query = R"($1 == "a" and $2 == "b")";
  CHECK(matches(query, "a b"));
  CHECK_FALSE(matches(query, "a x"));
  CHECK_FALSE(matches(query, "x b"));
  CHECK_FALSE(matches(query, "x x"));
}

TEST_CASE("JUMP_IF_TRUE makes or true when either side is") {
  const string query = R"($1 == "a" or $2 == "b")";
  CHECK(matches(query, "a b"));
  CHECK(matches(query, "a x"));
  CHECK(matches(query, "x b"));
  CHECK_FALSE(matches(query, "x x"));
}

TEST_CASE("jumps nest the way the query groups") {
  const string query = R"($1 == "a" and ($2 == "b" or $3 == "c") and not $4 == "d")";
  CHECK(matches(query, "a b x x"));
  CHECK(matches(query, "a x c x"));
  CHECK(matches(query, "a b c"));
  CHECK_FALSE(matches(query, "a x x x"));
  CHECK_FALSE(matches(query, "a b c d"));
  CHECK_FALSE(matches(query, "x b c x"));
}

TEST_CASE("two fields compare as numbers when both are numbers") {
  CHECK(matches("$1 < $2", "9 10"));
  CHECK(matches("$1 == $2", "500 500.0"));
  CHECK(matches("$1 > $2", "-1 -2"));
}

TEST_CASE("two fields compare as bytes when either isn't a number") {
  CHECK(matches("$1 < $2", "a b"));
  CHECK_FALSE(matches("$1 < $2", "b a"));
  CHECK(matches("$1 < $2", "10 9x"));
  CHECK(matches("$1 == $2", "ok ok"));
}

TEST_CASE("a query string compares as bytes even when it looks like a number") {
  CHECK_FALSE(matches(R"($1 == "500.0")", "500"));
  CHECK(matches(R"($1 < "9")", "10"));
}

TEST_CASE("PUSH_TIME reads the timestamp at the start of the line, in either form") {
  CHECK(matches("time >= 2026-12-01T00:00:00", "2026-12-01T00:00:00 web1 INFO"));
  CHECK(matches("time >= 2026-12-01T00:00:00", "2026-12-01 00:00:01 web1 INFO"));
  CHECK_FALSE(matches("time >= 2026-12-01T00:00:00", "2026-11-30 23:59:59 web1 INFO"));
  CHECK(matches("time == 2026-12-01 10:00:00", "2026-12-01T10:00:00.250Z web1 INFO"));
}

TEST_CASE("a line without a timestamp at its start makes every comparison on time false") {
  for (const string_view line : {
           "INFO no time here",
           " 2026-12-01T00:00:00 indented",
           "2026-02-30T00:00:00 no such day",
           "",
       }) {
    INFO("line: ", line);
    CHECK_FALSE(matches("time >= 1970-01-01T00:00:00", line));
    CHECK_FALSE(matches("time != 2026-12-01T00:00:00", line));
  }
}
