#include "lexer/lexer.hpp"
#include <cctype>
#include <stdexcept>
#include <unordered_set>
#include <utility>
namespace lexer {
namespace {
const std::unordered_set<std::string> keywords_{"if", "else", "while",
                                                "return"};

[[nodiscard]] static bool is_single_operator(char ch) noexcept {
  return ch == '+' || ch == '-' || ch == '*' || ch == '\\';
}

[[nodiscard]] static bool is_symbol(char ch) noexcept {
  return ch == '(' || ch == ')' || ch == ';' || ch == '{' || ch == '}';
}

[[nodiscard]] static std::runtime_error
lexical_error(std::string_view source, std::size_t position,
              std::string_view message) {
  const char bad = position < source.size() ? source[position] : '?';
  return std::runtime_error(std::string{message} + " at position " +
                            std::to_string(position) + " near '" + bad + "'");
}
} // namespace
[[nodiscard]] std::vector<Token>
LexicalAnalyzer::tokenize(std::string_view source) const {
  std::vector<Token> tokens;
  tokens.reserve(source.size() / 2 + 1);

  std::size_t i = 0;
  while (i < source.size()) {
    const unsigned char current = static_cast<unsigned char>(source[i]);

    if (std::isspace(current)) {
      ++i;
      continue;
    }

    if (std::isalpha(current)) {
      const std::size_t start = i++;
      while (i < source.size()) {
        const unsigned char ch = static_cast<unsigned char>(source[i]);
        if (!std::isalnum(ch)) {
          break;
        }
        ++i;
      }

      std::string lexeme{source.substr(start, i - start)};
      const TokenType type = keywords_.contains(lexeme) ? TokenType::Keyword
                                                        : TokenType::Identifier;
      tokens.push_back({type, std::move(lexeme)});
      continue;
    }

    if (std::isdigit(current)) {
      const std::size_t start = i++;
      while (i < source.size() &&
             std::isdigit(static_cast<unsigned char>(source[i]))) {
        ++i;
      }

      if (i < source.size() && source[i] == '.') {
        if (i + 1 >= source.size() ||
            !std::isdigit(static_cast<unsigned char>(source[i + 1]))) {
          throw lexical_error(source, i,
                              "decimal point must be followed by a digit");
        }
        ++i; // consume '.'
        while (i < source.size() &&
               std::isdigit(static_cast<unsigned char>(source[i]))) {
          ++i;
        }
      }

      tokens.push_back(
          {TokenType::Number, std::string{source.substr(start, i - start)}});
      continue;
    }

    // Longest match: recognize == before =.
    if (source[i] == '=') {
      if (i + 1 < source.size() && source[i + 1] == '=') {
        tokens.push_back({TokenType::Operator, "=="});
        i += 2;
      } else {
        tokens.push_back({TokenType::Operator, "="});
        ++i;
      }
      continue;
    }

    if (is_single_operator(source[i])) {
      tokens.push_back({TokenType::Operator, std::string(1, source[i])});
      ++i;
      continue;
    }

    if (is_symbol(source[i])) {
      tokens.push_back({TokenType::Symbol, std::string(1, source[i])});
      ++i;
      continue;
    }

    throw lexical_error(source, i, "invalid character");
  }

  return tokens;
}
} // namespace lexer
