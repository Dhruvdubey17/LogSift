# LogSift

LogSift is a command-line tool for searching and summarizing large log files with a small query language. Each query will be compiled into bytecode and run on LogSift's own virtual machine.

The project is in early development. The repo has the build and the test suite so far, and nothing else runs yet.

## Build

You need a C++20 compiler and CMake 3.20 or newer.

```
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

## License

MIT. See `LICENSE`.
