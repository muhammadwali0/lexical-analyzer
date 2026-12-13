#include "lexer/lexer.hpp"

template <class T>
concept TemporaryView = requires(T value) { std::move(value).lexeme(0); };
static_assert(!TemporaryView<lexer::ScanResult>);

int main() {
  lexer::LexicalAnalyzer scanner;
  for (const int length : {1, 1024 * 1024}) {
    std::string word(length, 'a');
    auto original = scanner.scan(word + " + " + word);
    auto copy = original;
    auto moved = std::move(copy);
    const auto spans = moved.tokens();
    if (spans.size() != 4 || moved.lexeme(0) != word ||
        moved.lexeme(2) != word ||
        moved.lexeme(2).data() - moved.lexeme(0).data() != length + 3 ||
        spans[3].offset != word.size() * 2 + 3 || spans[3].length != 0 ||
        spans[3].type != lexer::TokenType::End || !moved.lexeme(3).empty())
      return 1;
    if (original.lexeme(0).data() == moved.lexeme(0).data())
      return 1;
  }
  const auto empty = scanner.scan("");
  return empty.tokens().size() != 1 || empty.tokens()[0].offset != 0;
}
