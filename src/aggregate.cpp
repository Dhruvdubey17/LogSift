#include "aggregate.h"

#include <string>
#include <string_view>

using namespace std;

void Aggregator::add_line(string_view /*line*/) { ++count_; }

string Aggregator::result() const { return to_string(count_) + "\n"; }
