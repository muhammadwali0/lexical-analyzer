#include "../src/core/match.hpp"
#include "lexer/lexer.hpp"
#include <algorithm>
#include <random>
using namespace lexer;
bool equivalent(const std::string &input) {
  LexicalAnalyzer scanner;
  for (auto mode : {ErrorMode::Recover, ErrorMode::Stop}) {
    auto reference = scanner.scan(input, mode);
    for (auto backend : {
             Backend::Dfa,
             Backend::Simd,
#ifdef LEXER_COMPARISONS
             Backend::Flex,
             Backend::Re2c,
#endif
         }) {
      auto candidate = scanner.scan(input, mode, backend);
      if (!std::ranges::equal(reference.tokens(), candidate.tokens()) ||
          !std::ranges::equal(reference.diagnostics(), candidate.diagnostics()))
        return false;
    }
  }
  return true;
}
int main() {
  for (int offset = 0; offset < 32; ++offset) {
    for (int length = 1; length <= 97; ++length) {
      std::string input(offset, ' ');
      input += std::string(length, 'A');
      if (!equivalent(input))
        return 2;
      for (auto matcher : {detail::simd(false), detail::simd(true)}) {
        auto view = std::string_view(input).substr(offset);
        if (matcher(view).length != view.size())
          return 3;
      }
    }
  }
  for (int byte = 0; byte < 256; ++byte) {
    for (int lane = 1; lane <= 32; ++lane) {
      std::string input(65, '_');
      input[lane] = static_cast<char>(byte);
      for (auto matcher : {detail::simd(false), detail::simd(true)})
        if (matcher(input).length != detail::scalar(input).length)
          return 4;
    }
  }
  std::mt19937 rng(42);
  for (int n = 0; n < 2000; ++n) {
    std::string input(n % 128, ' ');
    constexpr std::string_view chars = "xy0x1e9_ \t\r\n/*<>+!=\\\"'@";
    for (auto &c : input)
      c = n % 2 ? chars[rng() % chars.size()] : static_cast<char>(rng());
    if (!equivalent(input))
      return 1;
  }
  return !equivalent("/* **/ if(x_1>>=0xff) return 1.2e-4; // x\n/*");
}
