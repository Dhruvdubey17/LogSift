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
  src/lexer.cpp
  src/parser.cpp
  src/compiler.cpp
  src/disassembler.cpp
)
target_include_directories(logsift_core PUBLIC src)

add_executable(logsift_tests
  tests/doctest_main.cpp
  tests/golden.cpp
  tests/lexer_test.cpp
  tests/parser_test.cpp
  tests/compiler_test.cpp
  tests/disassembler_test.cpp
)
target_link_libraries(logsift_tests PRIVATE logsift_core doctest)
# Golden files are found by paths relative to the repo root.
add_test(NAME logsift_tests COMMAND logsift_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
