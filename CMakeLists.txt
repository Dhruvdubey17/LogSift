cmake_minimum_required(VERSION 3.20)
project(LogSift LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# clang-tidy reads compile_commands.json to see each file's flags.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# The fuzz targets link with a small main that replays saved inputs, so any compiler can build
# them. ON links them with libFuzzer instead, which needs a Clang that has it (Homebrew's LLVM, not
# Apple Clang). Everything then gets fuzzer coverage, AddressSanitizer and UBSan, and UBSan stops
# at its first error so the fuzzer sees it.
option(LOGSIFT_FUZZ "Build the fuzz targets with libFuzzer" OFF)
if(LOGSIFT_FUZZ)
  add_compile_options(-fsanitize=fuzzer-no-link,address,undefined -fno-sanitize-recover=undefined)
  add_link_options(-fsanitize=address,undefined)
endif()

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

# Searching a file: the bytes come through MappedFile and the scan runs on worker threads.
add_test(NAME run_prints_matching_lines
  COMMAND logsift [=[$4 == "ERROR" and $6 >= 500]=] tests/golden/run/error_and_slow.log
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(run_prints_matching_lines PROPERTIES PASS_REGULAR_EXPRESSION
  "^2026-12-01 10:00:01 web1 ERROR payments 512 timeout talking to db\n2026-12-01 10:00:04 web1 ERROR auth 1500 timeout reading token\n$")
add_test(NAME run_with_threads
  COMMAND logsift --threads 3 [=[$4 == "ERROR" | count by $5]=] tests/golden/run/count_by.log
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(run_with_threads PROPERTIES PASS_REGULAR_EXPRESSION
  "^auth 1\npayments 2\nsearch 1\n$")
add_test(NAME run_reports_a_missing_file
  COMMAND logsift [=[line contains "x"]=] tests/golden/run/no_such_file.log
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(run_reports_a_missing_file PROPERTIES PASS_REGULAR_EXPRESSION
  "error: can't open tests/golden/run/no_such_file.log: No such file or directory")
add_test(NAME run_rejects_zero_threads
  COMMAND logsift --threads 0 [=[line contains "x"]=] tests/golden/run/empty_log.log
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(run_rejects_zero_threads PROPERTIES PASS_REGULAR_EXPRESSION
  "error: --threads needs a whole number of at least 1")

# A fuzz target is one file in tests/fuzz/, linked with libFuzzer or with the replay main.
function(add_fuzz_target name)
  add_executable(${name} tests/fuzz/${name}.cpp)
  target_link_libraries(${name} PRIVATE logsift_core)
  if(LOGSIFT_FUZZ)
    target_link_options(${name} PRIVATE -fsanitize=fuzzer)
  else()
    target_sources(${name} PRIVATE tests/fuzz/replay_main.cpp)
  endif()
endfunction()
add_fuzz_target(query_fuzzer)
add_fuzz_target(log_fuzzer)

# The fuzz targets replayed on saved inputs: every golden query must end in a Program or a
# QueryError, and every golden log must scan the same at 1 and 3 threads.
file(GLOB golden_queries CONFIGURE_DEPENDS tests/golden/*/*.query)
add_test(NAME query_fuzzer_replays_golden_queries COMMAND query_fuzzer ${golden_queries})
file(GLOB golden_logs CONFIGURE_DEPENDS tests/golden/run/*.log)
add_test(NAME log_fuzzer_replays_golden_logs COMMAND log_fuzzer ${golden_logs})

# Every input that once crashed a fuzz target is replayed on every build. The folder names the
# target.
foreach(target query log)
  file(GLOB inputs CONFIGURE_DEPENDS tests/fuzz_regressions/${target}/*)
  foreach(input ${inputs})
    get_filename_component(name ${input} NAME)
    add_test(NAME fuzz_regression_${target}_${name} COMMAND ${target}_fuzzer ${input})
  endforeach()
endforeach()
