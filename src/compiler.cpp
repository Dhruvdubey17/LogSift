#include "compiler.h"

#include <algorithm>
#include <utility>

#include "parser.h"
#include "program.h"

using namespace std;

namespace {

// How many values an instruction adds to the stack, or takes off when negative.
int stack_effect(OpCode op) {
  switch (op) {
    case OpCode::kPushField:
    case OpCode::kPushLine:
    case OpCode::kPushTime:
    case OpCode::kPushConst:
      return 1;
    case OpCode::kEq:
    case OpCode::kNe:
    case OpCode::kLt:
    case OpCode::kLe:
    case OpCode::kGt:
    case OpCode::kGe:
    case OpCode::kContains:
    case OpCode::kReturn:
      return -1;
    case OpCode::kNot:
      return 0;
    // A jump pops when it falls through. When it jumps, the value it leaves is the answer, the
    // same one depth the code it skips would have left.
    case OpCode::kJumpIfFalse:
    case OpCode::kJumpIfTrue:
      return -1;
  }
  return 0;
}

OpCode compare_opcode(CompareOp op) {
  switch (op) {
    case CompareOp::kEq:
      return OpCode::kEq;
    case CompareOp::kNe:
      return OpCode::kNe;
    case CompareOp::kLt:
      return OpCode::kLt;
    case CompareOp::kLe:
      return OpCode::kLe;
    case CompareOp::kGt:
      return OpCode::kGt;
    case CompareOp::kGe:
      return OpCode::kGe;
    case CompareOp::kContains:
      return OpCode::kContains;
  }
  return OpCode::kEq;
}

// Walks the tree and appends instructions to one Program, keeping track of the stack depth.
class Compiler {
 public:
  Program compile_query(const Query& query) {
    compile_comparison(query.filter_->comparison_);
    emit(OpCode::kReturn);
    return std::move(program_);
  }

 private:
  void compile_comparison(const Comparison& comparison) {
    compile_value(comparison.left_);
    compile_value(comparison.right_);
    emit(compare_opcode(comparison.op_));
  }

  void compile_value(const Value& value) {
    switch (value.kind_) {
      case ValueKind::kField:
        emit(OpCode::kPushField, value.field_);
        return;
      case ValueKind::kLine:
        emit(OpCode::kPushLine);
        return;
      case ValueKind::kTime:
        emit(OpCode::kPushTime);
        return;
      case ValueKind::kString:
      case ValueKind::kNumber:
      case ValueKind::kTimestamp:
        emit(OpCode::kPushConst, add_constant(value));
        return;
    }
  }

  int add_constant(const Value& value) {
    program_.constants_.push_back({value.kind_, value.text_});
    return static_cast<int>(program_.constants_.size()) - 1;
  }

  void emit(OpCode op, int operand = 0) {
    program_.code_.push_back({op, operand});
    depth_ += stack_effect(op);
    program_.max_stack_ = max(program_.max_stack_, depth_);
  }

  Program program_;
  int depth_ = 0;  // values on the stack after the last instruction emitted
};

}  // namespace

Program compile(const Query& query) { return Compiler().compile_query(query); }
