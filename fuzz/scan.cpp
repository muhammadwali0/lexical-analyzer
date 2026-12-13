#include "../tests/properties.hpp"
#include <cstdlib>
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data,
                                      std::size_t size) {
  if (!lexer::test::equivalent(
          std::string(reinterpret_cast<const char *>(data), size)))
    std::abort();
  return 0;
}
