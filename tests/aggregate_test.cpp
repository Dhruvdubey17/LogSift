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
}

TEST_CASE("with no numbers, sum is 0 and min and max print nothing") {
  CHECK(aggregate({AggregateKind::kSum, 2, 0}, {"c x", "d"}) == "0\n");
  CHECK(aggregate({AggregateKind::kMin, 2, 0}, {"c x", "d"}).empty());
  CHECK(aggregate({AggregateKind::kMax, 2, 0}, {}).empty());
}
