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
using Matcher = Match (*)(std::string_view);
Match scalar(std::string_view input);
Matcher simd(Backend requested);
#ifdef LEXER_COMPARISONS
Match re2cMatch(std::string_view source);
class FlexScanner {
  void *scanner = nullptr;

public:
  explicit FlexScanner(std::string_view source);
  ~FlexScanner();
  FlexScanner(const FlexScanner &) = delete;
  FlexScanner &operator=(const FlexScanner &) = delete;
  Match next(std::size_t offset);
};
#endif
Match dfa(std::string_view input);
} // namespace lexer::detail
