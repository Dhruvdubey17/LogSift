#include "fields.h"

#include <doctest.h>

#include <optional>
#include <string_view>

using namespace std;

TEST_CASE("find_field counts runs of non-blank characters from 1") {
  CHECK(find_field("  a \t bb c", 1) == "a");
  CHECK(find_field("  a \t bb c", 2) == "bb");
  CHECK(find_field("  a \t bb c", 3) == "c");
  CHECK_FALSE(find_field("  a \t bb c", 4).has_value());
  CHECK_FALSE(find_field("", 1).has_value());
  CHECK_FALSE(find_field(" \t ", 1).has_value());
}

TEST_CASE("read_number takes only what a query would write as a number") {
  CHECK(read_number("500") == 500);
  CHECK(read_number("-3") == -3);
  CHECK(read_number("12.5") == 12.5);
  for (const string_view text :
       {"", "-", "500ms", "1e3", "inf", "nan", "+5", ".5", "5.", "1,000"}) {
    INFO("text: ", text);
    CHECK_FALSE(read_number(text).has_value());
  }
}
