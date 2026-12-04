// Proves CMake, doctest and CTest are wired together. The lexer tests replace it in M1.
#include <doctest.h>

TEST_CASE("the test runner runs a test") { CHECK(1 + 1 == 2); }
