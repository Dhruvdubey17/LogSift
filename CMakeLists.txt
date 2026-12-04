cmake_minimum_required(VERSION 3.20)
project(LogSift LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# clang-tidy reads compile_commands.json to see each file's flags.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

enable_testing()

# doctest is one vendored header. SYSTEM keeps our warning flags off its code.
add_library(doctest INTERFACE)
target_include_directories(doctest SYSTEM INTERFACE third_party/doctest)

# Each stage of the query pipeline, in the order the data flows.
add_library(logsift_core
  src/timestamp.cpp
  src/lexer.cpp
  src/parser.cpp
  src/compiler.cpp
  src/disassembler.cpp
  src/fields.cpp
  src/vm.cpp
  src/aggregate.cpp
  src/mapped_file.cpp
  src/scanner.cpp
)
target_include_directories(logsift_core PUBLIC src)
# The scanner's worker threads are std::threads, which run on pthreads on Linux and macOS.
find_package(Threads REQUIRED)
target_link_libraries(logsift_core PUBLIC Threads::Threads)

add_executable(logsift_tests
  tests/doctest_main.cpp
  tests/golden.cpp
  tests/timestamp_test.cpp
  tests/lexer_test.cpp
  tests/parser_test.cpp
  tests/compiler_test.cpp
  tests/disassembler_test.cpp
  tests/fields_test.cpp
  tests/vm_test.cpp
  tests/aggregate_test.cpp
  tests/mapped_file_test.cpp
  tests/scanner_test.cpp
)
target_link_libraries(logsift_tests PRIVATE logsift_core doctest)
# Golden files are found by paths relative to the repo root.
add_test(NAME logsift_tests COMMAND logsift_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

add_executable(logsift src/main.cpp)
target_link_libraries(logsift PRIVATE logsift_core)

# The binary itself, run the way a user runs it.
add_test(NAME explain_prints_bytecode COMMAND logsift --explain [=[$4 == "ERROR"]=])
set_tests_properties(explain_prints_bytecode PROPERTIES
  PASS_REGULAR_EXPRESSION "0000  PUSH_FIELD 4\n0001  PUSH_CONST 0  ; \"ERROR\"\n0002  EQ")
add_test(NAME explain_reports_a_bad_query COMMAND logsift --explain [=[$6 >= and $4 == "ERROR"]=])
set_tests_properties(explain_reports_a_bad_query PROPERTIES
  PASS_REGULAR_EXPRESSION "error: expected a value after '>=' at column 7")
