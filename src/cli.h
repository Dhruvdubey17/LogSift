// CLI: takes logsift's command line and gives back its exit code, after printing the results to
// stdout and any errors to stderr. It reads the options, compiles the query once, and searches the
// files in the order given.
#pragma once

int run_cli(int argc, const char* const* argv);
