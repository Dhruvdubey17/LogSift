#include "parser.h"

#include <doctest.h>

#include <string>
#include <string_view>

#include "golden.h"
#include "lexer.h"
#include "query_error.h"

using namespace std;

namespace {

string dump_value(const Value& value) {
  switch (value.kind_) {
    case ValueKind::kField:
      return "$" + to_string(value.field_);
    case ValueKind::kLine:
      return "line";
    case ValueKind::kTime:
      return "time";
    case ValueKind::kString:
      return quote(value.text_);
    case ValueKind::kNumber:
    case ValueKind::kTimestamp:
      return value.text_;
  }
  return "?";
}

string_view op_name(CompareOp op) {
  switch (op) {
    case CompareOp::kEq:
      return "==";
    case CompareOp::kNe:
      return "!=";
    case CompareOp::kLt:
      return "<";
    case CompareOp::kLe:
      return "<=";
    case CompareOp::kGt:
      return ">";
    case CompareOp::kGe:
      return ">=";
    case CompareOp::kContains:
      return "contains";
  }
  return "?";
}

// The tree as an S-expression: (operator operand operand).
string dump_expr(const Expr& expr) {
  switch (expr.kind_) {
    case ExprKind::kComparison: {
      const Comparison& comparison = expr.comparison_;
      return "(" + string(op_name(comparison.op_)) + " " + dump_value(comparison.left_) + " " +
             dump_value(comparison.right_) + ")";
    }
    case ExprKind::kAnd:
      return "(and " + dump_expr(*expr.left_) + " " + dump_expr(*expr.right_) + ")";
    case ExprKind::kOr:
      return "(or " + dump_expr(*expr.left_) + " " + dump_expr(*expr.right_) + ")";
    case ExprKind::kNot:
      return "(not " + dump_expr(*expr.left_) + ")";
  }
  return "?";
}

string run_parser(const string& query) {
  try {
    const Query parsed = parse(tokenize(query));
    if (parsed.filter_ == nullptr) {
      return "no filter\n";
    }
    return dump_expr(*parsed.filter_) + "\n";
  } catch (const QueryError& error) {
    return error_line(error);
  }
}

}  // namespace

TEST_CASE("parser golden files") { check_golden_queries("parser", run_parser); }
