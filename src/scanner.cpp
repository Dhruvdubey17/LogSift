#include "scanner.h"

#include <cstddef>
#include <string_view>
#include <vector>

#include "program.h"
#include "vm.h"

using namespace std;

vector<string_view> find_matching_lines(string_view text, const Program& program) {
  Vm vm(program);
  vector<string_view> matches;
  size_t start = 0;
  // The last line counts even when the file doesn't end in a newline.
  while (start < text.size()) {
    size_t end = text.find('\n', start);
    if (end == string_view::npos) {
      end = text.size();
    }
    const string_view line = text.substr(start, end - start);
    if (vm.run_on_line(line)) {
      matches.push_back(line);
    }
    start = end + 1;
  }
  return matches;
}
