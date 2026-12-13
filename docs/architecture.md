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
