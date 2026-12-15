#include "lexer/lexer.hpp"
#include <algorithm>
#include <stdexcept>
#ifdef __linux__
#include <sys/mman.h>
#include <unistd.h>
#endif
using namespace lexer;
int main() {
  LexicalAnalyzer scanner;
  auto detached = scanner.scan_view(std::string("ok @"));
  if (detached.tokens().size() != 2 || detached.diagnostics().size() != 1 ||
      detached.diagnostics()[0].excerpt != "ok @")
    return 1;
#ifdef __linux__
  // No pages need to be faulted in to test rejection above the offset limit.
#if SIZE_MAX > UINT32_MAX
  constexpr std::size_t oversized = std::size_t{UINT32_MAX} + 1;
  auto mapping = static_cast<char *>(
      mmap(nullptr, oversized, PROT_READ,
           MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
  if (mapping != MAP_FAILED) {
    bool rejected = false;
    try {
      (void)scanner.scan_view({mapping, oversized});
    } catch (const std::length_error &) {
      rejected = true;
    }
    if (munmap(mapping, oversized) || !rejected)
      return 5;
  }
#endif
  const auto page = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
  auto memory =
      static_cast<char *>(mmap(nullptr, page * 2, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
  if (memory == MAP_FAILED || mprotect(memory + page, page, PROT_NONE))
    return 2;
  for (auto prefix : {"a", "1", " ", "//", "/*", "\"", "'", "0x", "\t"}) {
    for (int n = 0; n <= 130; ++n) {
      auto input =
          std::string(prefix) + std::string(n, prefix[0] == '1'   ? '8'
                                               : prefix[0] == '/' ? '*'
                                               : prefix[0] == ' ' ? ' '
                                                                  : 'a');
      auto start = memory + page - input.size();
      std::copy(input.begin(), input.end(), start);
      auto reference = scanner.scan(input, ErrorMode::Recover);
      for (auto backend : {
               Backend::Scalar,
               Backend::Dfa,
               Backend::Sse2,
               Backend::Avx2,
               Backend::Automatic,
#ifdef LEXER_COMPARISONS
               Backend::Flex,
               Backend::Re2c,
#endif
           }) {
        if (!available(backend))
          continue;
        auto result = scanner.scan_view({start, input.size()},
                                        ErrorMode::Recover, backend);
        if (!std::ranges::equal(reference.tokens(), result.tokens()) ||
            !std::ranges::equal(reference.diagnostics(), result.diagnostics()))
          return 3;
      }
    }
  }
  if (munmap(memory, page * 2))
    return 4;
#endif
}
