// Entry point: `logsift --explain '<query>'` prints the bytecode a query compiles to.
#include <exception>
#include <iostream>
#include <string_view>
#include <vector>

#include "compiler.h"
#include "disassembler.h"
#include "lexer.h"
#include "parser.h"
#include "query_error.h"

using namespace std;

int main(int argc, char** argv) {
  try {
    const vector<string_view> args(argv + 1, argv + argc);
    if (args.size() != 2 || args[0] != "--explain") {
      cerr << "usage: logsift --explain '<query>'\n";
      return 2;
    }
    cout << disassemble(compile(parse(tokenize(args[1]))));
    return 0;
  } catch (const QueryError& error) {
    cerr << "error: " << error.message_ << " at column " << error.column_ << '\n';
    return 2;
  } catch (const exception& error) {
    // Anything else, such as running out of memory, still ends with an error line and exit code 2.
    cerr << "error: " << error.what() << '\n';
    return 2;
  }
}
