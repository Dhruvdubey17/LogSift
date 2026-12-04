#include "parser.h"

#include <charconv>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "lexer.h"
#include "query_error.h"

using namespace std;

namespace {

// Each '(' and 'not' costs a few stack frames, so a limit stops a hostile query from overflowing
// the stack. Real queries come nowhere near it.
constexpr int kMaxNesting = 100;

// Each comparison in an `and` or `or` chain puts the tree one level deeper, and the compiler and
// the tree's destructor walk it recursively. A chain of 80,000 comparisons overflowed the stack.
constexpr int kMaxComparisons = 1000;

unique_ptr<Expr> make_comparison(Comparison comparison) {
  auto expr = make_unique<Expr>();
  expr->kind_ = ExprKind::kComparison;
  expr->comparison_ = std::move(comparison);
  return expr;
}

// For kAnd and kOr.
unique_ptr<Expr> make_binary(ExprKind kind, unique_ptr<Expr> left, unique_ptr<Expr> right) {
  auto expr = make_unique<Expr>();
  expr->kind_ = kind;
  expr->left_ = std::move(left);
  expr->right_ = std::move(right);
  return expr;
}

unique_ptr<Expr> make_not(unique_ptr<Expr> operand) {
  auto expr = make_unique<Expr>();
  expr->kind_ = ExprKind::kNot;
  expr->left_ = std::move(operand);
  return expr;
}

// A field token is '$' and digits. Field numbers start at 1 and must fit in an int.
int field_number(const Token& token) {
  const string_view digits = string_view(token.text_).substr(1);
  int number = 0;
  const from_chars_result result = from_chars(digits.data(), digits.data() + digits.size(), number);
  if (result.ec != errc{}) {
    throw QueryError{"field " + token.text_ + " is too large", token.column_};
  }
  if (number == 0) {
    throw QueryError{"there is no field $0", token.column_};
  }
  return number;
}

bool is_text(const Value& value) {
  return value.kind_ == ValueKind::kField || value.kind_ == ValueKind::kLine ||
         value.kind_ == ValueKind::kString;
}

bool is_time(const Value& value) {
  return value.kind_ == ValueKind::kTime || value.kind_ == ValueKind::kTimestamp;
}

// time and timestamps compare only with each other, and contains needs text on its left. The
// error points at the value that doesn't fit.
void check_types(const Comparison& comparison) {
  const Value& left = comparison.left_;
  const Value& right = comparison.right_;
  if (comparison.op_ == CompareOp::kContains) {
    if (!is_text(left)) {
      throw QueryError{"contains needs a field, line or string on its left", left.column_};
    }
    return;
  }
  if (is_time(left) == is_time(right)) {
    return;
  }
  const Value& time_side = is_time(left) ? left : right;
  const Value& other_side = is_time(left) ? right : left;
  const string message = time_side.kind_ == ValueKind::kTime
                             ? "time can only be compared with a timestamp"
                             : "a timestamp can only be compared with time";
  throw QueryError{message, other_side.column_};
}

// How a token is shown in an error message: as it was written, in single quotes.
string spelling(const Token& token) {
  const string text = token.kind_ == TokenKind::kString ? quote(token.text_) : token.text_;
  return "'" + text + "'";
}

// Reads the tokens left to right. Each parse_ method reads one grammar rule, written above it.
class Parser {
 public:
  explicit Parser(const vector<Token>& tokens) : tokens_(tokens) {}

  // query := filter ( '|' aggregation )?
  // filter := or_expr
  Query parse_query() {
    Query query;
    query.filter_ = parse_or();
    if (!accept(TokenKind::kPipe)) {
      expect_end("'and', 'or', '|' or the end of the query");
      return query;
    }
    query.aggregation_ = parse_aggregation();
    expect_end("the end of the query");
    return query;
  }

