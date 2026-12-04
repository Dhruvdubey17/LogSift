// Scanner: takes a log's bytes and a Program, and gives back the lines that match, in file order.
// Each line is a view into the bytes, without its newline.
#pragma once

#include <string_view>
#include <vector>

#include "program.h"

std::vector<std::string_view> find_matching_lines(std::string_view text, const Program& program);
