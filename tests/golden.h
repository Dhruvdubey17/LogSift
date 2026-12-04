// Golden-file tests: run one stage on every tests/golden/<stage>/<name>.query and compare its
// output byte for byte with <name>.expected next to it.
// Set LOGSIFT_UPDATE_GOLDEN=1 to rewrite the .expected files with the current output instead.
#pragma once

#include <functional>
#include <string>

#include "query_error.h"

// The query passed to run_stage has its final newline removed.
void check_golden_queries(const std::string& stage,
                          const std::function<std::string(const std::string& query)>& run_stage);

// One line, the way a golden file shows a QueryError.
std::string error_line(const QueryError& error);