 private:
  // or_expr := and_expr ( 'or' and_expr )*
  unique_ptr<Expr> parse_or() {
    unique_ptr<Expr> expr = parse_and();
    while (accept(TokenKind::kOr)) {
      unique_ptr<Expr> right = parse_and();
      expr = make_binary(ExprKind::kOr, std::move(expr), std::move(right));
    }
    return expr;
  }

  // and_expr := not_expr ( 'and' not_expr )*
  unique_ptr<Expr> parse_and() {
    unique_ptr<Expr> expr = parse_not();
    while (accept(TokenKind::kAnd)) {
      unique_ptr<Expr> right = parse_not();
      expr = make_binary(ExprKind::kAnd, std::move(expr), std::move(right));
    }
    return expr;
  }

  // not_expr := 'not' not_expr | primary
  unique_ptr<Expr> parse_not() {
    if (!accept(TokenKind::kNot)) {
      return parse_primary();
    }
    enter_nesting();
    unique_ptr<Expr> operand = parse_not();
    leave_nesting();
    return make_not(std::move(operand));
  }

  // primary := '(' or_expr ')' | comparison
  unique_ptr<Expr> parse_primary() {
    if (!accept(TokenKind::kLeftParen)) {
      return parse_comparison();
    }
    enter_nesting();
    unique_ptr<Expr> expr = parse_or();
    if (!accept(TokenKind::kRightParen)) {
      fail_expected("')'");
    }
    leave_nesting();
    return expr;
  }

  // comparison := value ( compare_op value | 'contains' STRING )
  unique_ptr<Expr> parse_comparison() {
    count_comparison();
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
    check_types(comparison);
    return make_comparison(std::move(comparison));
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
        return {ValueKind::kField, field_number(token), "", token.column_};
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

  // aggregation := 'count' ( 'by' FIELD )?
  //              | ( 'sum' | 'min' | 'max' ) FIELD ( 'by' FIELD )?
  Aggregation parse_aggregation() {
    Aggregation aggregation{parse_aggregate_kind(), 0, 0};
    if (aggregation.kind_ != AggregateKind::kCount) {
      aggregation.field_ = parse_field();
    }
    if (accept(TokenKind::kBy)) {
      aggregation.group_by_ = parse_field();
    }
    return aggregation;
  }

  AggregateKind parse_aggregate_kind() {
    switch (peek().kind_) {
      case TokenKind::kCount:
        advance();
        return AggregateKind::kCount;
      case TokenKind::kSum:
        advance();
        return AggregateKind::kSum;
      case TokenKind::kMin:
        advance();
        return AggregateKind::kMin;
      case TokenKind::kMax:
        advance();
        return AggregateKind::kMax;
      default:
        fail_expected("count, sum, min or max");
    }
  }

  // A field where nothing else fits: after sum, min, max and by.
  int parse_field() {
    if (peek().kind_ != TokenKind::kField) {
      fail_expected("a field");
    }
    return parse_value().field_;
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

  void expect_end(const string& what) const {
    if (peek().kind_ != TokenKind::kEnd) {
      fail_expected(what);
    }
  }

  // Called just after reading a '(' or a 'not'.
  void enter_nesting() {
    ++nesting_;
    if (nesting_ > kMaxNesting) {
      const string message = "nested more than " + to_string(kMaxNesting) + " levels deep";
      throw QueryError{message, tokens_[next_ - 1].column_};
    }
  }

  void leave_nesting() { --nesting_; }

  // Called at the first token of each comparison.
  void count_comparison() {
    ++comparisons_;
    if (comparisons_ > kMaxComparisons) {
      throw QueryError{"more than " + to_string(kMaxComparisons) + " comparisons", peek().column_};
    }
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
  size_t next_ = 0;      // index of the next token to read; the last token is always kEnd
  int nesting_ = 0;      // how many '(' and 'not' enclose the current token
  int comparisons_ = 0;  // how many comparisons have been read so far
};

}  // namespace

Query parse(const vector<Token>& tokens) { return Parser(tokens).parse_query(); }
