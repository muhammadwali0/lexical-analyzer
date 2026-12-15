#pragma once
#include "lexer/lexer.hpp"
#include <algorithm>
namespace lexer::test {
inline bool valid(const ScanResult &result, std::string_view source,
                  ErrorMode mode) {
  auto tokens = result.tokens();
  if (tokens.empty() ||
      tokens.back() != SpanToken{TokenType::End,
                                 static_cast<std::uint32_t>(source.size()), 0})
    return false;
  std::size_t end = 0;
  for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
    auto token = tokens[i];
    if (token.offset < end || token.offset > source.size() ||
        token.length == 0 || token.length > source.size() - token.offset ||
        token.type == TokenType::End ||
        result.lexeme(i) != source.substr(token.offset, token.length))
      return false;
    end = token.offset + token.length;
  }
  if (mode == ErrorMode::Stop && result.diagnostics().size() > 1)
    return false;
  std::size_t cursor = 0, line = 1, begin = 0;
  for (auto &error : result.diagnostics()) {
    if (error.offset < cursor || error.offset > source.size())
      return false;
    while (cursor < error.offset) {
      if (source[cursor] == '\r' || source[cursor] == '\n') {
        if (source[cursor] != '\n' || !cursor || source[cursor - 1] != '\r')
          ++line;
        begin = cursor + 1;
      }
      ++cursor;
    }
    if (error.line != line || error.column != cursor - begin + 1 ||
        error.message.empty() || !error.caret.ends_with('^'))
      return false;
  }
  return true;
}
inline bool equivalent(const std::string &input) {
  LexicalAnalyzer scanner;
  for (auto mode : {ErrorMode::Recover, ErrorMode::Stop}) {
    auto reference = scanner.scan(input, mode);
    if (!valid(reference, input, mode))
      return false;
    for (auto backend : {
             Backend::Dfa,
             Backend::Simd,
             Backend::Sse2,
             Backend::Avx2,
#ifdef LEXER_COMPARISONS
             Backend::Flex,
             Backend::Re2c,
#endif
         }) {
      if (!available(backend))
        continue;
      auto candidate = scanner.scan(input, mode, backend);
      auto offsets = scanner.scan_view(input, mode, backend);
      if (!std::ranges::equal(reference.tokens(), offsets.tokens()) ||
          !std::ranges::equal(reference.diagnostics(), offsets.diagnostics()))
        return false;
      if (!std::ranges::equal(reference.tokens(), candidate.tokens()) ||
          !std::ranges::equal(reference.diagnostics(), candidate.diagnostics()))
        return false;
    }
  }
  return true;
}
} // namespace lexer::test
