%{
#include <stdio.h>
#include <stdlib.h>

#include "semantic.h"
#include "tac.h"
#include "llvm_ir.h"

static Ast *root;

int yylex(void);
void yyerror(const char *message);
extern FILE *yyin;

/* Bison actions supply their source location explicitly. */
#define AT(kind, loc, a, b) node(kind, NULL, (loc).first_line, (loc).first_column, a, b, NULL, NULL)
#define NAMED(kind, name, loc, a, b) attach_name(AT(kind, loc, a, b), name, (loc).first_line, (loc).first_column)
%}

%define parse.error detailed
%define parse.lac full
%token MAIN "main" DEF "def" RETURN "return" IF "if" ELSE "else"
%token SWITCH "switch" CASE "case" DEFAULT "default"
%token FOR "for" WHILE "while" DO "do" READ "read" PRINT "print"
%token AND "and" OR "or" NOT "not" ARROW "->"
%token EQ "==" NE "!=" LE "<=" GE ">="
%locations
%code requires { struct Ast; }
%union {
    struct Ast *node;
    const char *operator_name;
}
%token <node> TYPE "type" ID "identifier"
%token <node> INT_LITERAL "integer literal" FLOAT_LITERAL "float literal"
%token <node> CHAR_LITERAL "character literal" STRING_LITERAL "string literal" BOOL_LITERAL "Boolean literal"
%type <operator_name> comparison_op
%type <node> functions
%type <node> function
%type <node> params
%type <node> more_params
%type <node> block
%type <node> statements
%type <node> statement
%type <node> id_statement
%type <node> declaration
%type <node> declaration_tail
%type <node> array_init
%type <node> assignment
%type <node> lvalue
%type <node> index
%type <node> if_statement
%type <node> else_opt
%type <node> switch_statement
%type <node> case_clause
%type <node> case_label
%type <node> more_cases
%type <node> for_statement
%type <node> for_init
%type <node> while_statement
%type <node> do_while_statement
%type <node> args
%type <node> more_args
%type <node> expr
%type <node> and_expr
%type <node> not_expr
%type <node> comparison
%type <node> sum
%type <node> product
%type <node> unary
%type <node> primary
%type <node> primary_tail
%type <node> literal
%start program

%%
program: functions MAIN block { root = AT("PROGRAM", @$, $1, $3); };
functions: %empty { $$ = NULL; } | function functions { $$ = ast_link($1, $2); };
function: DEF ID '(' params ')' ARROW TYPE block
    { $$ = NAMED("FUNCTION", $2, @2, $4, $8); $$->c = $7; };
params: %empty { $$ = NULL; }
    | TYPE ID more_params { $$ = ast_link(NAMED("PARAM", $2, @2, $1, NULL), $3); };
more_params: %empty { $$ = NULL; }
    | ',' TYPE ID more_params { $$ = ast_link(NAMED("PARAM", $3, @3, $2, NULL), $4); };
block: '{' statements '}' { $$ = AT("BLOCK", @$, $2, NULL); };
statements: %empty { $$ = NULL; } | statement statements { $$ = ast_link($1, $2); };
statement:
    declaration ';' { $$ = $1; } | ID id_statement { $$ = attach_name($2, $1, @1.first_line, @1.first_column); }
    | if_statement { $$ = $1; } | switch_statement { $$ = $1; }
    | for_statement { $$ = $1; } | while_statement { $$ = $1; }
    | do_while_statement { $$ = $1; }
    | RETURN expr ';' { $$ = AT("RETURN", @$, $2, NULL); }
    | READ '(' lvalue ')' ';' { $$ = AT("READ", @$, $3, NULL); }
    | PRINT '(' expr ')' ';' { $$ = AT("PRINT", @$, $3, NULL); }
    | block { $$ = $1; };
id_statement:
    '(' args ')' ';' { $$ = AT("CALL", @$, $2, NULL); }
    | index '=' expr ';' { $$ = AT("ASSIGN", @$, AT("VAR", @$, $1, NULL), $3); };
declaration: TYPE ID declaration_tail
    { $$ = attach_name($3, $2, @2.first_line, @2.first_column); $$->c = $1; };
declaration_tail:
    %empty { $$ = AT("DECL", @$, NULL, NULL); }
    | '=' expr { $$ = AT("DECL", @$, $2, NULL); }
    | '[' INT_LITERAL ']' array_init { $$ = AT("ARRAY", @$, $4, $2); };
