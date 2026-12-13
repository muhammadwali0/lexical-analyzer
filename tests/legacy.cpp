#include "lexer/lexer.hpp"
#include <stdexcept>

int main() {
  lexer::LexicalAnalyzer scanner;
  auto tokens = scanner.tokenize("if (ifx == 3.14) return x \\ 2;");
  if (tokens.size() != 11 || tokens[0].type != lexer::TokenType::Keyword ||
      tokens[2].type != lexer::TokenType::Identifier ||
      tokens[3].lexeme != "==" || tokens[4].lexeme != "3.14" ||
      tokens[8].lexeme != "\\")
    return 1;
  for (auto invalid : {"3.", "@"}) {
    try {
      (void)scanner.tokenize(invalid);
      return 1;
    } catch (const std::runtime_error &) {
    }
  }
}
