#include "lexer/lexer.hpp"
#include <algorithm>
#include <limits>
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
[[noreturn]] void error(std::size_t offset, std::string_view message) {
  throw std::runtime_error(std::string(message) + " at position " +
                           std::to_string(offset));
}

std::size_t number(std::string_view source, std::size_t start) {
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
      error(i, "missing base-prefixed digits");
  } else {
    while (i < source.size() && digit(source[i]))
      ++i;
    if (i < source.size() && source[i] == '.') {
      auto point = i++;
      if (i == source.size() || !digit(source[i]))
        error(point, "decimal point must be followed by a digit");
      while (i < source.size() && digit(source[i]))
        ++i;
    }
    if (i < source.size() && (source[i] == 'e' || source[i] == 'E')) {
      ++i;
      if (i < source.size() && (source[i] == '+' || source[i] == '-'))
        ++i;
      if (i == source.size() || !digit(source[i]))
        error(i, "missing exponent digits");
      while (i < source.size() && digit(source[i]))
        ++i;
    }
  }
  if (i < source.size() && (letter(source[i]) || digit(source[i])))
    error(i, "invalid numeric suffix");
  return i;
}

std::size_t literal(std::string_view source, std::size_t start) {
  const auto quote = source[start];
  auto i = start + 1;
  std::size_t units = 0;
  while (i < source.size() && source[i] != quote) {
    if (source[i] == '\n' || source[i] == '\r')
      error(start, "unterminated literal");
    if (source[i] == '\\') {
      ++i;
      if (i == source.size() ||
          R"(nrt0\'")"sv.find(source[i]) == std::string_view::npos)
        error(i - 1, "invalid escape sequence");
    }
    ++i;
    ++units;
  }
  if (i == source.size())
    error(start, "unterminated literal");
  if (quote == '\'' && units != 1)
    error(start, "character literal requires one byte or escape");
  return i + 1;
}
constexpr std::string_view operators[] = {
    "<<=", ">>=", "==", "!=", "<=", ">=", "++", "--", "+=", "-=", "*=",
    "/=",  "%=",  "&&", "||", "<<", ">>", "&=", "|=", "^=", "->"};
} // namespace

ScanResult LexicalAnalyzer::scan(std::string input) const {
  if (input.size() > std::numeric_limits<std::uint32_t>::max())
    throw std::length_error("source exceeds 32-bit token offset range");
  ScanResult result(std::move(input));
  std::string_view source(result.source_);
  std::size_t i = 0;
  while (i < source.size()) {
    const auto start = i;
    const auto rest = source.substr(i);
    const char ch = source[i++];
    TokenType type;
    if (" \t\r\n\v\f"sv.contains(ch))
      continue;
    if (rest.starts_with("//")) {
      i = source.find_first_of("\r\n", i + 1);
      if (i == source.npos)
        break;
      continue;
    }
    if (rest.starts_with("/*")) {
      i = source.find("*/", i + 1);
      if (i == source.npos)
        error(start, "unterminated comment");
      i += 2;
      continue;
    }
    if (letter(ch)) {
      while (i < source.size() && (letter(source[i]) || digit(source[i])))
        ++i;
      type = std::ranges::find(keywords_, source.substr(start, i - start)) ==
                     keywords_.end()
                 ? TokenType::Identifier
                 : TokenType::Keyword;
    } else if (digit(ch)) {
      i = number(source, start);
      type = TokenType::Number;
    } else if (ch == '"' || ch == '\'') {
      i = literal(source, start);
      type = ch == '"' ? TokenType::String : TokenType::Character;
    } else if ("(){}[];,"sv.contains(ch)) {
      type = TokenType::Symbol;
    } else if (R"(+-*/%=!<>&|^~\)"sv.contains(ch)) {
      type = TokenType::Operator;
      for (auto op : operators)
        if (rest.starts_with(op)) {
          i = start + op.size();
          break;
        }
    } else
      error(start, "invalid character");
    result.tokens_.push_back({type, static_cast<std::uint32_t>(start),
                              static_cast<std::uint32_t>(i - start)});
  }
  result.tokens_.push_back(
      {TokenType::End, static_cast<std::uint32_t>(source.size()), 0});
  return result;
}

std::vector<Token> LexicalAnalyzer::tokenize(std::string_view source) const {
  const auto result = scan(std::string(source));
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
