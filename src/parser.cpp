#include "parser.h"

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "lexer.h"
#include "query_error.h"

using namespace std;

namespace {

// How a token is shown in an error message: as it was written, in single quotes.
string spelling(const Token& token) {
  const string text = token.kind_ == TokenKind::kString ? quote(token.text_) : token.text_;
  return "'" + text + "'";
}

// Reads the tokens left to right. Each parse_ method reads one grammar rule, written above it.
class Parser {
 public:
  explicit Parser(const vector<Token>& tokens) : tokens_(tokens) {}

  // query := filter
  Query parse_query() {
    Query query;
    query.filter_ = parse_comparison();
    if (peek().kind_ != TokenKind::kEnd) {
      fail_expected("'and', 'or', '|' or the end of the query");
    }
    return query;
  }

 private:
  // comparison := value ( compare_op value | 'contains' STRING )
  unique_ptr<Expr> parse_comparison() {
    Comparison comparison;
    comparison.left_ = parse_value();
    if (accept(TokenKind::kContains)) {
      if (peek().kind_ != TokenKind::kString) {
        fail_expected("a string");
      }
      comparison.op_ = CompareOp::kContains;
    } else {
      comparison.op_ = parse_compare_op();
    }
    comparison.right_ = parse_value();
    return make_unique<Expr>(Expr{ExprKind::kComparison, std::move(comparison)});
  }

  // compare_op := '==' | '!=' | '<' | '<=' | '>' | '>='
  CompareOp parse_compare_op() {
    switch (peek().kind_) {
      case TokenKind::kEq:
        advance();
        return CompareOp::kEq;
      case TokenKind::kNe:
        advance();
        return CompareOp::kNe;
      case TokenKind::kLt:
        advance();
        return CompareOp::kLt;
      case TokenKind::kLe:
        advance();
        return CompareOp::kLe;
      case TokenKind::kGt:
        advance();
        return CompareOp::kGt;
      case TokenKind::kGe:
        advance();
        return CompareOp::kGe;
      default:
        fail_expected("a comparison such as '==' or 'contains'");
    }
  }

  // value := FIELD | 'line' | 'time' | STRING | NUMBER | TIMESTAMP
  Value parse_value() {
    const Token& token = peek();
    switch (token.kind_) {
      case TokenKind::kField:
        advance();
        return {ValueKind::kField, stoi(token.text_.substr(1)), "", token.column_};
      case TokenKind::kLine:
        advance();
        return {ValueKind::kLine, 0, "", token.column_};
      case TokenKind::kTime:
        advance();
        return {ValueKind::kTime, 0, "", token.column_};
      case TokenKind::kString:
        advance();
        return {ValueKind::kString, 0, token.text_, token.column_};
      case TokenKind::kNumber:
        advance();
        return {ValueKind::kNumber, 0, token.text_, token.column_};
      case TokenKind::kTimestamp:
        advance();
        return {ValueKind::kTimestamp, 0, token.text_, token.column_};
      default:
        fail_expected("a value");
    }
  }

  [[nodiscard]] const Token& peek() const { return tokens_[next_]; }

  void advance() { ++next_; }

  // Reads the next token only if it's of this kind.
  bool accept(TokenKind kind) {
    if (peek().kind_ != kind) {
      return false;
    }
    advance();
    return true;
  }

  // The error points at the next token, and names the token before it when there is one.
  [[noreturn]] void fail_expected(const string& what) const {
    string message = "expected " + what;
    if (next_ > 0) {
      message += " after " + spelling(tokens_[next_ - 1]);
    }
    throw QueryError{message, peek().column_};
  }

  const vector<Token>& tokens_;
  size_t next_ = 0;  // index of the next token to read; the last token is always kEnd
};

}  // namespace

Query parse(const vector<Token>& tokens) { return Parser(tokens).parse_query(); }
