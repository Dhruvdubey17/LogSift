// Lexer: takes query text and gives back its tokens, each with the column it starts at.
// Throws QueryError at the first character it can't read.
#pragma once

#include <string>
#include <string_view>
#include <vector>

enum class TokenKind {
  kField,      // $4
  kString,     // "timeout"
  kNumber,     // 500, -3 or 12.5
  kTimestamp,  // 2026-12-01T00:00:00 or 2026-12-01 00:00:00
  kLine,
  kTime,
  kAnd,
  kOr,
  kNot,
  kContains,
  kCount,
  kSum,
  kMin,
  kMax,
  kBy,
  kEq,  // ==
  kNe,  // !=
  kLt,  // <
  kLe,  // <=
  kGt,  // >
  kGe,  // >=
  kLeftParen,
  kRightParen,
  kPipe,  // | starts the aggregation
  kEnd,   // after the last token, so the parser never reads past the end
};

struct Token {
  TokenKind kind_;
  // The token as written, except that a string holds its contents with escapes resolved.
  std::string text_;
  int column_;  // 1-based
};

std::vector<Token> tokenize(std::string_view query);

// Writes text as a query string literal: in double quotes, with escapes.
std::string quote(std::string_view text);
