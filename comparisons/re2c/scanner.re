#include "match.hpp"
namespace lexer::detail {
Match re2cMatch(std::string_view source){
 const char* YYCURSOR=source.data();
 const char* YYLIMIT=YYCURSOR+source.size();
 const char* YYMARKER;
 auto accept=[&](Action action){
   return Match{action,static_cast<std::size_t>(YYCURSOR-source.data())};
 };
 // The source string supplies one readable NUL at YYLIMIT.
 /*!re2c
 re2c:define:YYCTYPE = "unsigned char";
 re2c:yyfill:enable = 0;
 re2c:eof = 0;
 [ \t\r\n\v\f]+ { return accept(Action::Skip); }
 "//" [^\r\n]* { return accept(Action::Skip); }
 "/*" ([^*] | "*"+ [^*/])* "*"+ "/" { return accept(Action::Skip); }
 "/*" { return accept(Action::OpenComment); }
 [a-zA-Z_][a-zA-Z0-9_]* { return accept(Action::Word); }
 [0-9] { return accept(Action::Numeric); }
 ["'] { return accept(Action::Quote); }
 [(){};,] | "[" | "]" { return accept(Action::Symbol); }
 "<<="|">>="|"=="|"!="|"<="|">="|"++"|"--"|"+="|"-="|"*="|"/="|"%="|"&&"|"||"|"<<"|">>"|"&="|"|="|"^="|"->"|[-+*/%=!<>&|^~\\] { return accept(Action::Operator); }
 * { return accept(Action::Invalid); }
 $ { return accept(Action::Skip); }
 */
}
}
