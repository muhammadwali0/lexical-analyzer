cmake_minimum_required(VERSION 3.25)
project(MiniLangLexer VERSION 0.2.0 LANGUAGES CXX)
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag("-std=c++2c" LEXER_HAS_CXX2C)
include(CheckCXXSourceCompiles)
if(LEXER_HAS_CXX2C)
  set(CMAKE_REQUIRED_FLAGS "-std=c++2c")
else()
  set(CMAKE_REQUIRED_FLAGS "-std=c++23")
endif()
check_cxx_source_compiles([=[
  #include <algorithm>
  #include <span>
  #include <string_view>
  constexpr std::string_view word = "while";
  static_assert(word.contains('w'));
  int main() {
    std::span<const char> bytes(word.data(), word.size());
    return std::ranges::find(bytes, 'w') == bytes.end();
  }
]=] LEXER_HAS_REQUIRED_FEATURES)
unset(CMAKE_REQUIRED_FLAGS)
if(NOT LEXER_HAS_REQUIRED_FEATURES)
  message(FATAL_ERROR "The scanner requires string_view::contains, span, and ranges::find")
endif()

option(LEXER_SANITIZERS "Instrument library, CLI and tests with ASan and UBSan" OFF)
if(LEXER_SANITIZERS)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "Sanitizer builds require GCC or Clang")
  endif()
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()
add_library(minilang src/scalar/lexer.cpp src/dfa/lexer.cpp src/simd/lexer.cpp)
target_compile_features(minilang PUBLIC cxx_std_23)
if(LEXER_HAS_CXX2C)
  target_compile_options(minilang PUBLIC -std=c++2c)
endif()
target_include_directories(minilang PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>" "$<INSTALL_INTERFACE:include>")
add_executable(lexer cli/main.cpp)
target_link_libraries(lexer PRIVATE minilang)
include(CTest)
if(BUILD_TESTING)
  add_executable(lexer_tests tests/legacy.cpp)
  target_link_libraries(lexer_tests PRIVATE minilang)
  add_test(NAME legacy COMMAND lexer_tests)
  add_executable(grammar_tests tests/grammar.cpp)
  target_link_libraries(grammar_tests PRIVATE minilang)
  add_test(NAME grammar COMMAND grammar_tests)
  add_executable(ownership_tests tests/ownership.cpp)
  target_link_libraries(ownership_tests PRIVATE minilang)
  add_test(NAME ownership COMMAND ownership_tests)
  add_executable(diagnostic_tests tests/diagnostics.cpp)
  target_link_libraries(diagnostic_tests PRIVATE minilang)
  add_test(NAME diagnostics COMMAND diagnostic_tests)
  add_executable(differential_tests tests/differential.cpp)
  target_link_libraries(differential_tests PRIVATE minilang)
  add_test(NAME differential COMMAND differential_tests)
endif()
install(TARGETS minilang lexer EXPORT MiniLangTargets)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT MiniLangTargets NAMESPACE MiniLang:: DESTINATION lib/cmake/MiniLang)
