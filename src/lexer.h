// Lexer: takes query text and gives back its tokens, each with the column it starts at.
// Throws QueryError at the first character it can't read.
#pragma once

#include <string>
#include <string_view>
#include <vector>

enum class TokenKind {
  kField,  // $4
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
  std::string text_;  // the token as written
  int column_;        // 1-based
};

std::vector<Token> tokenize(std::string_view query);
