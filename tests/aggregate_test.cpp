#include "aggregate.h"

#include <doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "parser.h"

using namespace std;

namespace {

string aggregate(const Aggregation& aggregation, const vector<string_view>& lines) {
  Aggregator aggregator(aggregation);
  for (const string_view line : lines) {
    aggregator.add_line(line);
  }
  return aggregator.result();
}

// Two numbers in field 2, one field 2 that isn't a number, and one line without a field 2.
vector<string_view> mixed_lines() { return {"a 1", "b -2.5", "c x", "d"}; }

// Adds `left` to one Aggregator and `right` to another, then merges the second into the first.
string merged(const Aggregation& aggregation, const vector<string_view>& left,
              const vector<string_view>& right) {
  Aggregator first(aggregation);
  for (const string_view line : left) {
    first.add_line(line);
  }
  Aggregator second(aggregation);
  for (const string_view line : right) {
    second.add_line(line);
  }
  first.merge(second);
  return first.result();
}

// count, sum, min and max, each without and with a 'by'.
vector<Aggregation> every_aggregation() {
  vector<Aggregation> aggregations;
  for (const AggregateKind kind :
       {AggregateKind::kCount, AggregateKind::kSum, AggregateKind::kMin, AggregateKind::kMax}) {
    const int field = kind == AggregateKind::kCount ? 0 : 2;
    aggregations.push_back({kind, field, 0});
    aggregations.push_back({kind, field, 1});
  }
  return aggregations;
}

}  // namespace

TEST_CASE("count counts every line, with or without the field") {
  CHECK(aggregate({AggregateKind::kCount, 0, 0}, mixed_lines()) == "4\n");
  CHECK(aggregate({AggregateKind::kCount, 0, 0}, {}) == "0\n");
}

TEST_CASE("sum, min and max read the field as a number and skip lines where it isn't one") {
  CHECK(aggregate({AggregateKind::kSum, 2, 0}, mixed_lines()) == "-1.5\n");
  CHECK(aggregate({AggregateKind::kMin, 2, 0}, mixed_lines()) == "-2.5\n");
  CHECK(aggregate({AggregateKind::kMax, 2, 0}, mixed_lines()) == "1\n");
}

TEST_CASE("whole numbers print without a fraction") {
  CHECK(aggregate({AggregateKind::kSum, 1, 0}, {"120", "512"}) == "632\n");
  CHECK(aggregate({AggregateKind::kMax, 1, 0}, {"1500", "12.0"}) == "1500\n");
  // A big sum, as from latencies over a multi-gigabyte log, stays in digits.
  CHECK(aggregate({AggregateKind::kSum, 1, 0}, {"12500000000", "12500000000"}) == "25000000000\n");
  CHECK(aggregate({AggregateKind::kSum, 1, 0}, {"0.25", "0.5"}) == "0.75\n");
}

TEST_CASE("with no numbers, sum is 0 and min and max print nothing") {
  CHECK(aggregate({AggregateKind::kSum, 2, 0}, {"c x", "d"}) == "0\n");
  CHECK(aggregate({AggregateKind::kMin, 2, 0}, {"c x", "d"}).empty());
  CHECK(aggregate({AggregateKind::kMax, 2, 0}, {}).empty());
}

TEST_CASE("by gives one row per key, sorted by the key's bytes") {
  CHECK(aggregate({AggregateKind::kCount, 0, 1}, {"b x", "a y", "b z", "c"}) == "a 1\nb 2\nc 1\n");
  CHECK(aggregate({AggregateKind::kCount, 0, 1}, {"a", "B", "9", "10"}) == "10 1\n9 1\nB 1\na 1\n");
}

TEST_CASE("by skips lines without the field it groups on") {
  CHECK(aggregate({AggregateKind::kCount, 0, 2}, {"x a", "", "x", "y a"}) == "a 2\n");
  CHECK(aggregate({AggregateKind::kCount, 0, 2}, {"x"}).empty());
}

TEST_CASE("sum, min and max by a field skip lines where their own field isn't a number") {
  const vector<string_view> lines = {"b 2", "a 1", "b 3", "a x", "c x"};
  CHECK(aggregate({AggregateKind::kSum, 2, 1}, lines) == "a 1\nb 5\n");
  CHECK(aggregate({AggregateKind::kMin, 2, 1}, lines) == "a 1\nb 2\n");
  CHECK(aggregate({AggregateKind::kMax, 2, 1}, lines) == "a 1\nb 3\n");
}

TEST_CASE("merge gives what one Aggregator gives for all the lines") {
  const vector<string_view> first = {"b 2", "a 1", "c x"};
  const vector<string_view> second = {"b 3", "a -4", "d"};
  const vector<string_view> both = {"b 2", "a 1", "c x", "b 3", "a -4", "d"};
  for (const Aggregation& aggregation : every_aggregation()) {
    INFO("kind: ", static_cast<int>(aggregation.kind_), " by: ", aggregation.group_by_);
    CHECK(merged(aggregation, first, second) == aggregate(aggregation, both));
    CHECK(merged(aggregation, both, {}) == aggregate(aggregation, both));
    CHECK(merged(aggregation, {}, both) == aggregate(aggregation, both));
  }
}
