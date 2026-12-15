# Command line

After building the release preset, run these commands from the repository root.

```sh
build/release/lexer --help
build/release/lexer --version
echo 'if (x == 10) return x;' | build/release/lexer tokenize -
build/release/lexer tokenize input.txt --backend dfa --format json --recover
build/release/lexer compare input.txt
build/release/lexer benchmark
build/release/lexer demo
```

Tokenize accepts a filename or standard input (omitted path or `-`). Choose `auto` (default), `scalar`, `dfa`, `simd`, `sse2` or `avx2`. The default text format writes byte offsets, token types and quoted lexemes to stdout and diagnostics to stderr. Use `--recover` to collect multiple errors.

JSON output is a single object with tokens and diagnostics arrays. Byte strings map each byte to the same numbered Unicode code point. This preserves arbitrary input including embedded NUL. In Python, recover the original lexeme bytes with `token["lexeme"].encode("latin1")`.

Compare checks token types, offsets, lengths and diagnostics against scalar recovery mode. With no argument it uses a built-in sample. Pass `-` for stdin. Matching malformed streams count as agreement.

Exit codes are 0 for success, 1 for lexical errors during tokenization, 2 for argument or I/O failures and 3 for backend disagreement. Demo runs the original examples and timing loop. Benchmark runs just the owning-token timing loop.
