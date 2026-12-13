#include "lexer/lexer.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
using namespace lexer;
void print_tokens(const std::vector<Token> &tokens) {
  for (const auto &token : tokens) {
    std::cout << '[' << token_type_name(token.type) << ": " << token.lexeme
              << "]\n";
  }
}

void run_demo(const LexicalAnalyzer &lexer, std::string_view label,
              std::string_view input) {
  std::cout << "=== " << label << " ===\n";
  std::cout << "INPUT: " << input << "\n";
  try {
    print_tokens(lexer.tokenize(input));
  } catch (const std::exception &ex) {
    std::cout << "LEXICAL ERROR: " << ex.what() << '\n';
  }
  std::cout << '\n';
}

void run_benchmark(const LexicalAnalyzer &lexer) {
  std::cout << "=== PERFORMANCE (C++26, -O2) ===\n";
  std::cout << "Lines,Characters,Tokens,Time_ms\n";

  for (const int lines : {10, 100, 1000, 10000}) {
    std::string input;
    input.reserve(static_cast<std::size_t>(lines) * 42);
    for (int i = 0; i < lines; ++i) {
      input += "if (value" + std::to_string(i) + " == 3.14) return value" +
               std::to_string(i) + " + 1; ";
    }

    // Run multiple iterations and report the best time to reduce scheduler
    // noise.
    double best_ms = 1e100;
    std::size_t token_count = 0;
    for (int repeat = 0; repeat < 5; ++repeat) {
      const auto start = std::chrono::steady_clock::now();
      const auto tokens = lexer.tokenize(input);
      const auto end = std::chrono::steady_clock::now();
      token_count = tokens.size();
      const std::chrono::duration<double, std::milli> elapsed = end - start;
      if (elapsed.count() < best_ms) {
        best_ms = elapsed.count();
      }
    }

    std::cout << lines << ',' << input.size() << ',' << token_count << ','
              << std::fixed << std::setprecision(3) << best_ms << '\n';
  }
}

int main() {
  const LexicalAnalyzer lexer;

  run_demo(lexer, "Test 1", "if (x == 10) return y + z;");
  run_demo(lexer, "Test 2", "while (count1 == 3.14) { count1 = count1 + 1; }");
  run_demo(lexer, "Test 3", "else return value2 \\ 5;");
  run_demo(lexer, "Test 4", "ifx = 123;");
  run_demo(lexer, "Edge case: invalid float", "x = 3.;");
  run_demo(lexer, "Edge case: invalid character", "x = @;");

  run_benchmark(lexer);
  return 0;
}
