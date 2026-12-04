// Stands in for libFuzzer in a normal build: runs the fuzz target once on each file named on the
// command line, so CTest can replay saved inputs with any compiler.
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

// The fuzz target's name is libFuzzer's, so it can't follow the naming rules.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data,  // NOLINT(readability-identifier-naming)
                                      size_t size);

namespace {

// Exactly the file's size, so a sanitizer sees any read past the end as it would under libFuzzer.
vector<char> read_bytes(const string& path) {
  ifstream file(path, ios::binary);
  if (!file) {
    throw runtime_error("can't open " + path);
  }
  vector<char> bytes(filesystem::file_size(path));
  file.read(bytes.data(), static_cast<streamsize>(bytes.size()));
  return bytes;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    const vector<string> paths(argv + 1, argv + argc);
    if (paths.empty()) {
      cerr << "usage: replay <input file>...\n";
      return 2;
    }
    for (const string& path : paths) {
      const vector<char> bytes = read_bytes(path);
      LLVMFuzzerTestOneInput(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
    }
  } catch (const exception& error) {
    cerr << "error: " << error.what() << '\n';
    return 2;
  }
  return 0;
}
