#include "../core/match.hpp"
#include <bit>
#include <stdexcept>

#if (defined(__x86_64__) || defined(__i386__)) &&                              \
    (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define LEXER_X86_DISPATCH
#endif

namespace lexer::detail {
#ifdef LEXER_X86_DISPATCH
namespace {
constexpr bool letter(unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

enum class Run { Word, Space, Digit, Line, Block, String };

// A set bit marks the first byte that needs scalar attention. For block
// comments the matching slash occupies the lane after the opening star.
template <Run kind, class Bytes, class Mask>
__attribute__((always_inline)) inline void boundaries(const Bytes &bytes,
                                                      Mask &result) {
  auto digits = (bytes >= '0') & (bytes <= '9');
  if constexpr (kind == Run::Digit)
    result = ~digits;
  else if constexpr (kind == Run::Space)
    result = ~((bytes == ' ') | ((bytes >= 9) & (bytes <= 13)));
  else if constexpr (kind == Run::Line)
    result = (bytes == 10) | (bytes == 13);
  else if constexpr (kind == Run::String)
    result = (bytes == '"') | (bytes == 92) | (bytes == 10) | (bytes == 13);
  else if constexpr (kind == Run::Block)
    result = bytes == '/';
  else {
    auto lower = bytes | 32;
    result = ~(((lower >= 'a') & (lower <= 'z')) | digits | (bytes == '_'));
  }
}

template <Run kind>
__attribute__((target("sse2"))) unsigned mask16(const char *p) {
  using Bytes = unsigned char __attribute__((vector_size(16)));
  Bytes bytes;
  __builtin_memcpy(&bytes, p, sizeof bytes);
  decltype(bytes == '/') lanes;
  boundaries<kind>(bytes, lanes);
  auto mask = static_cast<unsigned>(_mm_movemask_epi8((__m128i)lanes));
  if constexpr (kind == Run::Block) {
    // The search starts after the two-byte opener, so p[-1] is readable.
    auto stars =
        static_cast<unsigned>(_mm_movemask_epi8((__m128i)(bytes == '*')));
    mask &= (stars << 1) | static_cast<unsigned>(p[-1] == '*');
  }
  return mask & 0xffffu;
}
template <Run kind>
__attribute__((target("avx2"))) unsigned mask32(const char *p) {
  using Bytes = unsigned char __attribute__((vector_size(32)));
  Bytes bytes;
  __builtin_memcpy(&bytes, p, sizeof bytes);
  decltype(bytes == '/') lanes;
  boundaries<kind>(bytes, lanes);
  auto mask = static_cast<unsigned>(_mm256_movemask_epi8((__m256i)lanes));
  if constexpr (kind == Run::Block) {
    // The search starts after the two-byte opener, so p[-1] is readable.
    auto stars =
        static_cast<unsigned>(_mm256_movemask_epi8((__m256i)(bytes == '*')));
    mask &= (stars << 1) | static_cast<unsigned>(p[-1] == '*');
  }
  return mask & 0xffffffffu;
}
template <Run kind, bool wide>
std::size_t prefix(std::string_view input, std::size_t i = 0) {
#ifdef LEXER_SCALAR_RUN
  if constexpr (kind != Run::LEXER_SCALAR_RUN)
#endif
  {
    if constexpr (wide) {
      while (input.size() - i >= 32) {
        auto mask = mask32<kind>(input.data() + i);
        if (mask)
          return i + std::countr_zero(mask);
        i += 32;
      }
    }
    while (input.size() - i >= 16) {
      auto mask = mask16<kind>(input.data() + i);
      if (mask)
        return i + std::countr_zero(mask);
      i += 16;
    }
  }
  for (; i < input.size(); ++i) {
    auto c = input[i];
    if constexpr (kind == Run::Word) {
      if (!letter(c) && (c < '0' || c > '9'))
        break;
    }
    if constexpr (kind == Run::Digit) {
      if (c < '0' || c > '9')
        break;
    }
    if constexpr (kind == Run::Space) {
      if (c != ' ' && (c < 9 || c > 13))
        break;
    }
    if constexpr (kind == Run::Line || kind == Run::String) {
      if (c == 10 || c == 13)
        break;
    }
    if constexpr (kind == Run::String) {
      if (c == '"' || c == 92)
        break;
    }
    if constexpr (kind == Run::Block) {
      if (c == '/' && input[i - 1] == '*')
        break;
    }
  }
  return i;
}

template <bool wide> Match vectorMatch(std::string_view input) {
  auto c = input.front();
  const auto next = input.size() > 1 ? input[1] : char{};
  if (c == ' ' && next != ' ' && (next < 9 || next > 13))
    return {Action::Skip, 1};
  if (c >= '0' && c <= '9' && (next < '0' || next > '9'))
    return {Action::Numeric, 1};
  if (letter(c) && !letter(next) && (next < '0' || next > '9'))
    return {Action::Word, 1};
  if (letter(c))
    return {Action::Word, prefix<Run::Word, wide>(input)};
  if (c == ' ' || (c >= 9 && c <= 13))
    return {Action::Skip, prefix<Run::Space, wide>(input)};
  if (c >= '0' && c <= '9')
    return {Action::Numeric, prefix<Run::Digit, wide>(input)};
  if (c == '"')
    return {Action::Quote, prefix<Run::String, wide>(input, 1)};
  if (input.starts_with("//"))
    return {Action::Skip, prefix<Run::Line, wide>(input, 2)};
  if (input.starts_with("/*")) {
    // The slash immediately after the opener cannot close the comment.
    if (input.size() < 4)
      return {Action::OpenComment, input.size()};
    auto slash = prefix<Run::Block, wide>(input, 3);
    if (slash == input.size())
      return {Action::OpenComment, slash};
    return {Action::Skip, slash + 1};
  }
  return scalar(input);
}
} // namespace
#endif

Matcher simd(Backend requested) {
#ifdef LEXER_X86_DISPATCH
  if (requested == Backend::Avx2 && available(requested))
    return vectorMatch<true>;
  if (requested == Backend::Sse2 && available(requested))
    return vectorMatch<false>;
#endif
  if (requested != Backend::Scalar)
    throw std::invalid_argument("requested SIMD path unavailable");
  return scalar;
}
} // namespace lexer::detail

namespace lexer {
bool available(Backend backend) noexcept {
#ifdef LEXER_X86_DISPATCH
  if (backend == Backend::Avx2)
    return __builtin_cpu_supports("avx2");
  if (backend == Backend::Sse2)
    return __builtin_cpu_supports("sse2");
#endif
  return backend != Backend::Avx2 && backend != Backend::Sse2;
}
Backend automatic_backend() noexcept {
  if (available(Backend::Avx2))
    return Backend::Avx2;
  if (available(Backend::Sse2))
    return Backend::Sse2;
  return Backend::Scalar;
}
} // namespace lexer
