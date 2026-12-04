// Entry point. The cli module reads the arguments and does the rest.
#include "cli.h"

// The standard fixes main's signature, so argv can't be made const here.
int main(int argc, char** argv) {  // NOLINT(misc-const-correctness)
  return run_cli(argc, argv);
}
