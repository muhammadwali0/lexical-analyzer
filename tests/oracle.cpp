#include "lexer/lexer.hpp"
#include <iostream>
#include <random>
#include <regex>

using namespace lexer;
namespace {
// Full-match productions are independent of the shared prefix validators.
// Compare acceptance as one token, since rejection may still yield a sequence.
bool accepts(const LexicalAnalyzer &scanner, const std::string &text,
             TokenType expected) {
  auto result = scanner.scan(text, ErrorMode::Recover);
  return result.diagnostics().empty() && result.tokens().size() == 2 &&
         result.tokens().front().type == expected && result.lexeme(0) == text &&
         result.tokens().back().type == TokenType::End;
}
} // namespace
int main() {
  LexicalAnalyzer scanner;
  const std::regex number(
      R"(0[xX][a-fA-F0-9]+|0[bB][01]+|[0-9]+(\.[0-9]+)?([Ee][+-]?[0-9]+)?)");
  const std::regex stringLiteral(R"rx("([^"\\\r\n]|\\[nrt0\\'"])*")rx");
  const std::regex character(R"rx('([^'\\\r\n]|\\[nrt0\\'"])')rx");
  std::mt19937 rng(613);
  for (int trial = 0; trial < 5000; ++trial) {
    std::string text;
    constexpr std::string_view alphabet = "0129bBxXf.eE+-_";
    for (int j = 0; j < trial % 12; ++j)
      text += alphabet[rng() % alphabet.size()];
    if (accepts(scanner, text, TokenType::Number) !=
        std::regex_match(text, number)) {
      std::cerr << "numeric disagreement on " << text << '\n';
      return 1;
    }
  }
  for (int a = 0; a < 256; ++a) {
    for (auto quote : {'\'', '"'}) {
      for (auto escape : {"", "\\"}) {
        std::string text(1, quote);
        text += escape;
        text += static_cast<char>(a);
        text += quote;
        auto expected = quote == '"' ? TokenType::String : TokenType::Character;
        if (accepts(scanner, text, expected) !=
            std::regex_match(text, quote == '"' ? stringLiteral : character))
          return 2;
      }
    }
  }
}
