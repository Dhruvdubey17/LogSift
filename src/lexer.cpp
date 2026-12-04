#include "lexer.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "query_error.h"

using namespace std;

namespace {

struct Keyword {
  string_view word_;
  TokenKind kind_;
};

constexpr array kKeywords = {
    Keyword{"line", TokenKind::kLine},   Keyword{"time", TokenKind::kTime},
    Keyword{"and", TokenKind::kAnd},     Keyword{"or", TokenKind::kOr},
    Keyword{"not", TokenKind::kNot},     Keyword{"contains", TokenKind::kContains},
    Keyword{"count", TokenKind::kCount}, Keyword{"sum", TokenKind::kSum},
    Keyword{"min", TokenKind::kMin},     Keyword{"max", TokenKind::kMax},
    Keyword{"by", TokenKind::kBy},
};

struct Operator {
  string_view text_;
  TokenKind kind_;
};

// Two-character operators come first, so "<=" is never read as "<" followed by "=".
constexpr array kOperators = {
    Operator{"==", TokenKind::kEq},       Operator{"!=", TokenKind::kNe},
    Operator{"<=", TokenKind::kLe},       Operator{">=", TokenKind::kGe},
    Operator{"<", TokenKind::kLt},        Operator{">", TokenKind::kGt},
    Operator{"(", TokenKind::kLeftParen}, Operator{")", TokenKind::kRightParen},
    Operator{"|", TokenKind::kPipe},
};

int column_at(size_t pos) { return static_cast<int>(pos) + 1; }

bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

bool is_space(char c) { return c == ' ' || c == '\t'; }

void skip_digits(string_view query, size_t& pos) {
  while (pos < query.size() && is_digit(query[pos])) {
    ++pos;
  }
}

// Each read_ function starts at `pos`, reads one token, and leaves `pos` just after it.

Token read_field(string_view query, size_t& pos) {
  const size_t start = pos;
  ++pos;  // the '$'
  skip_digits(query, pos);
  if (pos == start + 1) {
    throw QueryError{"expected a field number after '$'", column_at(start)};
  }
  return {TokenKind::kField, string(query.substr(start, pos - start)), column_at(start)};
}

// An optional minus, digits, and an optional fraction: 500, -3, 12.5.
Token read_number(string_view query, size_t& pos) {
  const size_t start = pos;
  if (query[pos] == '-') {
    ++pos;
  }
  const size_t digits_start = pos;
  skip_digits(query, pos);
  if (pos == digits_start) {
    throw QueryError{"expected a digit after '-'", column_at(start)};
  }
  if (pos + 1 < query.size() && query[pos] == '.' && is_digit(query[pos + 1])) {
    ++pos;
    skip_digits(query, pos);
  }
  return {TokenKind::kNumber, string(query.substr(start, pos - start)), column_at(start)};
}

// Reads a backslash and the character after it, and gives back the character the pair stands for.
char read_escape(string_view query, size_t& pos, size_t string_start) {
  const size_t backslash = pos;
  ++pos;
  if (pos == query.size()) {
    throw QueryError{"unterminated string", column_at(string_start)};
  }
  const char escaped = query[pos];
  ++pos;
  switch (escaped) {
    case '"':
    case '\\':
      return escaped;
    case 't':
      return '\t';
    case 'n':
      return '\n';
    default:
      throw QueryError{"unknown escape '\\" + string(1, escaped) + "'", column_at(backslash)};
  }
}

Token read_string(string_view query, size_t& pos) {
  const size_t start = pos;
  ++pos;  // the opening quote
  string contents;
  while (pos < query.size() && query[pos] != '"') {
    if (query[pos] == '\\') {
      contents += read_escape(query, pos, start);
    } else {
      contents += query[pos];
      ++pos;
    }
  }
  if (pos == query.size()) {
    throw QueryError{"unterminated string", column_at(start)};
  }
  ++pos;  // the closing quote
  return {TokenKind::kString, contents, column_at(start)};
}

// A word is a letter or underscore followed by letters, digits and underscores. Only keywords are
// allowed, so any other word is an error.
Token read_word(string_view query, size_t& pos) {
  const size_t start = pos;
  while (pos < query.size() && (is_letter(query[pos]) || is_digit(query[pos]))) {
    ++pos;
  }
  const string_view word = query.substr(start, pos - start);
  for (const Keyword& keyword : kKeywords) {
    if (word == keyword.word_) {
      return {keyword.kind_, string(word), column_at(start)};
    }
  }
  throw QueryError{"unknown word '" + string(word) + "'", column_at(start)};
}

Token read_operator(string_view query, size_t& pos) {
  for (const Operator& op : kOperators) {
    if (query.substr(pos).starts_with(op.text_)) {
      const size_t start = pos;
      pos += op.text_.size();
      return {op.kind_, string(op.text_), column_at(start)};
    }
  }
  throw QueryError{"unknown character '" + string(1, query[pos]) + "'", column_at(pos)};
}

Token read_token(string_view query, size_t& pos) {
  if (query[pos] == '$') {
    return read_field(query, pos);
  }
  if (query[pos] == '"') {
    return read_string(query, pos);
  }
  if (is_digit(query[pos]) || query[pos] == '-') {
    return read_number(query, pos);
  }
  if (is_letter(query[pos])) {
    return read_word(query, pos);
  }
  return read_operator(query, pos);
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

// The reverse of read_string and read_escape.
string quote(string_view text) {
  string quoted = "\"";
  for (const char c : text) {
    switch (c) {
      case '"':
        quoted += "\\\"";
        break;
      case '\\':
        quoted += "\\\\";
        break;
      case '\t':
        quoted += "\\t";
        break;
      case '\n':
        quoted += "\\n";
        break;
      default:
        quoted += c;
    }
  }
  quoted += '"';
  return quoted;
}
