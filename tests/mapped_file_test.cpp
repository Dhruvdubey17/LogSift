#include "mapped_file.h"

#include <doctest.h>

#include <stdexcept>
#include <system_error>

TEST_CASE("MappedFile gives back the file's bytes exactly, without a final newline it lacks") {
  const MappedFile file("tests/golden/run/no_final_newline.log");
  CHECK(file.bytes() == "a 1\nb 2\nc 3");
}

TEST_CASE("MappedFile gives back no bytes for an empty file") {
  const MappedFile file("tests/golden/run/empty_log.log");
  CHECK(file.bytes().empty());
}

TEST_CASE("MappedFile names the path when the file can't be opened") {
  CHECK_THROWS_WITH_AS(MappedFile("tests/golden/run/no_such_file.log"),
                       "can't open tests/golden/run/no_such_file.log: No such file or directory",
                       std::system_error);
}

TEST_CASE("MappedFile refuses a directory") {
  CHECK_THROWS_WITH_AS(MappedFile("tests/golden"), "tests/golden is a directory",
                       std::runtime_error);
}
