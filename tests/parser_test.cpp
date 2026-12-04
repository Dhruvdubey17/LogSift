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

string_view aggregate_name(AggregateKind kind) {
  switch (kind) {
    case AggregateKind::kCount:
      return "count";
    case AggregateKind::kSum:
      return "sum";
    case AggregateKind::kMin:
      return "min";
    case AggregateKind::kMax:
      return "max";
  }
  return "?";
}

string dump_aggregation(const Aggregation& aggregation) {
  string dump = "| " + string(aggregate_name(aggregation.kind_));
  if (aggregation.field_ != 0) {
    dump += " $" + to_string(aggregation.field_);
  }
  if (aggregation.group_by_ != 0) {
    dump += " by $" + to_string(aggregation.group_by_);
  }
  return dump + "\n";
}

string run_parser(const string& query) {
  try {
    const Query parsed = parse(tokenize(query));
    if (parsed.filter_ == nullptr) {
      return "no filter\n";
    }
    string dump = dump_expr(*parsed.filter_) + "\n";
    if (parsed.aggregation_.has_value()) {
      dump += dump_aggregation(*parsed.aggregation_);
    }
    return dump;
  } catch (const QueryError& error) {
    return error_line(error);
  }
}

}  // namespace

TEST_CASE("parser golden files") { check_golden_queries("parser", run_parser); }

// Each comparison in an `and` or `or` chain makes the tree one level deeper, and a chain of 80,000
// overflowed the compiler's stack (tests/fuzz_regressions/query/).
TEST_CASE("a query may have 1000 comparisons but not more") {
  string query = "$1 == 1";
  for (int i = 1; i < 1000; ++i) {
    query += " or $1 == 1";
  }
  CHECK_NOTHROW(parse(tokenize(query)));
  query += " and $2 == 2";
  const int column = static_cast<int>(query.rfind('$')) + 1;
  CHECK(run_parser(query) == error_line({"more than 1000 comparisons", column}));
}
