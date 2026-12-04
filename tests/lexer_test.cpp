#include "lexer.h"

#include <doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "golden.h"
#include "query_error.h"

using namespace std;

namespace {

string_view kind_name(TokenKind kind) {
  switch (kind) {
    case TokenKind::kField:
      return "FIELD";
    case TokenKind::kEq:
      return "EQ";
    case TokenKind::kNe:
      return "NE";
    case TokenKind::kLt:
      return "LT";
    case TokenKind::kLe:
      return "LE";
    case TokenKind::kGt:
      return "GT";
    case TokenKind::kGe:
      return "GE";
    case TokenKind::kLeftParen:
      return "LPAREN";
    case TokenKind::kRightParen:
      return "RPAREN";
    case TokenKind::kPipe:
      return "PIPE";
    case TokenKind::kEnd:
      return "END";
  }
  return "?";
}

// One token per line: its column, its kind, and its text.
string dump_tokens(const vector<Token>& tokens) {
  string dump;
  for (const Token& token : tokens) {
    dump += to_string(token.column_) + ' ';
    dump += kind_name(token.kind_);
    if (!token.text_.empty()) {
      dump += ' ' + token.text_;
    }
    dump += '\n';
  }
  return dump;
}

string run_lexer(const string& query) {
  try {
    return dump_tokens(tokenize(query));
  } catch (const QueryError& error) {
    return error_line(error);
  }
}

}  // namespace

TEST_CASE("lexer golden files") { check_golden_queries("lexer", run_lexer); }
