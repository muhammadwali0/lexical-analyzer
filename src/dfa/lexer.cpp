#include "../core/match.hpp"
#include <array>

namespace lexer::detail {
namespace {
using Row = std::array<unsigned char, 256>;
enum State : unsigned char {
  Stop,
  Start,
  Word,
  Space,
  Number,
  Quote,
  Symbol,
  Line,
  Block,
  Star,
  Closed,
  FirstOperator
};
struct Machine {
  std::array<Row, 64> next{};
  unsigned char count = FirstOperator;
  consteval Machine() {
    for (int c = 0; c < 256; ++c) {
      if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')
        next[Start][c] = next[Word][c] = Word;
      if (c >= '0' && c <= '9') {
        next[Start][c] = Number;
        next[Word][c] = Word;
      }
      if (c != '\r' && c != '\n')
        next[Line][c] = Line;
      next[Block][c] = next[Star][c] = c == '*' ? Star : Block;
    }
    next[Star]['/'] = Closed;
    for (auto c : std::string_view(" \t\n\r\v\f"))
      next[Start][c] = next[Space][c] = Space;
    for (auto c : std::string_view("(){}[];,"))
      next[Start][c] = Symbol;
    next[Start]['"'] = next[Start]['\''] = Quote;
    for (auto c : std::string_view(R"(+-*/%=!<>&|^~\)"))
      next[Start][c] = count++;
    for (std::string_view op : {"<<=", ">>=", "==", "!=", "<=", ">=", "++",
                                "--",  "+=",  "-=", "*=", "/=", "%=", "&&",
                                "||",  "<<",  ">>", "&=", "|=", "^=", "->"}) {
      unsigned char state = Start;
      for (auto c : op) {
        auto &edge = next[state][c];
        if (!edge)
          edge = count++;
        state = edge;
      }
    }
    auto slash = next[Start]['/'];
    next[slash]['/'] = Line;
    next[slash]['*'] = Block;
  }
};
constexpr Machine machine;

// Merge two input bytes only if their transitions agree in every state.
struct Compact {
  Row column{};
  std::array<std::array<unsigned char, 32>, machine.count> edges{};
  consteval Compact() {
    unsigned used = 0;
    for (unsigned byte = 0; byte < 256; ++byte) {
      unsigned index = 0;
      for (; index < used; ++index) {
        unsigned state = 0;
        while (state < machine.count &&
               edges[state][index] == machine.next[state][byte])
          ++state;
        if (state == machine.count)
          break;
      }
      if (index == used) {
        ++used;
        for (unsigned state = 0; state < machine.count; ++state)
          edges[state][index] = machine.next[state][byte];
      }
      column[byte] = static_cast<unsigned char>(index);
    }
  }
};
#ifdef LEXER_COMPRESSED_DFA
constexpr Compact compact;
#endif

} // namespace
Match dfa(std::string_view input) {
  auto transition = [](unsigned char state, unsigned char byte) {
#ifdef LEXER_COMPRESSED_DFA
    return compact.edges[state][compact.column[byte]];
#else
    return machine.next[state][byte];
#endif
  };
  // All matchers receive non-empty suffixes. Terminal states need no lookahead.
  auto state = transition(Start, input.front());
  if (state == Stop)
    return {Action::Invalid, 1};
  if (state == Number)
    return {Action::Numeric, 1};
  if (state == Quote)
    return {Action::Quote, 1};
  if (state == Symbol)
    return {Action::Symbol, 1};
  std::size_t length = 1;
  for (unsigned char ch : input.substr(1)) {
    const auto target = transition(state, ch);
    if (target == Stop)
      break;
    state = target;
    ++length;
  }
  switch (state) {
  case Word:
    return {Action::Word, length};
  case Space:
  case Closed:
  case Line:
    return {Action::Skip, length};
  case Block:
  case Star:
    return {Action::OpenComment, length};
  default:
    return {Action::Operator, length};
  }
}
} // namespace lexer::detail
