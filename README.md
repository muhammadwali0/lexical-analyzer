# MiniLang lexical analyzer

[![CI](https://github.com/muhammadwali0/lexical-analyzer/actions/workflows/ci.yml/badge.svg)](https://github.com/muhammadwali0/lexical-analyzer/actions/workflows/ci.yml)
[![MIT license](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

MiniLang is a C++ library and command-line tool for comparing lexical analysis strategies on a small byte-oriented language. It produces token spans, reports malformed input with source locations, and lets you compare five scanners on the same text.

## Build and install

Use CMake 3.25+, Ninja and a recent GCC or Clang with a C++23 standard library. CMake probes C++26 draft mode and the library features the scanner uses. C++23 is the fallback. Python 3 enables CLI integration tests.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
cmake --install build/release --prefix "$HOME/.local"
echo 'return 42;' | build/release/lexer tokenize -
```

```text
0   KEYWORD   "return"
7   NUMBER    "42"
9   SYMBOL    ";"
11  EOF       ""
```

The newline from echo counts toward the EOF offset.

## Command line

```sh
lexer tokenize input.txt --backend dfa
lexer tokenize input.txt --format json --recover
lexer compare input.txt
lexer benchmark
lexer --help
```

The installed commands assume the installation's bin directory is on PATH. Compare checks token streams and diagnostics. Benchmark runs the original owning-token timing loop. The research driver below measures all backends. [CLI reference](docs/cli.md)

## Grammar

ASCII identifiers begin with a letter or underscore and may contain digits. The default keywords are `if`, `else`, `while` and `return`. Numbers include decimal integers, fractions, scientific notation, hexadecimal and binary integers. A decimal point requires a digit on both sides. Single quotes enclose one byte or escape. Double quotes enclose strings. Operators use longest match. Whitespace and line and block comments are skipped. MiniLang defines its own syntax independently of the C++ language used to implement it. [Complete grammar](docs/grammar.md)

## Architecture

```mermaid
flowchart LR
  Input[Source buffer] --> Choice{Backend}
  Choice --> Scalar
  Choice --> DFA
  Choice --> SIMD
  Choice --> Flex
  Choice --> re2c
  Scalar & DFA & SIMD & Flex & re2c --> Rules[Literal validation and keyword lookup]
  Rules --> Output[Token spans or counts]
  Rules --> Errors[Diagnostics and recovery]
```

| Backend | Recognition | Requirements |
| --- | --- | --- |
| scalar | Character tests and direct loops | Core |
| dfa | Compile-time table with byte transitions | Core |
| simd | Identifiers, whitespace, decimal prefixes, comments and quoted runs | SSE2 or AVX2, scalar fallback |
| flex | Generated reentrant scanner with mutable copy | Optional Flex and re2c build |
| re2c | Generated direct code over source bytes | Optional Flex and re2c build |

Use `--backend sse2` or `--backend avx2` to request an available path explicitly. Automatic dispatch selects AVX2, SSE2 or scalar according to CPU capabilities. The optional comparison build enables both generated scanners. [Architecture and build flags](docs/architecture.md)

## Library

```cpp
#include "lexer/lexer.hpp"
#include <iostream>

int main() {
  lexer::LexicalAnalyzer scanner;
  auto result = scanner.scan("return 42;", lexer::ErrorMode::Recover,
                             lexer::Backend::Automatic);
  for (std::size_t i = 0; i < result.tokens().size(); ++i)
    std::cout << lexer::token_type_name(result.tokens()[i].type) << ' '
              << result.lexeme(i) << '\n';
  return result.diagnostics().empty() ? 0 : 1;
}
```

Link the installed package with `find_package(MiniLang CONFIG REQUIRED)` and `target_link_libraries(app PRIVATE MiniLang::minilang)`. Keep the result alive while reading views. Pass an rvalue string to transfer the input buffer. [API and lifetimes](docs/api.md) · [Optimization notes](docs/optimization.md)

Use `scan_view` to borrow a byte range during scanning. Its result stores offsets and diagnostics independently of the source. Slice the original bytes while they are available. Use `scan` to keep the source with the result.

## Workload study

Median decimal MB/s with span output on one Intel Core i7-8665U, GCC 16.2.1, O3, C++2c. Each cell covers 15 processes at a 64 KiB target. Application inputs combine the project's two MiniLang examples. Malformed inputs include diagnostic recovery.

| Input | Scalar | DFA | SSE2 | AVX2 | Flex | re2c |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Application | 134.59 | 201.55 | 148.79 | 156.59 | 97.56 | 197.78 |
| Identifiers | 513.50 | 346.00 | 789.79 | 801.34 | 177.44 | 602.92 |
| Numbers | 171.06 | 209.50 | 207.00 | 206.60 | 138.79 | 237.94 |
| Operators | 64.11 | 104.07 | 60.95 | 60.80 | 64.71 | 136.79 |
| Comments | 185.01 | 386.92 | 2850.29 | 3030.25 | 198.86 | 920.33 |
| Malformed | 3.51 | 3.54 | 3.49 | 3.51 | 3.47 | 3.49 |

![Median throughput with round-bootstrap intervals](benchmarks/study/figures/throughput.png)

The study includes 9,345 process observations across 623 configurations. Long identifiers benefited from vector scanning. On application inputs the DFA had higher median throughput than AVX2. Results depend on the workload, compiler and host. [Reproduction commands](docs/benchmarking.md#reproduce-the-blocked-study) · [Research summary](research/README.md) · [Raw CSV](benchmarks/study/trials.csv)

## Compatibility and limits

Linux x86-64 is the tested platform. Other architectures use portable scalar recognition for the SIMD selection. Linux provides the hardware counters when permissions permit. Source offsets are limited to 32 bits and Flex accepts up to INT_MAX minus two bytes. Locations count bytes. JSON represents arbitrary bytes using Latin-1 code points. Large custom keyword sets incur linear searches.

[Testing and fuzzing](docs/testing.md) · [Contributing](CONTRIBUTING.md) · [Changelog](CHANGELOG.md) · [MIT license](LICENSE)
