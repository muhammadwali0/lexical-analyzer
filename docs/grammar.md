# MiniLang lexical grammar

MiniLang scans bytes. Identifiers and numbers use ASCII character classes independent of the process locale.

```ebnf
digit      = '0' … '9' ;
letter     = 'a' … 'z' | 'A' … 'Z' | '_' ;
identifier = letter, {letter | digit} ;
digits     = digit, {digit} ;
decimal    = digits, ['.', digits], [('e' | 'E'), ['+' | '-'], digits] ;
hexadecimal = ('0x' | '0X'), hex_digit, {hex_digit} ;
binary      = ('0b' | '0B'), ('0' | '1'), {'0' | '1'} ;
```

Hex digits include decimal digits and A–F in either case. A numeric literal followed immediately by an identifier character or a digit outside its base is malformed. A decimal point requires at least one following digit. Signs outside exponents are separate operators.

Strings use double quotes. Characters use single quotes and contain exactly one byte or one escape. Both accept backslash followed by one of `n r t 0 \ ' "`. Raw CR and LF end an unterminated literal. Token text retains quotes and escapes.

Spaces, tabs, carriage returns, line feeds, vertical tabs and form feeds are skipped. A line comment starts with `//` and extends to CR, LF or EOF. A block comment starts with `/*` and ends at the first `*/`. Block comments cannot nest.

Identifiers become keywords only on a complete match. The default vocabulary is `if else while return`. Supplying a keyword list replaces that vocabulary.

Operators use longest match from the following set. Comment openers take precedence over division.

```text
<<= >>= == != <= >= ++ -- += -= *= /= %= && || << >> &= |= ^= ->
+ - * / % = ! < > & | ^ ~ \
```

Each of `(){}[];,` is a separate symbol. Any other unmatched byte is an error.
