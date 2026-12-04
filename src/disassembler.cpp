#include "disassembler.h"

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include "lexer.h"
#include "parser.h"
#include "program.h"

using namespace std;

namespace {

string_view opcode_name(OpCode op) {
  switch (op) {
    case OpCode::kPushField:
      return "PUSH_FIELD";
    case OpCode::kPushLine:
      return "PUSH_LINE";
    case OpCode::kPushTime:
      return "PUSH_TIME";
    case OpCode::kPushConst:
      return "PUSH_CONST";
    case OpCode::kEq:
      return "EQ";
    case OpCode::kNe:
      return "NE";
    case OpCode::kLt:
      return "LT";
    case OpCode::kLe:
      return "LE";
    case OpCode::kGt:
      return "GT";
    case OpCode::kGe:
      return "GE";
    case OpCode::kContains:
      return "CONTAINS";
    case OpCode::kNot:
      return "NOT";
    case OpCode::kJumpIfFalse:
      return "JUMP_IF_FALSE";
    case OpCode::kJumpIfTrue:
      return "JUMP_IF_TRUE";
    case OpCode::kReturn:
      return "RETURN";
  }
  return "?";
}

string describe_constant(const Constant& constant) {
  return constant.kind_ == ValueKind::kString ? quote(constant.text_) : constant.text_;
}

// The instruction's name and operand, with a comment for anything the operand points to.
string describe_instruction(const Program& program, size_t index) {
  const Instruction& instruction = program.code_[index];
  const string_view name = opcode_name(instruction.op_);
  switch (instruction.op_) {
    case OpCode::kPushField:
      return format("{} {}", name, instruction.operand_);
    case OpCode::kPushConst:
      return format("{} {}  ; {}", name, instruction.operand_,
                    describe_constant(program.constants_[instruction.operand_]));
    case OpCode::kJumpIfFalse:
    case OpCode::kJumpIfTrue:
      return format("{} +{}  ; to {:04}", name, instruction.operand_, index + instruction.operand_);
    default:
      return string(name);
  }
}

string_view aggregate_name(AggregateKind kind) {
  switch (kind) {
    case AggregateKind::kCount:
      return "count";
    case AggregateKind::kSum:
      return "sum";
    case AggregateKind::kMin:
      return "min";
    case AggregateKind::kMax:
      return "max";
  }
  return "?";
}

string describe_aggregation(const Aggregation& aggregation) {
  string text(aggregate_name(aggregation.kind_));
  if (aggregation.field_ != 0) {
    text += format(" ${}", aggregation.field_);
  }
  if (aggregation.group_by_ != 0) {
    text += format(" by ${}", aggregation.group_by_);
  }
  return text;
}

}  // namespace

string disassemble(const Program& program) {
  string text;
  for (size_t index = 0; index < program.code_.size(); ++index) {
    text += format("{:04}  {}\n", index, describe_instruction(program, index));
  }
  text += format("max stack: {}\n", program.max_stack_);
  if (program.aggregation_.has_value()) {
    text += "aggregate: " + describe_aggregation(*program.aggregation_) + "\n";
  }
  return text;
}
