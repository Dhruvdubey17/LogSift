# LogSift

Search and summarize multi-gigabyte log files with one query, faster than chaining grep and awk.

[![CI](https://github.com/Dhruvdubey17/LogSift/actions/workflows/ci.yml/badge.svg)](https://github.com/Dhruvdubey17/LogSift/actions/workflows/ci.yml)

<!-- DEMO GIF: put docs/demo.gif here (recorded by hand), as ![LogSift demo](docs/demo.gif) -->

```
$ logsift '$4 == "ERROR" and $6 >= 500' app.log
2026-12-01 10:00:01 web1 ERROR payments 512 timeout talking to db
2026-12-01 10:00:04 web1 ERROR auth 1500 timeout reading token

$ logsift '$4 == "ERROR" | count by $5' app.log
auth 1
payments 2
search 1
```

LogSift compiles the query into bytecode for its own small virtual machine, maps the file into memory and scans it on several threads. The same question with standard tools is `grep -F 'ERROR' app.log | awk '$6 >= 500'`.

## Build

You need a C++20 compiler and CMake 3.20 or newer, on Linux or macOS.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

The binary is `build/logsift`.

## Run

```
logsift [--threads N] '<query>' <file>...
logsift --explain '<query>'
```

```
logsift 'line contains "timeout"' app.log
logsift '$4 == "ERROR" and $6 >= 500' app.log
logsift 'time >= 2026-12-01T00:00:00 and time < 2026-12-02T00:00:00 and $4 == "ERROR"' app.log
logsift '$4 == "ERROR" | count by $5' app.log
logsift '$6 >= 500 | max $6' app.log web2.log
```

A filter alone prints the matching lines in file order. With more than one file, each line starts with its file's name, as grep does. A filter followed by `| count`, `sum`, `min` or `max` prints one result for all the files.

- `--threads N` sets the number of worker threads. The default is one per hardware thread.
- `--explain` prints the bytecode the query compiles to and reads no files.
- `--` ends the options, so a query can start with `-`.
- `-h` or `--help` prints the usage.

The exit code follows grep: 0 when a line matched, 1 when none did (a `count` of 0 included), and 2 on any error. A file that can't be read is reported and the other files are still searched. A bad query names the problem and points at it:

```
$ logsift '$6 >= and $4 == "ERROR"' app.log
error: expected a value after '>=' at column 7
$6 >= and $4 == "ERROR"
      ^
```

## The query language

A line is split on runs of spaces and tabs into fields `$1`, `$2` and so on. `line` is the whole line. `time` is the timestamp at the start of the line, in `YYYY-MM-DDTHH:MM:SS` or `YYYY-MM-DD HH:MM:SS` form, read as UTC.

```
query       := filter ( '|' aggregation )?
filter      := or_expr
or_expr     := and_expr ( 'or' and_expr )*
and_expr    := not_expr ( 'and' not_expr )*
not_expr    := 'not' not_expr | primary
primary     := '(' or_expr ')' | comparison
comparison  := value ( compare_op value | 'contains' STRING )
value       := FIELD | 'line' | 'time' | STRING | NUMBER | TIMESTAMP
compare_op  := '==' | '!=' | '<' | '<=' | '>' | '>='
aggregation := 'count' ( 'by' FIELD )?
             | ( 'sum' | 'min' | 'max' ) FIELD ( 'by' FIELD )?
```

A number compared with a field reads the field as a number. Two fields compare as numbers when both are numbers and as bytes otherwise. A field past the end of the line, or `time` on a line without a timestamp, makes the comparison false. `sum`, `min` and `max` skip lines where their field isn't a number. `by $N` prints one row per value of `$N`, sorted by its bytes.

## Results

Two seeded logs from `bench/gen_log.py`, timed by `bench/bench.py`. The numbers below are copied from [`bench/results/2026-12-04-apple-m3-5969d83.md`](bench/results/2026-12-04-apple-m3-5969d83.md); the JSON beside it has every run. The three questions are:

- filter: `grep -F 'ERROR' f | awk '$6 >= 500'` against `logsift '$4 == "ERROR" and $6 >= 500' f`
- count by: `grep -F 'ERROR' f | awk '{c[$5]++} END {for (k in c) print k, c[k]}'` against `logsift '$4 == "ERROR" | count by $5' f`
- substring: `grep -F 'timeout' f` against `logsift 'line contains "timeout"' f`

Before timing a pair, the script runs both commands and stops unless they print the same answer (the `count by` rows after sorting, since awk prints groups in no set order). In the generated logs `ERROR` appears only as the level in field 4, and field 6 is always a whole number, so each pair asks the same question.

Apple M3 (4 performance and 4 efficiency cores), 8 GB of memory, macOS 26.1. LogSift built with Apple clang version 17.0.0 (clang-1700.6.3.2) (Release) at commit 5969d83. grep (BSD grep, GNU compatible) 2.6.0-FreeBSD; awk version 20200816.

Each time is the median of 10 runs after 2 warmup runs, with `LC_ALL=C` and the output piped and thrown away. LogSift uses one thread per hardware thread. "In cache" is the share of the log in the page cache just after its runs; the rest is read from the SSD on every run.

| Log | Question | grep and awk | LogSift | Speedup | In cache |
|---|---|---|---|---|---|
| 1.0 GiB (1,073,741,804 bytes) | filter | 2.06 s | 0.16 s | 12.7x | 100% |
| 1.0 GiB (1,073,741,804 bytes) | count by | 2.02 s | 0.16 s | 12.8x | 100% |
| 1.0 GiB (1,073,741,804 bytes) | substring | 3.98 s | 0.24 s | 16.7x | 100% |
| 4.0 GiB (4,294,967,266 bytes) | filter | 8.49 s | 5.41 s | 1.6x | 41% |
| 4.0 GiB (4,294,967,266 bytes) | count by | 8.53 s | 5.90 s | 1.4x | 30% |
| 4.0 GiB (4,294,967,266 bytes) | substring | 15.80 s | 6.72 s | 2.4x | 31% |

LogSift on the 4.0 GiB (4,294,967,266 bytes) log by thread count, 28% or more of it in cache:

| Threads | filter | count by | substring |
|---|---|---|---|
| 1 | 15.57 s | 12.26 s | 13.52 s |
| 2 | 10.02 s | 10.02 s | 9.47 s |
| 4 | 7.83 s | 7.89 s | 7.81 s |
| 8 | 5.78 s | 5.84 s | 5.65 s |

More threads help on the 4 GiB log even though most of it comes from the SSD on every run, probably because each thread keeps another read in flight.

## Design decisions

### Queries compile to bytecode for a small virtual machine

The parser builds a syntax tree, and the compiler turns it into a flat list of fixed-width instructions for a stack machine, plus a table of constants. `and` and `or` compile to jumps, so they short-circuit. The compiler works out the deepest the value stack can get, and the VM sizes its stack once from that, so running a line allocates nothing. Fields are views into the line, found when an instruction asks for one. `--explain` prints the bytecode, and golden tests pin down the bytecode for each query. I chose this over walking the syntax tree on every line because a flat program is easy to print and to pin down in tests. I haven't measured a tree-walking version against it.

### The log is memory-mapped

`MappedFile` maps the whole file read-only and unmaps it in its destructor. A field is a `string_view` into the file, and cutting the file into chunks only means finding a newline. Reading into buffers was the alternative, but then a line can straddle two buffers and has to be stitched back together, and every byte is copied once more. The cost shows when a log is bigger than free memory: every chunk then arrives through page faults, as in the 4 GiB rows above. mmap is also why LogSift can't read from a pipe.

### A fixed 256 chunks, whatever the thread count

Every file is cut into 256 chunks on line ends, and with `--threads N`, worker k scans chunks k, k+N, k+2N and so on. The first plan was one chunk per thread, but then partial sums group differently at each thread count, and in a simulation a sum of fractions came out five different ways at 1, 2, 3, 4 and 8 threads. With fixed chunks merged in chunk order, the output is the same byte for byte at any thread count. Tests check every golden log at 1, 2, 3, 4 and 8 threads, and the log fuzzer checks that 1 and 3 threads agree.

### Each chunk is printed as soon as the chunks before it are done

Each chunk has a promise, kept by the worker that scans it, and the main thread waits on them in chunk order and prints each chunk's matches while the workers scan on ahead. Workers write only their own chunks' results, so there are no locks. The first version kept every match as a view into the file and printed after the whole scan. On the 4 GiB log those pages had left memory by then, so printing read most of the file again, and the filter took 16.97 s against 8.65 s for grep and awk ([`bench/results/2026-12-04-apple-m3.md`](bench/results/2026-12-04-apple-m3.md)). Copying each match into a buffer during the scan would also have avoided the second read, but it keeps every match in memory until the end.

### Comparisons work the way awk's do

Logs mix numbers and words in the same columns, and people expect `$6 >= 500` to be true for `1000`, as it is in awk. So a number against a field reads the field as a number, and two values from the line compare as numbers only when both are numbers (`$1 < $2` is true on `9 10`). A quoted string compares as bytes. A missing field or a field that isn't a number makes the comparison false, `!=` included, and never an error. The benchmark relies on this: it checks that LogSift and awk print the same answer.

## How it's tested

Tests come first, and doctest runs them through CTest. Golden files pin down each stage's output byte for byte: 30 queries for the lexer, 49 for the parser (errors included), 18 for the compiler's bytecode, 24 query and log pairs for the scan, and 24 command lines for the binary itself, checking its stdout, stderr and exit code. The VM's test cases are each named for the opcode they check.

Two libFuzzer targets run in CI for 60 seconds each. One feeds any bytes through the lexer, parser and compiler. The other scans any bytes as a log at two thread counts and fails if they disagree. Fuzzing confirmed that a long `and`/`or` chain overflowed the compiler's stack, so a query is now limited to 1000 comparisons (and 100 levels of nesting). The crashing input is saved in `tests/fuzz_regressions/` and replayed on every build.

CI runs on every push: builds and tests with GCC and Clang on Linux and macOS, clang-format, clang-tidy, AddressSanitizer with UndefinedBehaviorSanitizer, ThreadSanitizer and the fuzz runs.

## Limitations

- Fields split on spaces and tabs only. There's no JSON or CSV parsing.
- `contains` is a plain substring match. There are no regular expressions.
- Timestamps must start the line, in one of the two forms above, and are read as UTC. Anything after the 19th character, such as `.250Z`, is ignored, so a zone offset like `+02:00` isn't applied.
- Lines end at `\n`. In a log with CRLF line ends, the `\r` stays on the end of the last field.
- Sums are doubles. Whole numbers are exact up to 2^53, but a sum of fractions can show float error, such as `0.30000000000000004`.
- There's no reading from stdin, because a pipe can't be memory-mapped. Leaving out the file is a usage error.
- Linux and macOS only, because it uses `mmap`. The benchmarks so far ran on one Mac.
- It isn't tested on files that change while being read.
- A query can have at most 1000 comparisons and 100 levels of nesting.

## Slides

[`docs/LogSift.pptx`](docs/LogSift.pptx) is a 10-slide talk on the design, with speaker notes. It goes through the bytecode, the memory map, the fixed chunks and the in-order printing, and what each one does for speed, using the numbers above. It's set in Host Grotesk and Atkinson Hyperlegible Mono; without those fonts installed, PowerPoint falls back to its defaults.

## License

MIT. See `LICENSE`.
