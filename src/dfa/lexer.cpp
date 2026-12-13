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
} // namespace
Match dfa(std::string_view input) {
  unsigned char state = Start;
  std::size_t length = 0;
  for (unsigned char ch : input) {
    const auto target = machine.next[state][ch];
    if (target == Stop)
      break;
    state = target;
    ++length;
  }
  switch (state) {
  case Start:
    return {Action::Invalid, 1};
  case Word:
    return {Action::Word, length};
  case Space:
  case Closed:
  case Line:
    return {Action::Skip, length};
  case Block:
  case Star:
    return {Action::OpenComment, length};
  case Number:
    return {Action::Numeric, length};
  case Quote:
    return {Action::Quote, length};
  case Symbol:
    return {Action::Symbol, length};
  default:
    return {Action::Operator, length};
  }
}
} // namespace lexer::detail
