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
