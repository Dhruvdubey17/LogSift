#include "aggregate.h"

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "fields.h"
#include "parser.h"

using namespace std;

namespace {

void add_number(Totals& totals, double number) {
  if (totals.count_ == 0) {
    totals.min_ = number;
    totals.max_ = number;
  }
  ++totals.count_;
  totals.sum_ += number;
  totals.min_ = min(totals.min_, number);
  totals.max_ = max(totals.max_, number);
}

// "{}" prints a double in the shortest form that reads back the same: 632, not 632.000000.
optional<string> value_text(AggregateKind kind, const Totals& totals) {
  switch (kind) {
    case AggregateKind::kCount:
      return to_string(totals.count_);
    case AggregateKind::kSum:
      return format("{}", totals.sum_);
    case AggregateKind::kMin:
    case AggregateKind::kMax:
      if (totals.count_ == 0) {
        return nullopt;
      }
      return format("{}", kind == AggregateKind::kMin ? totals.min_ : totals.max_);
  }
  return nullopt;
}

}  // namespace

Aggregator::Aggregator(const Aggregation& aggregation) : aggregation_(aggregation) {}

void Aggregator::add_line(string_view line) {
  if (aggregation_.kind_ == AggregateKind::kCount) {
    ++all_.count_;
    return;
  }
  const optional<string_view> field = find_field(line, aggregation_.field_);
  if (!field.has_value()) {
    return;
  }
  const optional<double> number = read_number(*field);
  if (!number.has_value()) {
    return;
  }
  add_number(all_, *number);
}

string Aggregator::result() const {
  const optional<string> value = value_text(aggregation_.kind_, all_);
  if (!value.has_value()) {
    return "";
  }
  return *value + "\n";
}
