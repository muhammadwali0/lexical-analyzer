#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lexer {
enum class TokenType {
  Keyword,
  Identifier,
  Operator,
  Number,
  Symbol,
  String,
  Character
};

struct Token {
  TokenType type;
  std::string lexeme;
};

class LexicalAnalyzer {
  std::vector<std::string> keywords_;

public:
  explicit LexicalAnalyzer(std::vector<std::string> keywords = {"if", "else",
                                                                "while",
                                                                "return"})
      : keywords_(std::move(keywords)) {}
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
  case TokenType::String:
    return "STRING";
  case TokenType::Character:
    return "CHARACTER";
  case TokenType::Symbol:
    return "SYMBOL";
  }
  return "UNKNOWN";
}

} // namespace lexer