array_init: %empty { $$ = NULL; } | '=' '[' expr more_args ']' { $$ = ast_link($3, $4); };
assignment: lvalue '=' expr { $$ = AT("ASSIGN", @$, $1, $3); };
lvalue: ID index { $$ = NAMED("VAR", $1, @1, $2, NULL); };
index: %empty { $$ = NULL; } | '[' expr ']' { $$ = $2; };
if_statement: IF '(' expr ')' block else_opt { $$ = AT("IF", @$, $3, $5); $$->c = $6; };
else_opt: %empty { $$ = NULL; } | ELSE block { $$ = $2; };
switch_statement:
    SWITCH '(' expr ')' '{' case_clause more_cases DEFAULT ':' block '}'
    { $$ = AT("SWITCH", @$, $3, ast_link($6, $7)); $$->c = $10; };
case_clause: CASE case_label ':' block { $$ = AT("CASE", @$, $2, $4); };
case_label: INT_LITERAL { $$ = $1; } | '-' INT_LITERAL { $$ = AT("NEGATE", @$, $2, NULL); }
    | CHAR_LITERAL { $$ = $1; };
more_cases: %empty { $$ = NULL; } | case_clause more_cases { $$ = ast_link($1, $2); };
for_statement: FOR '(' for_init ';' expr ';' assignment ')' block
    { $$ = AT("FOR", @$, $3, $5); $$->c = $7; $$->d = $9; };
for_init: declaration { $$ = $1; } | assignment { $$ = $1; };
while_statement: WHILE '(' expr ')' block { $$ = AT("WHILE", @$, $3, $5); };
do_while_statement: DO block WHILE '(' expr ')' ';' { $$ = AT("DO", @$, $2, $5); };
args: %empty { $$ = NULL; } | expr more_args { $$ = ast_link($1, $2); };
more_args: %empty { $$ = NULL; } | ',' expr more_args { $$ = ast_link($2, $3); };
expr: and_expr { $$ = $1; } | expr OR and_expr { $$ = AT("or", @$, $1, $3); };
and_expr: not_expr { $$ = $1; } | and_expr AND not_expr { $$ = AT("and", @$, $1, $3); };
not_expr: comparison { $$ = $1; } | NOT not_expr { $$ = AT("not", @$, $2, NULL); };
comparison: sum { $$ = $1; } | sum comparison_op sum { $$ = AT($2, @$, $1, $3); };
comparison_op:
    EQ { $$ = "=="; } | NE { $$ = "!="; } | LE { $$ = "<="; } | GE { $$ = ">="; }
    | '<' { $$ = "<"; } | '>' { $$ = ">"; };
sum: product { $$ = $1; } | sum '+' product { $$ = AT("+", @$, $1, $3); }
    | sum '-' product { $$ = AT("-", @$, $1, $3); };
product: unary { $$ = $1; } | product '*' unary { $$ = AT("*", @$, $1, $3); }
    | product '/' unary { $$ = AT("/", @$, $1, $3); }
    | product '%' unary { $$ = AT("%", @$, $1, $3); };
unary: primary { $$ = $1; } | '-' unary { $$ = AT("NEGATE", @$, $2, NULL); };
primary: literal { $$ = $1; } | '(' expr ')' { $$ = $2; }
    | ID primary_tail { $$ = attach_name($2, $1, @1.first_line, @1.first_column); };
primary_tail: %empty { $$ = AT("VAR", @$, NULL, NULL); }
    | '(' args ')' { $$ = AT("CALL", @$, $2, NULL); }
    | '[' expr ']' { $$ = AT("VAR", @$, $2, NULL); };
literal: INT_LITERAL { $$ = $1; } | FLOAT_LITERAL { $$ = $1; }
    | CHAR_LITERAL { $$ = $1; } | STRING_LITERAL { $$ = $1; } | BOOL_LITERAL { $$ = $1; };
%%

void yyerror(const char *message)
{
    fprintf(stderr, "Line %d, column %d: %s\n",
            yylloc.first_line, yylloc.first_column, message);
}

int main(int argc, char *argv[])
{
    FILE *source = NULL;
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [source-file]\n", argv[0]);
        return 1;
    }
    if (argc == 2) {
        source = fopen(argv[1], "r");
        if (!source) {
            perror(argv[1]);
            return 1;
        }
        yyin = source;
    }
    int result = yyparse();
    if (source) fclose(source);
    if (result == 0) {
        puts("Syntax OK");
        if (check_program(root)) {
            puts("Semantic OK");
            build_dags(root);
            print_ast(root, 0);
            if (!generate_llvm_ir(generate_tac(root), "build/interlace.ll")) result = 1;
        } else {
            result = 1;
        }
    }
    free_ast();
    return result;
}
