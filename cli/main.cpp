#include "lexer/lexer.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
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
  std::cout << "=== Owning-token benchmark (best of five) ===\n";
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

void demo() {
  const LexicalAnalyzer lexer;

  run_demo(lexer, "Test 1", "if (x == 10) return y + z;");
  run_demo(lexer, "Test 2", "while (count1 == 3.14) { count1 = count1 + 1; }");
  run_demo(lexer, "Test 3", "else return value2 \\ 5;");
  run_demo(lexer, "Test 4", "ifx = 123;");
  run_demo(lexer, "Edge case: invalid float", "x = 3.;");
  run_demo(lexer, "Edge case: invalid character", "x = @;");

  run_benchmark(lexer);
}

namespace {
constexpr std::pair<std::string_view, Backend> backends[] = {
    {"scalar", Backend::Scalar}, {"dfa", Backend::Dfa},
    {"simd", Backend::Simd},     {"sse2", Backend::Sse2},
    {"avx2", Backend::Avx2},
#ifdef LEXER_COMPARISONS
    {"flex", Backend::Flex},     {"re2c", Backend::Re2c},
#endif
};
Backend parseBackend(std::string_view name) {
  if (name == "auto")
    return Backend::Automatic;
  for (auto [label, id] : backends)
    if (label == name)
      return id;
  throw std::invalid_argument("unknown backend");
}

std::string readInput(const std::string &path) {
  std::ifstream file;
  std::istream *stream = &std::cin;
  if (path != "-") {
    file.open(path, std::ios::binary);
    if (!file)
      throw std::runtime_error("cannot open " + path);
    stream = &file;
  }
  std::string result;
  char buffer[16384];
  while (stream->read(buffer, sizeof buffer) || stream->gcount())
    result.append(buffer, stream->gcount());
  if (stream->bad() || !stream->eof())
    throw std::runtime_error("cannot read " + path);
  return result;
}

void quotedBytes(std::string_view bytes) {
  constexpr char hex[] = "0123456789abcdef";
  std::cout << '"';
  for (unsigned char c : bytes) {
    if (c == '"' || c == '\\')
      std::cout << '\\' << c;
    else if (c < 32 || c >= 127)
      std::cout << "\\u00" << hex[c >> 4] << hex[c & 15];
    else
      std::cout << c;
  }
  std::cout << '"';
}

void render(const ScanResult &result, bool json) {
  if (json)
    std::cout << "{\"tokens\":[";
  size_t index = 0;
  for (auto token : result.tokens()) {
    auto name = token_type_name(token.type);
    if (json) {
      if (index)
        std::cout << ',';
      std::cout << "{\"type\":\"" << name << "\",\"offset\":" << token.offset
                << ",\"length\":" << token.length << ",\"lexeme\":";
      quotedBytes(result.lexeme(index));
      std::cout << '}';
    } else {
      std::cout << token.offset << "\t" << name << "\t";
      quotedBytes(result.lexeme(index));
      std::cout << '\n';
    }
    ++index;
  }
  if (json)
    std::cout << "],\"diagnostics\":[";
  index = 0;
  for (const auto &error : result.diagnostics()) {
    if (json) {
      if (index++)
        std::cout << ',';
      constexpr std::string_view categories[] = {
          "number", "invalid_byte", "unterminated_literal",
          "escape", "character",    "comment"};
      std::cout << "{\"category\":\""
                << categories[static_cast<unsigned>(error.kind)]
                << "\",\"offset\":" << error.offset
                << ",\"line\":" << error.line << ",\"column\":" << error.column
                << ",\"message\":";
      quotedBytes(error.message);
      std::cout << ",\"excerpt\":";
      quotedBytes(error.excerpt);
      std::cout << ",\"caret\":";
      quotedBytes(error.caret);
      std::cout << '}';
    } else {
      std::cerr << error.line << ':' << error.column << ": " << error.message
                << " (byte " << error.offset << ")\n";
      for (unsigned char c : error.excerpt)
        std::cerr << static_cast<char>(
            (c == '\t' || (c >= 32 && c < 127)) ? c : '?');
      std::cerr << '\n' << error.caret << '\n';
    }
  }
  if (json)
    std::cout << "]}\n";
}

int compare(const std::string &source) {
  LexicalAnalyzer scanner;
  auto reference = scanner.scan(source, ErrorMode::Recover);
  for (auto [name, id] : backends) {
    if (!available(id))
      continue;
    auto candidate = scanner.scan(source, ErrorMode::Recover, id);
    if (!std::ranges::equal(reference.tokens(), candidate.tokens()) ||
        !std::ranges::equal(reference.diagnostics(), candidate.diagnostics())) {
      std::cerr << name << " disagrees with scalar\n";
      return 3;
    }
    std::cout << name << " matched " << candidate.tokens().size()
              << " tokens and " << candidate.diagnostics().size()
              << " diagnostics\n";
  }
  return 0;
}

int run(int argc, char **argv) {
  const std::string_view command = argc > 1 ? argv[1] : "--help";
  if (command == "--help") {
    std::cout
        << "lexer tokenize [FILE|-] [--backend auto|scalar|dfa|simd|sse2|avx2"
#ifdef LEXER_COMPARISONS
           "|flex|re2c"
#endif
           "] "
           "[--format text|json] [--recover]\n"
           "lexer compare [FILE|-]\nlexer benchmark\nlexer demo\nlexer "
           "--version\n"
           "Tokenize reads stdin by default. Compare uses a built-in "
           "sample by default.\n";
    return 0;
  }
  if (command == "compare" && argc <= 3)
    return compare(argc == 3 ? readInput(argv[2])
                             : "if (_value == 0xff) return 3.5e-2; /* done */");
  if (command == "tokenize") {
    Backend backend = Backend::Automatic;
    ErrorMode mode = ErrorMode::Stop;
    bool json = false;
    std::string path;
    for (int i = 2; i < argc; ++i) {
      std::string_view arg = argv[i];
      if (arg == "--recover")
        mode = ErrorMode::Recover;
      else if (arg == "--backend" && i + 1 < argc)
        backend = parseBackend(argv[++i]);
      else if (arg == "--format" && i + 1 < argc) {
        std::string_view format = argv[++i];
        if (format != "text" && format != "json")
          throw std::invalid_argument("unknown output format");
        json = format == "json";
      } else if (path.empty() && (arg == "-" || !arg.starts_with("-")))
        path = arg;
      else
        throw std::invalid_argument("unexpected or incomplete argument: " +
                                    std::string(arg));
    }
    auto result = LexicalAnalyzer{}.scan(readInput(path.empty() ? "-" : path),
                                         mode, backend);
    render(result, json);
    return result.diagnostics().empty() ? 0 : 1;
  }
  if (argc != 2)
    throw std::invalid_argument("unexpected arguments");
  if (command == "--version")
    std::cout << "lexer " << LEXER_VERSION << '\n';
  else if (command == "benchmark")
    run_benchmark(LexicalAnalyzer{});
  else if (command == "demo")
    demo();
  else
    throw std::invalid_argument("unknown command, see lexer --help");
  return 0;
}
} // namespace
int main(int argc, char **argv) {
  try {
    std::cout.exceptions(std::ios::badbit | std::ios::failbit);
    int status = run(argc, argv);
    std::cout.flush();
    return status;
  } catch (const std::exception &error) {
    std::cerr << "lexer: " << error.what() << '\n';
    return 2;
  }
}
