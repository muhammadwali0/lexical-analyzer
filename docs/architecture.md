# Recognition and emission

Select the table scanner with `scanner.scan(input, lexer::ErrorMode::Recover, lexer::Backend::Dfa)`. Both scanners return an action and consumed byte count to a common loop. Numeric and quoted actions transfer control at the opening byte to shared literal validators. The loop applies the configured keyword vocabulary, builds token spans and handles malformed input.

## Transition table

The DFA builds 64 rows of 256 byte-sized state indices at compile time. Input bytes index columns as unsigned values. A zero transition leaves the current byte for the next match. The current state determines acceptance at a zero transition or EOF.

| State | Transition | Acceptance |
| --- | --- | --- |
| Start | Dispatch by ASCII byte | Missing edge consumes one invalid byte |
| Word | Loop on letters, underscore and digits | Identifier candidate |
| Space | Loop on all six whitespace bytes | Skip |
| Number, Quote | No outgoing edges | Validate from start |
| Symbol | No outgoing edges | Emit symbol |
| Operator prefix | Extend along spelling trie | Every prefix is an operator |
| Slash prefix | Second slash enters Line, star enters Block | Otherwise ordinary operator trie |
| Line | Loop except on CR or LF | Skip |
| Block | Star enters Star, other bytes loop | Unterminated comment at EOF |
| Star | Slash enters Closed, star loops, others return to Block | Unterminated comment at EOF |
| Closed | No outgoing edges | Skip |

## SIMD identifier scanning

Pass `Backend::Simd` or `Backend::Automatic` as the third argument to scan. On x86 with GCC or Clang the dispatcher tests CPU support once per input. It prefers AVX2, then SSE2, and otherwise selects scalar recognition. Other architectures use the scalar path. Function-local target attributes isolate the two instruction sets.

The scanner checks the first byte for a letter or underscore. Other token classes use scalar recognition. For identifiers it folds case with bit 5 for the letter comparison and checks digits and underscores on the original bytes. Inverting the validity mask and counting trailing zeros locates the first delimiter. The AVX2 path consumes complete 32-byte chunks, then the SSE2 loop consumes complete 16-byte chunks. Each unaligned load requires at least its full width of remaining input. The final partial chunk uses byte comparisons.

## Generated reference scanners

With Flex and re2c on PATH, build and check all five scanners using

```sh
cmake -S . -B build/comparisons -DCMAKE_BUILD_TYPE=Release -DLEXER_COMPARISONS=ON
cmake --build build/comparisons
ctest --test-dir build/comparisons --output-on-failure
build/comparisons/lexer compare
```

This adds `--backend flex` and `--backend re2c`. Both generators implement the same recognition actions as the native scanners. The shared emitter validates numbers and quoted literals, resolves keywords and recovers from errors. Differential agreement therefore tests the recognition layer. Independent expected-value tests cover shared logic.

re2c reads the source string directly with its trailing NUL and an explicit limit for embedded NUL bytes. Flex creates a mutable copy per scan using yy_scan_bytes, limiting input to INT_MAX minus two bytes. Its adapter restores the held byte and positions the reentrant scanner at the next offset after validation or recovery. This depends on Flex skeleton internals. Recheck the differential suite when upgrading Flex. Include setup and copying in end-to-end comparisons.
