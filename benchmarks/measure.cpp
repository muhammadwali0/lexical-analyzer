#include "lexer/lexer.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>
#ifdef __linux__
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace {
std::size_t allocations, bytes;
}
void *operator new(std::size_t n) {
  auto p = std::malloc(n ? n : 1);
  if (!p)
    throw std::bad_alloc();
  ++allocations;
  bytes += n;
  return p;
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }

namespace {
using namespace lexer;
std::string dataset(std::string_view name, std::size_t target) {
  std::mt19937 rng(42);
  std::string source;
  while (source.size() < target) {
    auto id = std::to_string(rng() % 10000);
    if (name == "mixed")
      source += "while (count_" + id + " != 0) { /* update */ count_" + id +
                " -= 1; if (ready) return \"done\"; }\n";
    else if (name == "identifiers")
      source +=
          "accumulated_sensor_reading_for_channel_" + id + " _x" + id + " ";
    else if (name == "numbers")
      source += id + " 1.25e-7 0xdead 0B101 42.3 ";
    else if (name == "operators")
      source += "++ >>= << && -> != == *= % + - | / ";
    else if (name == "comments")
      source +=
          "/* " + id + std::string(120, '*') + "/ // skip to end of line\n";
    else if (name == "strings")
      source += "\"quoted\\ntext " + id + " with \\\"escapes\\\"\" '\\t' ";
    else if (name == "malformed")
      source += "@ 0b12 3e+ \"\\q\" " + id + " ;\n";
    else if (name == "adversarial")
      source += std::string(4096, 'a') + " /*" + std::string(4096, '*') + "/ ";
    else
      throw std::invalid_argument("dataset");
  }
  return source;
}

struct Counters {
#ifdef __linux__
  int descriptors[5] = {-1, -1, -1, -1, -1};
  Counters() {
    int i = 0;
    for (auto event :
         {PERF_COUNT_HW_CPU_CYCLES, PERF_COUNT_HW_INSTRUCTIONS,
          PERF_COUNT_HW_BRANCH_INSTRUCTIONS, PERF_COUNT_HW_BRANCH_MISSES,
          PERF_COUNT_HW_CACHE_MISSES}) {
      perf_event_attr attr{};
      attr.type = PERF_TYPE_HARDWARE;
      attr.size = sizeof attr;
      attr.config = event;
      attr.disabled = 1;
      attr.exclude_kernel = 1;
      attr.exclude_hv = 1;
      attr.read_format =
          PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
      descriptors[i++] = syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
    }
  }
  ~Counters() {
    for (int fd : descriptors)
      if (fd >= 0)
        close(fd);
  }
#endif
  void start() {
#ifdef __linux__
    for (int fd : descriptors)
      if (fd >= 0)
        ioctl(fd, PERF_EVENT_IOC_ENABLE, 0);
#endif
  }
  void stop() {
#ifdef __linux__
    for (int fd : descriptors)
      if (fd >= 0)
        ioctl(fd, PERF_EVENT_IOC_DISABLE, 0);
#endif
  }
  void finish(std::size_t size) {
#ifdef __linux__
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    std::cout << ',' << usage.ru_maxrss;
    for (int i = 0; i < 5; ++i) {
      std::uint64_t values[3]{};
      std::cout << ',';
      if (descriptors[i] >= 0 &&
          read(descriptors[i], values, sizeof values) == sizeof values &&
          values[2])
        std::cout << double(values[0]) * values[1] / values[2] /
                         (i < 2 ? size : 1);
    }
#else
    std::cout << ",,,,,,";
#endif
  }
};

int run(char **args) {
  std::string_view name = args[1], backend = args[3], mode = args[4];
  auto target = std::stoul(args[2]);
  int repeats = std::stoi(args[5]);
  if (!target || repeats < 1)
    return 2;
  auto source = dataset(name, target);
  Backend id;
  if (backend == "scalar")
    id = Backend::Scalar;
  else if (backend == "dfa")
    id = Backend::Dfa;
  else if (backend == "sse2")
    id = Backend::Sse2;
  else if (backend == "avx2")
    id = Backend::Avx2;
  else if (backend == "auto")
    id = Backend::Automatic;
  else if (backend == "simd")
    id = Backend::Simd;
#ifdef LEXER_COMPARISONS
  else if (backend == "flex")
    id = Backend::Flex;
  else if (backend == "re2c")
    id = Backend::Re2c;
#endif
  else
    return 2;
  LexicalAnalyzer scanner;
  constexpr auto recover = ErrorMode::Recover;
  if (!available(id))
    throw std::invalid_argument("backend unavailable");
  ScanStats expected;
  // Derive the count oracle from the materialised reference, outside timing.
  {
    auto reference = scanner.scan(source, recover, Backend::Scalar);
    auto candidate = scanner.scan(source, recover, id);
    if (!std::ranges::equal(reference.tokens(), candidate.tokens()) ||
        !std::ranges::equal(reference.diagnostics(), candidate.diagnostics()))
      return 3;
    for (std::size_t i = 0; i < reference.tokens().size(); ++i) {
      if (reference.lexeme(i) != candidate.lexeme(i))
        return 3;
      expected.keywords += reference.tokens()[i].type == TokenType::Keyword;
    }
    expected.tokens = reference.tokens().size();
    expected.diagnostics = reference.diagnostics().size();
    if (reference.tokens().empty() ||
        reference.tokens().back() !=
            SpanToken{TokenType::End, static_cast<std::uint32_t>(source.size()),
                      0})
      return 3;
  }
  if (scanner.count(source, recover, id) != expected)
    return 3;
  if (mode != "count" && mode != "spans" && mode != "reserved" &&
      mode != "owning")
    return 2;
  for (int repeat = -2; repeat < repeats; ++repeat) {
    std::string input = source;
    Counters counters;
    auto reserve = mode == "reserved" ? expected.tokens : 0;
    using Clock = std::chrono::steady_clock;
    counters.start();
    allocations = bytes = 0;
    auto start = Clock::now();
    bool valid;
    if (mode == "count")
      valid = scanner.count(input, recover, id) == expected;
    else {
      auto result = scanner.scan(std::move(input), recover, id, reserve);
      valid = result.tokens().size() == expected.tokens &&
              result.diagnostics().size() == expected.diagnostics;
      if (mode == "owning") {
        std::vector<Token> owned;
        owned.reserve(result.tokens().size());
        for (auto token : result.tokens())
          owned.push_back(
              {token.type, std::string(result.lexeme(owned.size()))});
        valid = valid && owned.size() == expected.tokens;
      }
    }
    auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    counters.stop();
    auto calls = allocations, allocated = bytes;
    if (!valid)
      return 3;
    if (repeat < 0)
      continue;
    std::cout << name << ',' << source.size() << ',' << backend << ',' << mode
              << ',' << repeat << ',' << expected.tokens << ','
              << expected.diagnostics << ',' << elapsed << ','
              << source.size() / elapsed / 1e6 << ','
              << expected.tokens / elapsed << ',' << calls << ',' << allocated;
    counters.finish(source.size());
    std::cout << '\n';
  }
  return 0;
}
} // namespace
int main(int argc, char **argv) {
  if (argc != 6)
    return 2;
  try {
    return run(argv);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 2;
  }
}
