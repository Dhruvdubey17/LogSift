// Golden-file tests: run one stage on every tests/golden/<stage>/<name>.query and compare its
// output byte for byte with <name>.expected next to it. Run tests also read <name>.log.
// Set LOGSIFT_UPDATE_GOLDEN=1 to rewrite the .expected files with the current output instead.
#pragma once

#include <functional>
#include <string>

#include "query_error.h"

// The query passed to run_stage has its final newline removed.
void check_golden_queries(const std::string& stage,
                          const std::function<std::string(const std::string& query)>& run_stage);

// For run tests: the query has its final newline removed, and the log is passed exactly as it is,
// final newline or not.
void check_golden_runs(
    const std::string& stage,
    const std::function<std::string(const std::string& query, const std::string& log)>& run);

// One line, the way a golden file shows a QueryError.
std::string error_line(const QueryError& error);
