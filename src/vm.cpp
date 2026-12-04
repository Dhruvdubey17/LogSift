#include "vm.h"

#include <compare>
#include <cstddef>
#include <stdexcept>
#include <string_view>

#include "program.h"

using namespace std;

namespace {

bool is_blank(char c) { return c == ' ' || c == '\t'; }

// Fields are the runs of characters between spaces and tabs, counted from 1.
StackValue find_field(string_view line, int number) {
  size_t pos = 0;
  for (int field = 1;; ++field) {
    while (pos < line.size() && is_blank(line[pos])) {
      ++pos;
    }
    if (pos == line.size()) {
      return {};
    }
    const size_t start = pos;
    while (pos < line.size() && !is_blank(line[pos])) {
      ++pos;
    }
    if (field == number) {
      return {StackType::kText, line.substr(start, pos - start)};
    }
  }
}

// A missing value can't be ordered against anything, so every comparison with it is false.
partial_ordering compare(const StackValue& left, const StackValue& right) {
  if (left.type_ == StackType::kMissing || right.type_ == StackType::kMissing) {
    return partial_ordering::unordered;
  }
  return left.text_ <=> right.text_;
}

bool holds(OpCode op, partial_ordering order) {
  if (order == partial_ordering::unordered) {
    return false;
  }
  switch (op) {
    case OpCode::kEq:
      return order == 0;
    case OpCode::kNe:
      return order != 0;
    case OpCode::kLt:
      return order < 0;
    case OpCode::kLe:
      return order <= 0;
    case OpCode::kGt:
      return order > 0;
    case OpCode::kGe:
      return order >= 0;
    default:
      return false;
  }
}

StackValue boolean(bool truth) { return {StackType::kBool, {}, truth}; }

StackValue convert_constant(const Constant& constant) { return {StackType::kText, constant.text_}; }

}  // namespace

Vm::Vm(const Program& program) : program_(program), stack_(program.max_stack_) {
  for (const Constant& constant : program.constants_) {
    constants_.push_back(convert_constant(constant));
  }
}

bool Vm::run_on_line(string_view line) {
  top_ = 0;
  size_t next = 0;
  while (true) {
    const Instruction& instruction = program_.code_[next];
    switch (instruction.op_) {
      case OpCode::kPushField:
        push(find_field(line, instruction.operand_));
        break;
      case OpCode::kPushConst:
        push(constants_[instruction.operand_]);
        break;
      case OpCode::kEq:
      case OpCode::kNe:
      case OpCode::kLt:
      case OpCode::kLe:
      case OpCode::kGt:
      case OpCode::kGe: {
        const StackValue right = pop();
        const StackValue left = pop();
        push(boolean(holds(instruction.op_, compare(left, right))));
        break;
      }
      case OpCode::kReturn:
        return pop().truth_;
      default:
        throw logic_error("opcode not written yet");
    }
    ++next;
  }
}

void Vm::push(StackValue value) {
  stack_[top_] = value;
  ++top_;
}

StackValue Vm::pop() {
  --top_;
  return stack_[top_];
}
