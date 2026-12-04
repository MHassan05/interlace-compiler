#ifndef SEMANTIC_H
#define SEMANTIC_H

enum Type { BAD, INTEGER, FLOATING, CHARACTER, STRING, BOOLEAN };

struct Ast {
    const char *kind;
    char *text;
    int line, column;
    Type type;
    Type expected_type;
    int promote;
    int check_bounds, check_initialized;
    unsigned value_id;
    Ast *a, *b, *c, *d, *next;
};

Ast *node(const char *kind, char *text, int line, int column,
          Ast *a, Ast *b, Ast *c, Ast *d);
Ast *ast_token(const char *kind, const char *text, int line, int column);
Ast *ast_link(Ast *item, Ast *rest);
Ast *attach_name(Ast *n, Ast *name, int line, int column);
void free_ast(void);
int check_program(Ast *program);
void build_dags(Ast *nodes);
void print_ast(const Ast *nodes, int depth);

#endif
