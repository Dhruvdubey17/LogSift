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
    case TokenKind::kString:
      return "STRING";
    case TokenKind::kNumber:
      return "NUMBER";
    case TokenKind::kTimestamp:
      return "TIMESTAMP";
    case TokenKind::kLine:
      return "LINE";
    case TokenKind::kTime:
      return "TIME";
    case TokenKind::kAnd:
      return "AND";
    case TokenKind::kOr:
      return "OR";
    case TokenKind::kNot:
      return "NOT";
    case TokenKind::kContains:
      return "CONTAINS";
    case TokenKind::kCount:
      return "COUNT";
    case TokenKind::kSum:
      return "SUM";
    case TokenKind::kMin:
      return "MIN";
    case TokenKind::kMax:
      return "MAX";
    case TokenKind::kBy:
      return "BY";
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
    if (token.kind_ == TokenKind::kString) {
      dump += ' ' + quote(token.text_);
    } else if (!token.text_.empty()) {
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
