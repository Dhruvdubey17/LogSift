// VM: takes a compiled Program and runs it on one line of a log at a time, giving back whether
// the line matches. It's a stack machine whose stack is allocated once, so a line costs no memory.
#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

#include "program.h"

enum class StackType {
  kMissing,  // a field past the end of the line
  kText,     // from the line: a field or the whole line
  kString,   // a string from the query
  kNumber,
  kBool,
};

// One value on the VM's stack. Text points into the line or into the Program's constants.
struct StackValue {
  StackType type_ = StackType::kMissing;
  std::string_view text_;  // kText and kString
  double number_ = 0;      // kNumber
  bool truth_ = false;     // kBool
};

// Each Vm has its own stack, so each thread that runs a Program needs its own Vm.
// The Program must outlive the Vm.
class Vm {
 public:
  explicit Vm(const Program& program);

  // The line is passed without its newline.
  bool run_on_line(std::string_view line);

 private:
  void push(StackValue value);
  StackValue pop();
  [[nodiscard]] const StackValue& top() const;

  const Program& program_;
  std::vector<StackValue> constants_;  // the Program's constants, converted once
  std::vector<StackValue> stack_;      // max_stack_ slots, reused for every line
  size_t top_ = 0;                     // how many values are on the stack
};
