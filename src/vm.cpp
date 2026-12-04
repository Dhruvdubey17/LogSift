#include "vm.h"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "fields.h"
#include "parser.h"
#include "program.h"
#include "timestamp.h"

using namespace std;

namespace {

// A field past the end of the line is missing.
StackValue field_value(string_view line, int number) {
  const optional<string_view> field = find_field(line, number);
  if (!field.has_value()) {
    return {};
  }
  return {StackType::kText, *field};
}

optional<double> as_number(const StackValue& value) {
  if (value.type_ == StackType::kNumber) {
    return value.number_;
  }
  return read_number(value.text_);
}

// Text that isn't a number can't be ordered against a number.
partial_ordering compare_as_numbers(const StackValue& left, const StackValue& right) {
  const optional<double> left_number = as_number(left);
  const optional<double> right_number = as_number(right);
  if (!left_number.has_value() || !right_number.has_value()) {
    return partial_ordering::unordered;
  }
  return *left_number <=> *right_number;
}

// A missing value can't be ordered against anything, so every comparison with it is false.
partial_ordering compare(const StackValue& left, const StackValue& right) {
  if (left.type_ == StackType::kMissing || right.type_ == StackType::kMissing) {
    return partial_ordering::unordered;
  }
  if (left.type_ == StackType::kNumber || right.type_ == StackType::kNumber) {
    return compare_as_numbers(left, right);
  }
  // Two values from the line compare the way awk compares them: as numbers when both are numbers.
  if (left.type_ == StackType::kText && right.type_ == StackType::kText) {
    const partial_ordering order = compare_as_numbers(left, right);
    if (order != partial_ordering::unordered) {
      return order;
    }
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

bool contains(const StackValue& text, const StackValue& part) {
  if (text.type_ == StackType::kMissing) {
    return false;
  }
  return text.text_.find(part.text_) != string_view::npos;
}

StackValue boolean(bool truth) { return {StackType::kBool, {}, 0, truth}; }

StackValue number_value(optional<double> number) {
  if (!number.has_value()) {
    return {};
  }
  return {StackType::kNumber, {}, *number};
}

// A time is its seconds since 1970, so it compares as a number. Missing when the text doesn't start
// with a timestamp.
StackValue time_value(string_view text) {
  const optional<int64_t> seconds = utc_seconds(text);
  if (!seconds.has_value()) {
    return {};
  }
  return {StackType::kNumber, {}, static_cast<double>(*seconds)};
}

StackValue convert_constant(const Constant& constant) {
  switch (constant.kind_) {
    case ValueKind::kNumber:
      // Only a number too large for a double fails here, and it then matches nothing.
      return number_value(read_number(constant.text_));
    case ValueKind::kTimestamp:
      return time_value(constant.text_);
    default:
      return {StackType::kString, constant.text_};
  }
}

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
        push(field_value(line, instruction.operand_));
        break;
      case OpCode::kPushLine:
        push({StackType::kText, line});
        break;
      case OpCode::kPushTime:
        push(time_value(line));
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
      case OpCode::kContains: {
        const StackValue part = pop();
        const StackValue text = pop();
        push(boolean(contains(text, part)));
        break;
      }
      case OpCode::kNot:
        push(boolean(!pop().truth_));
        break;
      // A jump that's taken leaves its value on the stack as the answer to the `and` or `or`.
      case OpCode::kJumpIfFalse:
        if (!top().truth_) {
          next += instruction.operand_;
          continue;
        }
        pop();
        break;
      case OpCode::kJumpIfTrue:
        if (top().truth_) {
          next += instruction.operand_;
          continue;
        }
        pop();
        break;
      case OpCode::kReturn:
        return pop().truth_;
    }
    ++next;
  }
}

void Vm::push(StackValue value) {
  stack_[top_] = value;
  ++top_;
}

const StackValue& Vm::top() const { return stack_[top_ - 1]; }

StackValue Vm::pop() {
  --top_;
  return stack_[top_];
}
