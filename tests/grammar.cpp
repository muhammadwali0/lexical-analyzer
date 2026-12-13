#include "lexer/lexer.hpp"
#include <stdexcept>

int main() {
  lexer::LexicalAnalyzer scanner({"let"});
  const auto tokens =
      scanner.tokenize(R"(let _value9 <<= 0Xff /* skipped */ + 0b11 // rest
  2.34E-5 "two\nbytes" '\t' if)");
  using enum lexer::TokenType;
  const lexer::TokenType expected[] = {Keyword,   Identifier, Operator, Number,
                                       Operator,  Number,     Number,   String,
                                       Character, Identifier};
  if (tokens.size() != std::size(expected))
    return 1;
  for (std::size_t i = 0; i < tokens.size(); ++i)
    if (tokens[i].type != expected[i])
      return 1;
  if (tokens[2].lexeme != "<<=" || tokens[6].lexeme != "2.34E-5")
    return 1;
  for (auto bad : {"0x", "0b2", "0b102", "1e+", "3.", "''", "'ab'", "/*", "'",
                   "\"x\n", R"("\q")"}) {
    try {
      (void)scanner.tokenize(bad);
      return 1;
    } catch (const std::runtime_error &) {
    }
  }
}
