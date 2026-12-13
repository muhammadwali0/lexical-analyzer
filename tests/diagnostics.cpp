#include "lexer/lexer.hpp"
using namespace lexer;
int main() {
  LexicalAnalyzer scanner;
  std::string input = "ok\r\n\t@ 0b102; \"bad\\q\" return\r/*";
  auto stopped = scanner.scan(input);
  auto recovered = scanner.scan(input, ErrorMode::Recover);
  auto errors = recovered.diagnostics();
  if (stopped.diagnostics().size() != 1 || stopped.tokens().size() != 2 ||
      errors.size() != 4 || errors.front() != stopped.diagnostics().front())
    return 1;
  if (errors[0].offset != 5 || errors[0].line != 2 || errors[0].column != 2 ||
      errors[0].caret != "\t^" ||
      errors[0].excerpt != "\t@ 0b102; \"bad\\q\" return")
    return 2;
  if (errors[0].kind != ErrorKind::InvalidByte ||
      errors[1].kind != ErrorKind::Number ||
      errors[2].kind != ErrorKind::Escape ||
      errors[3].kind != ErrorKind::Comment || errors[3].line != 3)
    return 3;
  if (recovered.tokens().size() != 4 || recovered.lexeme(1) != ";" ||
      recovered.lexeme(2) != "return")
    return 4;
  auto eof = scanner.scan("1e+");
  if (eof.diagnostics().size() != 1 || eof.diagnostics()[0].caret != "   ^")
    return 5;
}
