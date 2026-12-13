# Changelog

## 0.2.0 — Unreleased

- Split the original demonstration into an installable library and CLI. Run the original examples with `lexer demo`.
- Added comments, quoted literals, escapes, configurable keywords, additional number bases, scientific notation and longest-match operators.
- Added source-owning token streams, explicit EOF, structured diagnostics and recovery. The owning compatibility API omits EOF and throws on errors.
- Added table-driven and runtime-dispatched vector scanning, optional Flex and re2c comparisons, property tests and fuzzing.
- Added seeded measurements, a preliminary comparative study, and automated Linux checks and release packaging.
