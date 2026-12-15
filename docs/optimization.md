# Storage and recognition costs

The result owns one string and a contiguous vector of records. Each record contains an enum and two 32-bit integers. On the measured GCC build each record occupies 12 bytes. Offsets keep copies and moves independent of the original string address. Reacquire borrowed spans and views after moving a result.

Pass an expected token count including EOF as the fourth argument to scan to reserve capacity. The default lets the vector grow. Byte length alone is a poor predictor of token density. A long comment yields one EOF while a sequence of punctuation can emit one record per byte. A known count lets the vector use one allocation, which limits the case for adding an arena to this path. The benchmark measures the idealized exact-count case separately.

For aggregate analysis, count takes a const string reference, error mode and backend and returns token, keyword and diagnostic counts. The scanner specializes the same loop at compile time to omit token storage and diagnostic rendering. Counts include EOF. Keyword lookup uses complete views without allocating per word.

The DFA spends 16 KiB on byte transitions. SIMD only loads complete blocks. Short identifiers take the byte tail. Neither choice guarantees a throughput improvement on a particular source distribution. See the [storage ablation and workload measurements](../research/README.md).

## Controlled builds

The normal DFA uses direct 256-byte rows. Set LEXER_COMPRESSED_DFA=ON to merge input columns with identical transitions in every reachable state. The compiler constructs a 256-byte map and 46 rows of 32 bytes each, totalling 1,728 bytes. Terminal digit, quote and punctuation states return after the first transition. The extra byte-map load in the compressed variant is a separate experimental factor.

The default vocabulary uses comparisons against four string literals. Supplying a vocabulary, including an empty list, selects a linear search over owned strings. Supplying the four defaults explicitly provides a control for the lookup experiment.

Set LEXER_SCALAR_RUN to Word, Digit, Space, Line, Block or String to bypass vector blocks for just that run class. The same byte tail handles the entire run. An empty value enables all vector paths. These switches apply at compile time.

LEXER_USE_CXX26=OFF selects the C++23 fallback on the tested compilers. MiniLang uses C++23 string_view::contains and C++20 consteval, ranges and spans. GCC 16.2.1 and Clang 23.1.5 both advertised pack indexing and computed static assertion messages in C++2c mode. The scanner needs neither feature. Exact offsets require rejecting oversized input, making saturating arithmetic unsuitable for that conversion.
