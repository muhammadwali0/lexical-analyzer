#include "../src/core/match.hpp"
#include "lexer/lexer.hpp"
#include <algorithm>
#include <random>
using namespace lexer;
#include "properties.hpp"
using lexer::test::equivalent;
int main() {
  for (int offset = 0; offset < 32; ++offset) {
    for (int length = 1; length <= 97; ++length) {
      std::string input(offset, ' ');
      input += std::string(length, 'A');
      if (!equivalent(input))
        return 2;
      for (auto matcher :
           {detail::simd(available(Backend::Sse2) ? Backend::Sse2
                                                  : Backend::Scalar),
            detail::simd(automatic_backend())}) {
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
      for (auto matcher :
           {detail::simd(available(Backend::Sse2) ? Backend::Sse2
                                                  : Backend::Scalar),
            detail::simd(automatic_backend())})
        if (matcher(input).length != detail::scalar(input).length)
          return 4;
    }
  }
  for (int length = 0; length <= 129; ++length) {
    const std::string body(length, 'x');
    for (auto input :
         {"/*" + body + "*/return", "//" + body + "\r\nreturn",
          "\"" + body + "\\n\" return", "\"" + body + "\\q\" return",
          std::string(length, '9') + ".1e-2",
          std::string(length, '\t') + "return"}) {
      if (!equivalent(input))
        return 5;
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
