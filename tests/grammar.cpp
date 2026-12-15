#include "lexer/lexer.hpp"
#include <stdexcept>

int main() {
  lexer::LexicalAnalyzer scanner({"let"});
  lexer::LexicalAnalyzer empty({});
  lexer::LexicalAnalyzer standard;
  auto words = "if else while return ifx";
  if (empty.count(words, lexer::ErrorMode::Stop, lexer::Backend::Scalar)
              .keywords != 0 ||
      standard.count(words, lexer::ErrorMode::Stop, lexer::Backend::Scalar)
              .keywords != 4)
    return 4;
  for (auto op : {"<<=", ">>=", "==", "!=", "<=", ">=", "++", "--", "+=",
                  "-=",  "*=",  "/=", "%=", "&&", "||", "<<", ">>", "&=",
                  "|=",  "^=",  "->", "+",  "-",  "*",  "/",  "%",  "=",
                  "!",   "<",   ">",  "&",  "|",  "^",  "~",  "\\"}) {
    auto result = scanner.scan(std::string(op) + ";");
    if (result.tokens().size() != 3 ||
        result.tokens()[0].type != lexer::TokenType::Operator ||
        result.lexeme(0) != op || result.lexeme(1) != ";")
      return 2;
  }
  for (auto escape : std::string_view(R"(nrt0\'")")) {
    std::string literal = std::string("'\\") + escape + "'";
    auto result = scanner.scan(literal);
    if (result.tokens().size() != 2 ||
        result.tokens()[0].type != lexer::TokenType::Character ||
        result.lexeme(0) != literal)
      return 3;
  }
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
