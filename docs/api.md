# Token storage and ownership

```cpp
#include "lexer/lexer.hpp"

lexer::LexicalAnalyzer scanner;
auto result = scanner.scan("return _value;");
auto keyword = result.lexeme(0); // borrows the six bytes spelling return
```

Pass an rvalue string to transfer its storage into the result. Passing an lvalue copies the source once. Each token stores its type, byte offset and byte length. Reading its lexeme creates a view into the result's source buffer. The final token has type `End`, offset equal to the input size, and length zero. Inputs exceeding UINT32_MAX bytes raise std::length_error.

Keep the result alive and in place while using its views or token span. Moving, assigning or destroying it invalidates outstanding borrows. Copying a result gives the copy its own source and token storage. Accessors disallow borrowing directly from temporary results.

The compatibility method `tokenize` returns an owning string per token, omits EOF, and throws std::runtime_error on malformed input.

## Diagnostics

By default, scan stops at the first error and returns the valid prefix plus an EOF marker at the physical end of the buffer. Inspect `result.diagnostics()` before consuming the stream. Pass `lexer::ErrorMode::Recover` as the second argument to continue after errors.

Each diagnostic has an ErrorKind, a static message, a zero-based byte offset and one-based line and byte column. CRLF counts as one line break. The excerpt shows up to 120 bytes on the affected line, with up to 60 bytes before the error. The caret preserves tabs. Display width can differ from byte count for multibyte text.

Recovery skips an invalid byte, a malformed numeric suffix, or the remainder of a damaged quoted literal through its closing delimiter or line boundary. An unterminated block comment consumes the rest of the file.

## Borrowed input and CPU selection

Use `scanner.scan_view(view, mode, backend)` for a readable byte range, including a file mapping. Keep the range alive and stable until the call returns. The result retains offsets and self-contained diagnostics. It holds no reference to the caller's memory. To read a token while the original bytes remain available, slice the same view with `view.substr(token.offset, token.length)`. The native paths operate directly on the view. Flex makes a mutable copy and re2c uses a temporary terminated string to supply its sentinel. The owning scan remains preferable when the caller needs to retain lexemes independently of the input.

Use `lexer::available(lexer::Backend::Sse2)` or the corresponding Avx2 query before requesting a specific path. Unsupported explicit requests raise std::invalid_argument. The CLI accepts `--backend sse2` and `--backend avx2`. Both automatic and SIMD selection use `lexer::automatic_backend()`, which returns the best supported path in AVX2, SSE2, scalar preference order.
