#include "lexer/lexer.hpp"
#include "../core/match.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <stdexcept>

namespace lexer {
namespace {
using namespace std::string_view_literals;
bool digit(char ch) { return ch >= '0' && ch <= '9'; }
bool letter(char ch) {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
}
bool hex(char ch) {
  return digit(ch) || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
}
struct Failure {
  ErrorKind kind;
  std::size_t offset;
  std::string_view message;
};

struct Location {
  std::size_t cursor = 0, line = 1, beginning = 0;
  Diagnostic describe(std::string_view source, Failure failure) {
    while (cursor < failure.offset) {
      char ch = source[cursor++];
      if (ch == '\r' || ch == '\n') {
        if (ch != '\n' || cursor < 2 || source[cursor - 2] != '\r')
          ++line;
        beginning = cursor;
      }
    }
    auto left = std::max(beginning, cursor - std::min(cursor, std::size_t{60}));
    auto excerpt = source.substr(left, 120);
    excerpt = excerpt.substr(0, excerpt.find_first_of("\r\n"));
    std::string caret;
    for (char ch : excerpt.substr(0, cursor - left))
      caret += ch == '\t' ? '\t' : ' ';
    caret += '^';
    return {failure.kind,           failure.message,      cursor,          line,
            cursor - beginning + 1, std::string(excerpt), std::move(caret)};
  }
};

std::size_t resume(std::string_view source, std::size_t start,
                   Failure failure) {
  auto i = start + 1;
  switch (failure.kind) {
  case ErrorKind::Comment:
    return source.size();
  case ErrorKind::InvalidByte:
    return i;
  case ErrorKind::Number:
    i = failure.offset;
    if (i < source.size() && source[i] == '.')
      ++i;
    while (i < source.size() && (letter(source[i]) || digit(source[i])))
      ++i;
    return i;
  default:
    while (i < source.size() && source[i] != '\r' && source[i] != '\n') {
      auto ch = source[i++];
      if (ch == source[start])
        break;
      if (ch == '\\' && i < source.size() && source[i] != '\r' &&
          source[i] != '\n')
        ++i;
    }
    return i;
  }
}

std::size_t number(std::string_view source, std::size_t start,
                   std::size_t decimalEnd) {
  auto i = start;
  const auto rest = source.substr(i);
  if (rest.starts_with("0x") || rest.starts_with("0X") ||
      rest.starts_with("0b") || rest.starts_with("0B")) {
    const bool binary = source[i + 1] == 'b' || source[i + 1] == 'B';
    i += 2;
    const auto first = i;
    while (i < source.size() &&
           (binary ? source[i] == '0' || source[i] == '1' : hex(source[i])))
      ++i;
    if (i == first)
      throw Failure{ErrorKind::Number, i, "missing base-prefixed digits"};
  } else {
    i = decimalEnd;
    while (i < source.size() && digit(source[i]))
      ++i;
    if (i < source.size() && source[i] == '.') {
      auto point = i++;
      if (i == source.size() || !digit(source[i]))
        throw Failure{ErrorKind::Number, point,
                      "decimal point must be followed by a digit"};
      while (i < source.size() && digit(source[i]))
        ++i;
    }
    if (i < source.size() && (source[i] == 'e' || source[i] == 'E')) {
      ++i;
      if (i < source.size() && (source[i] == '+' || source[i] == '-'))
        ++i;
      if (i == source.size() || !digit(source[i]))
        throw Failure{ErrorKind::Number, i, "missing exponent digits"};
      while (i < source.size() && digit(source[i]))
        ++i;
    }
  }
  if (i < source.size() && (letter(source[i]) || digit(source[i])))
    throw Failure{ErrorKind::Number, i, "invalid numeric suffix"};
  return i;
}

std::size_t literal(std::string_view source, std::size_t start, std::size_t i) {
  const auto quote = source[start];
  std::size_t units = i - start - 1;
  while (i < source.size() && source[i] != quote) {
    if (source[i] == '\n' || source[i] == '\r')
      throw Failure{ErrorKind::UnterminatedLiteral, start,
                    "unterminated literal"};
    if (source[i] == '\\') {
      ++i;
      if (i == source.size() ||
          R"(nrt0\'")"sv.find(source[i]) == std::string_view::npos)
        throw Failure{ErrorKind::Escape, i - 1, "invalid escape sequence"};
    }
    ++i;
    ++units;
  }
  if (i == source.size())
    throw Failure{ErrorKind::UnterminatedLiteral, start,
                  "unterminated literal"};
  if (quote == '\'' && units != 1)
    throw Failure{ErrorKind::Character, start,
                  "character literal requires one byte or escape"};
  return i + 1;
}
// Only the two shift operators can extend to a third byte.
constexpr auto continuations = []() consteval {
  std::array<std::string_view, 128> next{};
  for (auto ch : "=!*/%^"sv)
    next[ch] = "=";

  next['+'] = "+=";
  next['-'] = "-=>";
  next['&'] = "&=";
  next['|'] = "|=";
  next['<'] = "<=";
  next['>'] = ">=";
  return next;
}();
} // namespace
namespace detail {
Match scalar(std::string_view rest) {
  auto ch = rest.front();
  if (" \t\r\n\v\f"sv.contains(ch))
    return {Action::Skip, 1};
  if (rest.starts_with("//"))
    return {Action::Skip, std::min(rest.size(), rest.find_first_of("\r\n", 2))};
  if (rest.starts_with("/*")) {
    auto end = rest.find("*/", 2);
    if (end == rest.npos)
      return {Action::OpenComment, rest.size()};
    return {Action::Skip, end + 2};
  }
  if (letter(ch)) {
    std::size_t i = 1;
    while (i < rest.size() && (letter(rest[i]) || digit(rest[i])))
      ++i;
    return {Action::Word, i};
  }
  if (digit(ch))
    return {Action::Numeric, 1};
  if (ch == '"' || ch == '\'')
    return {Action::Quote, 1};
  if ("(){}[];,"sv.contains(ch))
    return {Action::Symbol, 1};
  if (R"(+-*/%=!<>&|^~\)"sv.contains(ch)) {
    if (rest.size() >= 2 &&
        continuations[static_cast<unsigned char>(ch)].contains(rest[1])) {
      if ((ch == '<' || ch == '>') && rest[1] == ch && rest.size() >= 3 &&
          rest[2] == '=')
        return {Action::Operator, 3};
      return {Action::Operator, 2};
    }
    return {Action::Operator, 1};
  }
  return {Action::Invalid, 1};
}
} // namespace detail

bool LexicalAnalyzer::keyword(std::string_view word) const {
  if (defaults_)
    return word == "if" || word == "else" || word == "while" ||
           word == "return";
  return std::ranges::find(keywords_, word) != keywords_.end();
}

ScanResult LexicalAnalyzer::scan(std::string input, ErrorMode mode,
                                 Backend backend, std::size_t reserve) const {
  ScanResult result(std::move(input));
  result.tokens_.reserve(reserve);
  process<true>(result.source_, mode, backend, &result);
  return result;
}
OffsetResult LexicalAnalyzer::scan_view(std::string_view source, ErrorMode mode,
                                        Backend backend,
                                        std::size_t reserve) const {
  OffsetResult result;
  result.tokens_.reserve(reserve);
#ifdef LEXER_COMPARISONS
  // A view can end at a page boundary. re2c needs a readable sentinel.
  std::string terminated;
  if (backend == Backend::Re2c) {
    if (source.size() > std::numeric_limits<std::uint32_t>::max())
      throw std::length_error("source exceeds 32-bit token offset range");
    terminated.assign(source);
    source = terminated;
  }
#endif
  process<true>(source, mode, backend, &result);
  return result;
}
ScanStats LexicalAnalyzer::count(const std::string &source, ErrorMode mode,
                                 Backend backend) const {
  return process<false>(source, mode, backend, nullptr);
}
template <bool store>
ScanStats LexicalAnalyzer::process(std::string_view source, ErrorMode mode,
                                   Backend backend,
                                   OffsetResult *output) const {
  ScanStats stats;
  if (source.size() > std::numeric_limits<std::uint32_t>::max())
    throw std::length_error("source exceeds 32-bit token offset range");

  auto match = detail::scalar;
  if (backend == Backend::Dfa)
    match = detail::dfa;
  if (backend == Backend::Simd || backend == Backend::Automatic)
    backend = automatic_backend();
  if (backend == Backend::Sse2 || backend == Backend::Avx2)
    match = detail::simd(backend);
#ifdef LEXER_COMPARISONS
  std::optional<detail::FlexScanner> flex;
  if (backend == Backend::Flex && !source.empty())
    flex.emplace(source);
  if (backend == Backend::Re2c)
    match = detail::re2cMatch;
#endif
  Location location;
  std::size_t i = 0;
  while (i < source.size()) {
    const auto start = i;
    try {
      using enum detail::Action;
      auto token =
#ifdef LEXER_COMPARISONS
          flex ? flex->next(i) :
#endif
               match(source.substr(i));
      i += token.length;
      TokenType type;
      switch (token.action) {
      case Skip:
        continue;
      case OpenComment:
        throw Failure{ErrorKind::Comment, start, "unterminated comment"};
      case Invalid:
        throw Failure{ErrorKind::InvalidByte, start, "invalid character"};
      case Word:
        type = keyword(source.substr(start, token.length))
                   ? TokenType::Keyword
                   : TokenType::Identifier;
        break;
      case Numeric:
        i = number(source, start, i);
        type = TokenType::Number;
        break;
      case Quote:
        i = literal(source, start, i);
        type = source[start] == '"' ? TokenType::String : TokenType::Character;
        break;
      case Symbol:
        type = TokenType::Symbol;
        break;
      case Operator:
        type = TokenType::Operator;
        break;
      }
      ++stats.tokens;
      stats.keywords += type == TokenType::Keyword;
      if constexpr (store)
        output->tokens_.push_back({type, static_cast<std::uint32_t>(start),
                                   static_cast<std::uint32_t>(i - start)});
    } catch (const Failure &failure) {
      ++stats.diagnostics;
      if constexpr (store)
        output->errors_.push_back(location.describe(source, failure));
      if (mode == ErrorMode::Stop)
        break;
      i = resume(source, start, failure);
    }
  }
  ++stats.tokens;
  if constexpr (store)
    output->tokens_.push_back(
        {TokenType::End, static_cast<std::uint32_t>(source.size()), 0});
  return stats;
}

std::vector<Token> LexicalAnalyzer::tokenize(std::string_view source) const {
  const auto result = scan(std::string(source));
  if (!result.diagnostics().empty()) {
    const auto &diagnostic = result.diagnostics().front();
    throw std::runtime_error(std::string(diagnostic.message) + " at position " +
                             std::to_string(diagnostic.offset));
  }
  std::vector<Token> tokens;
  tokens.reserve(result.tokens().size() - 1);
  for (const auto token : result.tokens()) {
    if (token.type == TokenType::End)
      break;
    tokens.push_back({token.type, std::string(result.lexeme(tokens.size()))});
  }
  return tokens;
}
} // namespace lexer
