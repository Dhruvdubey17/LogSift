// Disassembler: takes a Program and gives back readable text, one line per instruction, then the
// stack size and the aggregation. --explain prints it and the compiler's golden tests compare it.
#pragma once

#include <string>

#include "program.h"

std::string disassemble(const Program& program);
