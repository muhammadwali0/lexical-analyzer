#include "instrumentation.hpp"
#include "lexer/lexer.hpp"
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <memory_resource>
#include <optional>
#include <stdexcept>

namespace {
using namespace lexer;
using Clock = std::chrono::steady_clock;
constexpr auto recover = ErrorMode::Recover;

Backend selectBackend(std::string_view name) {
  if (name == "scalar")
    return Backend::Scalar;
  if (name == "dfa")
    return Backend::Dfa;
  if (name == "auto")
    return Backend::Automatic;
#ifndef LEXER_BASELINE
  if (name == "sse2" && available(Backend::Sse2))
    return Backend::Sse2;
  if (name == "avx2" && available(Backend::Avx2))
    return Backend::Avx2;
#endif
#ifdef LEXER_COMPARISONS
  if (name == "flex")
    return Backend::Flex;
  if (name == "re2c")
    return Backend::Re2c;
#endif
  throw std::invalid_argument("unknown or unavailable backend");
}

std::string load(const char *path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  file.exceptions(std::ios::badbit | std::ios::failbit);
  auto size = file.tellg();
  if (size <= 0 || size > UINT32_MAX)
    throw std::length_error("invalid trial size");
  std::string input(static_cast<std::size_t>(size), ' ');
  file.seekg(0);
  file.read(input.data(), size);
  return input;
}

void verify(const auto &result, const ScanResult &reference,
            std::string_view source) {
  if (!std::ranges::equal(reference.tokens(), result.tokens()) ||
      !std::ranges::equal(reference.diagnostics(), result.diagnostics()))
    throw std::runtime_error("stream or diagnostic mismatch");
  std::size_t end = 0;
  for (std::size_t i = 0; i < result.tokens().size(); ++i) {
    auto token = result.tokens()[i];
    const bool eof = i + 1 == result.tokens().size();
    if (token.offset < end || token.offset > source.size() ||
        token.length > source.size() - token.offset ||
        (token.type == TokenType::End) != eof || (token.length == 0) != eof ||
        (eof && token.offset != source.size()) ||
        source.substr(token.offset, token.length) != reference.lexeme(i))
      throw std::runtime_error("invalid span");
    if constexpr (requires { result.lexeme(i); })
      if (result.lexeme(i) != reference.lexeme(i))
        throw std::runtime_error("invalid lexeme");
    end = token.offset + token.length;
  }
}

int trial(char **args) {
  auto backend = selectBackend(args[2]);
  std::string_view mode = args[3];
  auto startLoad = Clock::now();
  auto source = load(args[1]);
  auto loadSeconds =
      std::chrono::duration<double>(Clock::now() - startLoad).count();
  LexicalAnalyzer scanner;
  if (mode == "linear")
    scanner = LexicalAnalyzer({"if", "else", "while", "return"});
  auto expected = scanner.count(source, recover, Backend::Scalar);
  std::size_t reserve = 0;
  if (mode == "exact")
    reserve = expected.tokens;
  else if (mode == "heuristic")
    reserve = source.size() / 4 + 1;
  else if (mode != "spans" && mode != "copy" && mode != "count" &&
           mode != "borrow" && mode != "owning" && mode != "arena" &&
           mode != "linear" && mode != "copy_only")
    throw std::invalid_argument("unknown trial mode");
#ifdef LEXER_BASELINE
  if (mode == "borrow")
    throw std::invalid_argument("baseline requires ownership");
#endif
  double firstSeconds = 0;
  for (int iteration = 0; iteration < 3; ++iteration) {
    std::string input = source;
    auto alignment = reinterpret_cast<std::uintptr_t>(input.data()) % 32;
    std::optional<ScanResult> result;
#ifndef LEXER_BASELINE
    std::optional<OffsetResult> borrowed;
#endif
    std::optional<std::string> copied;
    std::pmr::monotonic_buffer_resource arena;
    std::optional<std::pmr::vector<std::pmr::string>> storage;
    auto &strings = storage.emplace(
        mode == "arena" ? &arena : std::pmr::new_delete_resource());
    ScanStats counts;
    Counters counters;
    allocations = bytes = 0;
    counters.start();
    auto cpu = std::clock();
    auto start = Clock::now();
    if (mode == "count")
      counts = scanner.count(input, recover, backend);
    else if (mode == "copy_only")
      copied.emplace(input);
#ifndef LEXER_BASELINE
    else if (mode == "borrow")
      borrowed.emplace(scanner.scan_view(input, recover, backend));
#endif
    else {
      if (mode == "copy")
        result.emplace(scanner.scan(input, recover, backend, reserve));
      else
        result.emplace(
            scanner.scan(std::move(input), recover, backend, reserve));
      if (mode == "owning" || mode == "arena") {
        strings.reserve(result->tokens().size());
        for (std::size_t i = 0; i < result->tokens().size(); ++i)
          strings.emplace_back(result->lexeme(i));
      }
    }
    auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    auto cpuSeconds = double(std::clock() - cpu) / CLOCKS_PER_SEC;
    counters.stop();
    auto calls = allocations, allocated = bytes;
    if (iteration == 0)
      firstSeconds = elapsed;
    if (iteration != 2)
      continue;
    std::size_t capacity = 0;
#ifndef LEXER_BASELINE
    if (result)
      capacity = result->capacity();
    if (borrowed)
      capacity = borrowed->capacity();
#endif
    std::cout << std::setprecision(12) << elapsed << ',' << cpuSeconds << ','
              << expected.tokens << ',' << expected.diagnostics << ',' << calls
              << ',' << allocated;
    counters.finish(source.size(), true);
    std::cout << ',' << loadSeconds << ',';
#ifndef LEXER_BASELINE
    std::cout << capacity * sizeof(SpanToken);
#endif
    // Validate after sampling RSS so the oracle cannot inflate the trial peak.
    auto reference = LexicalAnalyzer{}.scan(source, recover, Backend::Scalar);
    ScanStats oracle{reference.tokens().size(), reference.diagnostics().size(),
                     0};
    for (auto token : reference.tokens())
      oracle.keywords += token.type == TokenType::Keyword;
    if (oracle != expected || (mode == "count" && counts != oracle))
      throw std::runtime_error("count mismatch");
    if (copied && *copied != source)
      throw std::runtime_error("copy mismatch");
    if (result)
      verify(*result, reference, source);
#ifndef LEXER_BASELINE
    else if (borrowed)
      verify(*borrowed, reference, source);
#endif
    else
      verify(scanner.scan(source, recover, backend), reference, source);
    if (mode == "arena" || mode == "owning") {
      if (strings.size() != oracle.tokens)
        throw std::runtime_error("missing strings");
      for (std::size_t i = 0; i < strings.size(); ++i)
        if (strings[i] != reference.lexeme(i))
          throw std::runtime_error("copy mismatch");
    }
    auto release = Clock::now();
    storage.reset();
    arena.release();
    result.reset();
    copied.reset();
#ifndef LEXER_BASELINE
    borrowed.reset();
#endif
    auto destruction =
        std::chrono::duration<double>(Clock::now() - release).count();
    std::cout << ',' << destruction << ',' << firstSeconds << ',' << alignment
              << '\n';
  }
  return 0;
}
} // namespace
int main(int argc, char **argv) {
  if (argc != 4)
    return 2;
  try {
    return trial(argv);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
