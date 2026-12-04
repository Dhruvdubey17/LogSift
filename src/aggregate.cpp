#include "aggregate.h"

#include <algorithm>
#include <cmath>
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

void merge_totals(Totals& into, const Totals& from) {
  if (from.count_ == 0) {
    return;
  }
  if (into.count_ == 0) {
    into = from;
    return;
  }
  into.count_ += from.count_;
  into.sum_ += from.sum_;
  into.min_ = min(into.min_, from.min_);
  into.max_ = max(into.max_, from.max_);
}

optional<double> number_in_field(string_view line, int field) {
  const optional<string_view> text = find_field(line, field);
  if (!text.has_value()) {
    return nullopt;
  }
  return read_number(*text);
}

// Whole numbers print as integers, as awk prints them, so a big sum isn't 2.5e+10. Anything else
// prints in the shortest form that reads back the same.
string number_text(double number) {
  if (number == trunc(number)) {
    return format("{:.0f}", number);
  }
  return format("{}", number);
}

optional<string> value_text(AggregateKind kind, const Totals& totals) {
  switch (kind) {
    case AggregateKind::kCount:
      return to_string(totals.count_);
    case AggregateKind::kSum:
      return number_text(totals.sum_);
    case AggregateKind::kMin:
    case AggregateKind::kMax:
      if (totals.count_ == 0) {
        return nullopt;
      }
      return number_text(kind == AggregateKind::kMin ? totals.min_ : totals.max_);
  }
  return nullopt;
}

}  // namespace

Aggregator::Aggregator(const Aggregation& aggregation) : aggregation_(aggregation) {}

// count adds a 0 for each line, so its answer is how many numbers were added.
void Aggregator::add_line(string_view line) {
  const optional<double> number = aggregation_.kind_ == AggregateKind::kCount
                                      ? 0.0
                                      : number_in_field(line, aggregation_.field_);
  if (!number.has_value()) {
    return;
  }
  Totals* totals = totals_for(line);
  if (totals == nullptr) {
    return;
  }
  add_number(*totals, *number);
}

void Aggregator::merge(const Aggregator& other) {
  merge_totals(all_, other.all_);
  for (const auto& [key, totals] : other.groups_) {
    merge_totals(groups_[key], totals);
  }
}

string Aggregator::result() const {
  if (aggregation_.group_by_ == 0) {
    const optional<string> value = value_text(aggregation_.kind_, all_);
    return value.has_value() ? *value + "\n" : "";
  }
  string text;
  for (const auto& [key, totals] : groups_) {
    const optional<string> value = value_text(aggregation_.kind_, totals);
    if (value.has_value()) {
      text += key + " " + *value + "\n";
    }
  }
  return text;
}

// Null when the line has no field to group on. A group is made the first time its key is seen,
// so a line allocates only when it starts a new group.
Totals* Aggregator::totals_for(string_view line) {
  if (aggregation_.group_by_ == 0) {
    return &all_;
  }
  const optional<string_view> key = find_field(line, aggregation_.group_by_);
  if (!key.has_value()) {
    return nullptr;
  }
  auto group = groups_.find(*key);
  if (group == groups_.end()) {
    group = groups_.emplace(string(*key), Totals{}).first;
  }
  return &group->second;
}
