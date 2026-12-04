#include "lexer.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "query_error.h"

using namespace std;

namespace {

int column_at(size_t pos) { return static_cast<int>(pos) + 1; }

bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool is_space(char c) { return c == ' ' || c == '\t'; }

// Each read_ function starts at `pos`, reads one token, and leaves `pos` just after it.

Token read_field(string_view query, size_t& pos) {
  const size_t start = pos;
  ++pos;  // the '$'
  while (pos < query.size() && is_digit(query[pos])) {
    ++pos;
  }
  if (pos == start + 1) {
    throw QueryError{"expected a field number after '$'", column_at(start)};
  }
  return {TokenKind::kField, string(query.substr(start, pos - start)), column_at(start)};
}

Token read_token(string_view query, size_t& pos) {
  if (query[pos] == '$') {
    return read_field(query, pos);
  }
  throw QueryError{"unknown character '" + string(1, query[pos]) + "'", column_at(pos)};
}

}  // namespace

vector<Token> tokenize(string_view query) {
  vector<Token> tokens;
  size_t pos = 0;
  while (true) {
    while (pos < query.size() && is_space(query[pos])) {
      ++pos;
    }
    if (pos == query.size()) {
      break;
    }
    tokens.push_back(read_token(query, pos));
  }
  tokens.push_back({TokenKind::kEnd, "", column_at(pos)});
  return tokens;
}
