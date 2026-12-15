#pragma once

#include <cstdint>
#include <initializer_list>
#include <span>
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
  Character,
  End
};

struct Token {
  TokenType type;
  std::string lexeme;
};

struct SpanToken {
  bool operator==(const SpanToken &) const = default;
  TokenType type;
  std::uint32_t offset;
  std::uint32_t length;
};

enum class Backend {
  Scalar,
  Dfa,
  Simd,
  Automatic,
#ifdef LEXER_COMPARISONS
  Flex,
  Re2c,
#endif
  Sse2,
  Avx2
};
[[nodiscard]] bool available(Backend backend) noexcept;
[[nodiscard]] Backend automatic_backend() noexcept;
enum class ErrorMode { Stop, Recover };
enum class ErrorKind {
  Number,
  InvalidByte,
  UnterminatedLiteral,
  Escape,
  Character,
  Comment
};
struct Diagnostic {
  ErrorKind kind;
  std::string_view message;
  std::size_t offset, line, column;
  std::string excerpt, caret;
  bool operator==(const Diagnostic &) const = default;
};

class OffsetResult {
  std::vector<Diagnostic> errors_;

  friend class LexicalAnalyzer;
  friend class ScanResult;

  std::vector<SpanToken> tokens_;

public:
  std::span<const Diagnostic> diagnostics() const & noexcept { return errors_; }
  std::span<const Diagnostic> diagnostics() const && = delete;
  [[nodiscard]] std::span<const SpanToken> tokens() const & noexcept {
    return tokens_;
  }
  std::span<const SpanToken> tokens() const && = delete;
  [[nodiscard]] std::size_t capacity() const noexcept {
    return tokens_.capacity();
  }
};

class ScanResult : private OffsetResult {
  friend class LexicalAnalyzer;
  std::string source_;
  explicit ScanResult(std::string source) : source_(std::move(source)) {}

public:
  using OffsetResult::capacity;
  using OffsetResult::diagnostics;
  using OffsetResult::tokens;
  [[nodiscard]] std::string_view lexeme(std::size_t index) const & {
    const auto token = tokens_.at(index);
    return std::string_view(source_).substr(token.offset, token.length);
  }
  std::string_view lexeme(std::size_t) const && = delete;
};

struct ScanStats {
  std::size_t tokens = 0, diagnostics = 0, keywords = 0;
  bool operator==(const ScanStats &) const = default;
};
class LexicalAnalyzer {
  template <bool store>
  ScanStats process(std::string_view source, ErrorMode mode, Backend backend,
                    OffsetResult *output) const;
  bool defaults_ = true;
  std::vector<std::string> keywords_;
  bool keyword(std::string_view word) const;

public:
  LexicalAnalyzer() = default;
  explicit LexicalAnalyzer(std::vector<std::string> keywords)
      : defaults_(false), keywords_(std::move(keywords)) {}
  explicit LexicalAnalyzer(std::initializer_list<std::string> keywords)
      : defaults_(false), keywords_(keywords) {}
  [[nodiscard]] ScanResult scan(std::string source,
                                ErrorMode mode = ErrorMode::Stop,
                                Backend backend = Backend::Scalar,
                                std::size_t reserve = 0) const;
  [[nodiscard]] OffsetResult scan_view(std::string_view source,
                                       ErrorMode mode = ErrorMode::Stop,
                                       Backend backend = Backend::Scalar,
                                       std::size_t reserve = 0) const;
  [[nodiscard]] ScanStats count(const std::string &source, ErrorMode mode,
                                Backend backend) const;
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
  case TokenType::End:
    return "EOF";
  case TokenType::Symbol:
    return "SYMBOL";
  }
  return "UNKNOWN";
}

} // namespace lexer
