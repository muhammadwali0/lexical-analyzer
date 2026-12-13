#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace lexer {
enum class TokenType { Keyword, Identifier, Operator, Number, Symbol };

struct Token {
  TokenType type;
  std::string lexeme;
};

class LexicalAnalyzer {
public:
  [[nodiscard]] std::vector<Token> tokenize(std::string_view source) const;
};

[[nodiscard]] constexpr std::string_view
token_type_name(TokenType type) noexcept {
  switch (type) {
  case TokenType::Keyword:
    return "KEYWORD";
  case TokenType::Identifier:
    return "IDENTIFIER";
  case TokenType::Operator:
    return "OPERATOR";
  case TokenType::Number:
    return "NUMBER";
  case TokenType::Symbol:
    return "SYMBOL";
  }
  return "UNKNOWN";
}

} // namespace lexer
