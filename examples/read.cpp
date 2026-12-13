#include "lexer/lexer.hpp"
#include <iostream>

int main() {
  lexer::LexicalAnalyzer scanner;
  auto result = scanner.scan("return 42;", lexer::ErrorMode::Recover,
                             lexer::Backend::Automatic);
  for (std::size_t i = 0; i < result.tokens().size(); ++i)
    std::cout << lexer::token_type_name(result.tokens()[i].type) << ' '
              << result.lexeme(i) << '\n';
  return result.diagnostics().empty() ? 0 : 1;
}
