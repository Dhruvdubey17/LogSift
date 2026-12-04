#include "vm.h"

#include <charconv>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>

#include "parser.h"
#include "program.h"
#include "timestamp.h"

using namespace std;

namespace {

bool is_blank(char c) { return c == ' ' || c == '\t'; }

bool is_digit(char c) { return c >= '0' && c <= '9'; }

void skip_digits(string_view text, size_t& pos) {
  while (pos < text.size() && is_digit(text[pos])) {
    ++pos;
  }
}

// Text is a number when it's written the way a query writes one: an optional minus, digits, and
// an optional fraction. from_chars on its own would also take "inf", "nan" and ".5".
optional<double> read_number(string_view text) {
  size_t pos = text.starts_with('-') ? 1 : 0;
  const size_t digits_start = pos;
  skip_digits(text, pos);
  if (pos == digits_start) {
    return nullopt;
  }
  if (pos < text.size() && text[pos] == '.') {
    ++pos;
    const size_t fraction_start = pos;
    skip_digits(text, pos);
    if (pos == fraction_start) {
      return nullopt;
    }
  }
  if (pos != text.size()) {
    return nullopt;
  }
  double number = 0;
  const from_chars_result result = from_chars(text.data(), text.data() + text.size(), number);
  if (result.ec != errc{}) {
    return nullopt;  // too large for a double
  }
  return number;
}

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
        push(find_field(line, instruction.operand_));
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
