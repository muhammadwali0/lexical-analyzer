#pragma once
#include "lexer/lexer.hpp"
namespace lexer::detail {
enum class Action {
  Skip,
  Word,
  Numeric,
  Quote,
  Symbol,
  Operator,
  Invalid,
  OpenComment
};
struct Match {
  Action action;
  std::size_t length;
};
Match dfa(std::string_view input);
} // namespace lexer::detail
