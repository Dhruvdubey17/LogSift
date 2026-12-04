#include "timestamp.h"

#include <doctest.h>

#include <optional>
#include <string_view>

using namespace std;

TEST_CASE("utc_seconds reads both forms as seconds since 1970 in UTC") {
  CHECK(utc_seconds("1970-01-01T00:00:00") == 0);
  CHECK(utc_seconds("2026-12-01T00:00:00") == 1796083200);
  CHECK(utc_seconds("2026-12-01 10:00:00") == 1796119200);
  CHECK(utc_seconds("1969-12-31T23:59:59") == -1);
  CHECK(utc_seconds("0000-01-01T00:00:00") == -62167219200);
  CHECK(utc_seconds("9999-12-31T23:59:59") == 253402300799);
}

TEST_CASE("utc_seconds knows which years have a February 29") {
  CHECK(utc_seconds("2024-02-29T23:59:59") == 1709251199);
  CHECK(utc_seconds("2000-02-29T00:00:00") == 951782400);
  CHECK_FALSE(utc_seconds("2026-02-29T00:00:00").has_value());
  CHECK_FALSE(utc_seconds("1900-02-29T00:00:00").has_value());
}

TEST_CASE("utc_seconds rejects dates and times that don't exist") {
  for (const string_view text : {
           "2026-13-01T00:00:00",
           "2026-00-01T00:00:00",
           "2026-12-00T00:00:00",
           "2026-04-31T00:00:00",
           "2026-12-32T00:00:00",
           "2026-12-01T24:00:00",
           "2026-12-01T00:60:00",
           "2026-12-01T00:00:60",
       }) {
    INFO("text: ", text);
    CHECK_FALSE(utc_seconds(text).has_value());
  }
}

TEST_CASE("utc_seconds reads the timestamp at the start and ignores what follows") {
  CHECK(utc_seconds("2026-12-01T10:00:00.123Z web1 INFO") == 1796119200);
  CHECK(utc_seconds("2026-12-01 10:00:00 web1 INFO") == 1796119200);
}

TEST_CASE("utc_seconds is empty when the text doesn't start with a timestamp") {
  for (const string_view text : {
           "",
           "2026-12-01",
           "2026-12-01T10:00",
           "2026-12-01x10:00:00",
           " 2026-12-01T10:00:00",
           "INFO 2026-12-01T10:00:00",
           "2026/12/01 10:00:00",
           "26-12-01 10:00:00",
       }) {
    INFO("text: ", text);
    CHECK_FALSE(utc_seconds(text).has_value());
  }
}
