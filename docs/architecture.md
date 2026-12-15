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

## SIMD boundary detection

Automatic dispatch chooses AVX2, SSE2 or scalar once per input. Explicit SSE2 and AVX2 requests check CPU support before calling target-specific functions. GCC and Clang compile vector masks on x86. Other platforms use scalar automatic dispatch.

The scanner classifies ASCII identifiers, whitespace and initial decimal digit runs. It searches for CR or LF in line comments and for a slash immediately following a star in block comments. A one-bit shift aligns star lanes with their potential closing slash. The preceding byte supplies the carry across vector blocks. Starting the slash search at byte three prevents the opener's star from closing the same comment.

Inside double quotes the first quote, backslash, CR or LF ends the vector prefix. The shared validator resumes there to handle escapes and errors. Character literals and the remainder of numeric syntax use shared validation. A one-byte lookahead bypasses vector setup for isolated spaces, digits and identifier characters.

Each unaligned load requires a full block of remaining bytes. AVX2 consumes 32-byte blocks before a possible 16-byte SSE2 block. Scalar comparisons finish the tail. The Linux bounds test places the end of the input immediately before a protected page.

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
