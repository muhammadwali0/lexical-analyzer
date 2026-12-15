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

__attribute__((target("sse2"))) unsigned mask16(const char *p) {
  const auto bytes = _mm_loadu_si128(reinterpret_cast<const __m128i *>(p));
  const auto lower = _mm_or_si128(bytes, _mm_set1_epi8(32));
  const auto alpha =
      _mm_and_si128(_mm_cmpgt_epi8(lower, _mm_set1_epi8('a' - 1)),
                    _mm_cmpgt_epi8(_mm_set1_epi8('z' + 1), lower));
  const auto digit =
      _mm_and_si128(_mm_cmpgt_epi8(bytes, _mm_set1_epi8('0' - 1)),
                    _mm_cmpgt_epi8(_mm_set1_epi8('9' + 1), bytes));
  const auto valid = _mm_or_si128(_mm_or_si128(alpha, digit),
                                  _mm_cmpeq_epi8(bytes, _mm_set1_epi8('_')));
  return 0xffffu ^ _mm_movemask_epi8(valid);
}

__attribute__((target("avx2"))) unsigned mask32(const char *p) {
  const auto bytes = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p));
  const auto lower = _mm256_or_si256(bytes, _mm256_set1_epi8(32));
  const auto alpha =
      _mm256_and_si256(_mm256_cmpgt_epi8(lower, _mm256_set1_epi8('a' - 1)),
                       _mm256_cmpgt_epi8(_mm256_set1_epi8('z' + 1), lower));
  const auto digit =
      _mm256_and_si256(_mm256_cmpgt_epi8(bytes, _mm256_set1_epi8('0' - 1)),
                       _mm256_cmpgt_epi8(_mm256_set1_epi8('9' + 1), bytes));
  const auto valid =
      _mm256_or_si256(_mm256_or_si256(alpha, digit),
                      _mm256_cmpeq_epi8(bytes, _mm256_set1_epi8('_')));
  return ~static_cast<unsigned>(_mm256_movemask_epi8(valid));
}

template <bool wide> Match vectorMatch(std::string_view input) {
  if (!letter(input.front()))
    return scalar(input);
  std::size_t i = 0;
  if constexpr (wide) {
    while (input.size() - i >= 32) {
      auto invalid = mask32(input.data() + i);
      if (invalid)
        return {Action::Word, i + std::countr_zero(invalid)};
      i += 32;
    }
  }
  while (input.size() - i >= 16) {
    auto invalid = mask16(input.data() + i);
    if (invalid)
      return {Action::Word, i + std::countr_zero(invalid)};
    i += 16;
  }
  while (i < input.size() &&
         (letter(input[i]) || (input[i] >= '0' && input[i] <= '9')))
    ++i;
  return {Action::Word, i};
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
