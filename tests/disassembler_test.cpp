#include "disassembler.h"

#include <doctest.h>

#include "parser.h"
#include "program.h"

TEST_CASE("disassemble shows operands, constants, jump targets and the aggregation") {
  Program program;
  program.code_ = {
      {OpCode::kPushField, 4}, {OpCode::kPushConst, 0}, {OpCode::kEq, 0}, {OpCode::kJumpIfFalse, 4},
      {OpCode::kPushField, 6}, {OpCode::kPushConst, 1}, {OpCode::kGe, 0}, {OpCode::kReturn, 0},
  };
  program.constants_ = {{ValueKind::kString, "ERROR"}, {ValueKind::kNumber, "500"}};
  program.max_stack_ = 2;
  program.aggregation_ = Aggregation{AggregateKind::kCount, 0, 5};

  CHECK(disassemble(program) == R"(0000  PUSH_FIELD 4
0001  PUSH_CONST 0  ; "ERROR"
0002  EQ
0003  JUMP_IF_FALSE +4  ; to 0007
0004  PUSH_FIELD 6
0005  PUSH_CONST 1  ; 500
0006  GE
0007  RETURN
max stack: 2
aggregate: count by $5
)");
}
