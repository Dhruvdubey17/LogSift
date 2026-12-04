// Parser: takes the lexer's tokens and gives back the query's syntax tree. It's a recursive descent
// parser with one function per grammar rule. Throws QueryError at the first token that doesn't fit.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "lexer.h"

enum class ValueKind { kField, kLine, kTime, kString, kNumber, kTimestamp };

struct Value {
  ValueKind kind_;
  int field_;         // kField only: the field number, from 1
  std::string text_;  // kString, kNumber and kTimestamp: the literal, a string without its quotes
  int column_;
};

enum class CompareOp { kEq, kNe, kLt, kLe, kGt, kGe, kContains };

struct Comparison {
  Value left_;
  CompareOp op_;
  Value right_;
};

enum class ExprKind { kComparison, kAnd, kOr, kNot };

// One node of the filter's tree. Which members are set depends on kind_.
struct Expr {
  ExprKind kind_;
  Comparison comparison_;        // kComparison
  std::unique_ptr<Expr> left_;   // kAnd, kOr, kNot
  std::unique_ptr<Expr> right_;  // kAnd, kOr
};

enum class AggregateKind { kCount, kSum, kMin, kMax };

struct Aggregation {
  AggregateKind kind_;
  int field_;     // sum, min and max: the field they read; 0 for count
  int group_by_;  // the field after 'by', or 0 when there's no 'by'
};

struct Query {
  std::unique_ptr<Expr> filter_;
  std::optional<Aggregation> aggregation_;  // empty when there's no '|'
};

Query parse(const std::vector<Token>& tokens);
