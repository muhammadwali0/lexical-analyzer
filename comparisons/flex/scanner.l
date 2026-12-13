%option reentrant noyywrap nodefault noinput nounput 8bit prefix="mini"
%{
#include "match.hpp"
#include <limits>
#include <stdexcept>
using lexer::detail::Action;
#define ACCEPT(kind) return static_cast<int>(Action::kind)
%}
%%
[ \t\r\n\v\f]+ ACCEPT(Skip);
"//"[^\r\n]* ACCEPT(Skip);
"/*"([^*]|\*+[^*/])*\*+"/" ACCEPT(Skip);
"/*" ACCEPT(OpenComment);
[a-zA-Z_][a-zA-Z0-9_]* ACCEPT(Word);
[0-9] ACCEPT(Numeric);
[\"'] ACCEPT(Quote);
[(){};,]|"["|"]" ACCEPT(Symbol);
"<<="|">>="|"=="|"!="|"<="|">="|"++"|"--"|"+="|"-="|"*="|"/="|"%="|"&&"|"||"|"<<"|">>"|"&="|"|="|"^="|"->"|[-+*/%=!<>&|^~\\] ACCEPT(Operator);
. ACCEPT(Invalid);
%%
namespace lexer::detail {
FlexScanner::FlexScanner(std::string_view source) {
 if(source.size()>std::numeric_limits<int>::max()-2)
   throw std::length_error("Flex input exceeds INT_MAX - 2 bytes");
 if(yylex_init(&scanner)) throw std::bad_alloc();
 yy_scan_bytes(source.data(),static_cast<int>(source.size()),scanner);
}
FlexScanner::~FlexScanner(){ yylex_destroy(scanner); }
Match FlexScanner::next(std::size_t offset){
 // Shared validators may advance past the opening quote or digit.
 auto* yyg=static_cast<yyguts_t*>(scanner);
 *yyg->yy_c_buf_p=yyg->yy_hold_char;
 yyg->yy_c_buf_p=YY_CURRENT_BUFFER->yy_ch_buf+offset;
 yyg->yy_hold_char=*yyg->yy_c_buf_p;
 auto action=static_cast<Action>(yylex(scanner));
 return {action,static_cast<std::size_t>(yyget_leng(scanner))};
}
}
