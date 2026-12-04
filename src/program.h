// A compiled query: bytecode for the VM's stack machine, the constants it pushes, and the
// aggregation to run on the lines that match.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "parser.h"

enum class OpCode {
  kPushField,  // push field number `operand`
  kPushLine,   // push the whole line
  kPushTime,   // push the line's timestamp
  kPushConst,  // push constant number `operand`
  kEq,         // pop two values, push the result of comparing them
  kNe,
  kLt,
  kLe,
  kGt,
  kGe,
  kContains,
  kNot,  // pop a boolean, push its opposite
  // `and` and `or` short-circuit with these. When the top is false (or true), jump `operand`
  // instructions ahead and leave it as the answer. Otherwise pop it and carry on.
  kJumpIfFalse,
  kJumpIfTrue,
  kReturn,  // pop the answer: does the line match?
};

struct Instruction {
  OpCode op_;
  int operand_;  // field number, constant index or jump distance; 0 when the opcode takes none
};

struct Constant {
  ValueKind kind_;    // kString, kNumber or kTimestamp
  std::string text_;  // as the query wrote it, a string without its quotes
};

struct Program {
  std::vector<Instruction> code_;
  std::vector<Constant> constants_;
  int max_stack_ = 0;  // the deepest the value stack gets, so the VM can size it once
  std::optional<Aggregation> aggregation_;
};
