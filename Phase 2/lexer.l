%{
#include <stdio.h>
#include <stdlib.h> 
 

#ifdef PARSER_MODE
#include "parser.tab.h"
#include "semantic.h"
#define EMIT(label, token) return (token)
#define LEX_ERROR YYerror
#define TEXT_TOKEN(label, token, kind) \
    do { yylval.node = ast_token(kind, yytext, yylineno, token_column); return token; } while (0)
#define SET_LOCATION() \
    do { yylloc.first_line = yylloc.last_line = yylineno; \
         yylloc.first_column = yylloc.last_column = token_column; } while (0)
#else
#define EMIT(label, token) printf(label "(%s)\n", yytext)
#define LEX_ERROR 1
#define TEXT_TOKEN(label, token, kind) EMIT(label, token)
#define SET_LOCATION() ((void)0)
#endif

static int next_column = 1;
int token_column = 1;

#define YY_USER_ACTION                                    \
    do {                                                  \
        token_column = next_column;                       \
        SET_LOCATION();                                   \
        for (int i = 0; i < yyleng; i++) {                 \
            if (yytext[i] == '\n')                         \
                next_column = 1;                          \
            else                                          \
                next_column++;                            \
        }                                                 \
    } while (0);

%}

%option noyywrap yylineno

%%

int|float|char|string|bool    { TEXT_TOKEN("TYPE", TYPE, "TYPE"); }
[ \t\r\n]+                   { /* Skip whitespaces */ }

"main"                       { EMIT("KEYWORD", MAIN); }

"def"               { EMIT("KEYWORD", DEF); }
"return"            { EMIT("KEYWORD", RETURN); }
"if"                { EMIT("KEYWORD", IF); }
"else"              { EMIT("KEYWORD", ELSE); }
"switch"            { EMIT("KEYWORD", SWITCH); }
"case"              { EMIT("KEYWORD", CASE); }
"default"           { EMIT("KEYWORD", DEFAULT); }
"for"               { EMIT("KEYWORD", FOR); }
"while"             { EMIT("KEYWORD", WHILE); }
"do"                { EMIT("KEYWORD", DO); }
"read"              { EMIT("KEYWORD", READ); }
"print"             { EMIT("KEYWORD", PRINT); }

"and"               { EMIT("LOGICAL_OP", AND); }
"or"                { EMIT("LOGICAL_OP", OR); }
"not"               { EMIT("LOGICAL_OP", NOT); }

true|false { TEXT_TOKEN("BOOL_LITERAL", BOOL_LITERAL, "BOOL"); }

[A-Za-z_][A-Za-z0-9_]*        { TEXT_TOKEN("ID", ID, "ID"); }

[0-9]+[.][0-9]+    { TEXT_TOKEN("FLOAT_LITERAL", FLOAT_LITERAL, "FLOAT"); }
[0-9]+             { TEXT_TOKEN("INT_LITERAL", INT_LITERAL, "INT"); }

"->"                       { EMIT("ARROW", ARROW); }
"=="                 { EMIT("REL_OP", EQ); }
"!="                 { EMIT("REL_OP", NE); }
"<="                 { EMIT("REL_OP", LE); }
">="                 { EMIT("REL_OP", GE); }
"<"|">"              { EMIT("REL_OP", yytext[0]); }
"="                        { EMIT("ASSIGN", yytext[0]); }
"*"                        { EMIT("ARITH_OP", '*'); }
[+/%-]                     { EMIT("ARITH_OP", yytext[0]); }
"{"|"}"                    { EMIT("DELIMITER", yytext[0]); }
"("|")"|"["|"]"     { EMIT("DELIMITER", yytext[0]); }
","|";"|":"                 { EMIT("SEPARATOR", yytext[0]); }

\"([^\"\\\r\n]|\\[\\\"'nt])*\"    { TEXT_TOKEN("STRING_LITERAL", STRING_LITERAL, "STRING"); }
\'([^\'\\\r\n]|\\[\\\"'nt])\'      { TEXT_TOKEN("CHAR_LITERAL", CHAR_LITERAL, "CHAR"); }

"#"[^\r\n]*    { /* Skip line comment. */ }

\"    {
    fprintf(stderr, "Line %d, column %d: invalid or unterminated string literal\n",
            yylineno, token_column);
    return LEX_ERROR;
}

\'    {
    fprintf(stderr, "Line %d, column %d: invalid or unterminated character literal\n",
            yylineno, token_column);
    return LEX_ERROR;
}

.    { fprintf(stderr, "Line %d, column %d: unexpected character '%s'\n",
        yylineno, token_column, yytext);
        return LEX_ERROR; }

<<EOF>>    { token_column = next_column; SET_LOCATION(); return 0; }

%%

#ifndef PARSER_MODE
int main(int argc, char *argv[])
{
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [source-file]\n", argv[0]);
        return 1;
    }

    if (argc == 2) {
        yyin = fopen(argv[1], "r");
        if (yyin == NULL) {
            perror(argv[1]);
            return 1;
        }
    }

    int result = yylex();

    if (argc == 2) {
        fclose(yyin);
    }

    return result;
}
#endif
