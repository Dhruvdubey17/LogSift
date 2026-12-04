// Compiler: takes the parser's syntax tree and gives back a Program, the bytecode the VM runs on
// each line. It can't fail: the parser has already rejected every bad query.
#pragma once

#include "parser.h"
#include "program.h"

Program compile(const Query& query);
