#include "lexer/lexer.hpp"
#include <algorithm>
#include <random>
using namespace lexer;
bool equivalent(const std::string &input) {
  LexicalAnalyzer scanner;
  for (auto mode : {ErrorMode::Recover, ErrorMode::Stop}) {
    auto reference = scanner.scan(input, mode);
    auto candidate = scanner.scan(input, mode, Backend::Dfa);
    if (!std::ranges::equal(reference.tokens(), candidate.tokens()) ||
        !std::ranges::equal(reference.diagnostics(), candidate.diagnostics()))
      return false;
  }
  return true;
}
int main() {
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
