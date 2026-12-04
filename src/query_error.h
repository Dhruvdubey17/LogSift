// The error a bad query raises: what went wrong and the 1-based column where it went wrong.
#pragma once

#include <string>

struct QueryError {
  std::string message_;
  int column_;
};
