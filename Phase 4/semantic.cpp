#include "semantic.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

bool is_kind(const Ast *n, const char *kind) {
    return n && strcmp(n->kind, kind) == 0;
}

const char *type_name(Type type) {
    const char *names[] = {"invalid", "int", "float", "char", "string", "bool"};
    return names[type];
}

Type declared_type(const Ast *n) {
    if (!n || !n->text) return BAD;
    for (int i = INTEGER; i <= BOOLEAN; ++i)
        if (strcmp(n->text, type_name(static_cast<Type>(i))) == 0)
            return static_cast<Type>(i);
    return BAD;
}

bool integer_value(const Ast *n, long &value) {
    if (is_kind(n, "NEGATE")) {
        if (!integer_value(n->a, value)) return false;
        value = -value;
        return true;
    }
    if (!is_kind(n, "INT")) return false;
    errno = 0;
    value = strtol(n->text, nullptr, 10);
    return errno != ERANGE;
}

long character_value(const Ast *n) {
    unsigned char c = static_cast<unsigned char>(n->text[1]);
    if (c != '\\') return c;
    c = static_cast<unsigned char>(n->text[2]);
    if (c == 'n') return '\n';
    if (c == 't') return '\t';
    return c;
}

class AstStorage {
    vector<Ast *> nodes;
public:
    Ast *make(const char *kind, char *text, int line, int column,
              Ast *a, Ast *b, Ast *c, Ast *d) {
        Ast *n = new Ast{};
        n->kind = kind;
        n->text = text;
        n->line = line;
        n->column = column;
        n->a = a;
        n->b = b;
        n->c = c;
        n->d = d;
        nodes.push_back(n);
        return n;
    }
    void clear() {
        for (Ast *n : nodes) {
            delete[] n->text;
            delete n;
        }
        nodes.clear();
    }
};

AstStorage ast_storage;

Ast *node(const char *kind, char *text, int line, int column,
          Ast *a, Ast *b, Ast *c, Ast *d) {
    return ast_storage.make(kind, text, line, column, a, b, c, d);
}

Ast *ast_token(const char *kind, const char *text, int line, int column) {
    char *copy = new char[strlen(text) + 1];
    strcpy(copy, text);
    return node(kind, copy, line, column, nullptr, nullptr, nullptr, nullptr);
}

Ast *ast_link(Ast *item, Ast *rest) {
    item->next = rest;
    return item;
}

Ast *attach_name(Ast *n, Ast *name, int line, int column) {
    Ast *target = is_kind(n, "ASSIGN") ? n->a : n;
    target->text = name->text;
    name->text = nullptr;
    target->line = line;
    target->column = column;
    return n;
}

void free_ast() { ast_storage.clear(); }

class SemanticChecker {
    struct Symbol {
        string name;
        Type type;
        long array_size;
        bool initialized;
        int depth;
    };
    struct CaseValue {
        bool character;
        long value;
    };
    Ast *program;
    vector<Symbol> symbols;
    int depth = 0;
    int errors = 0;
    Type return_type = BAD;

    void report(const Ast *n, const string &message) {
        cerr << "Line " << n->line << ", column " << n->column
             << ": semantic error: " << message << '\n';
        ++errors;
    }
    int lookup(const char *name) const {
        for (int i = static_cast<int>(symbols.size()) - 1; i >= 0; --i)
            if (symbols[i].name == name) return i;
        return -1;
    }
    void enter_scope() { ++depth; }
    void leave_scope() {
        while (!symbols.empty() && symbols.back().depth == depth) symbols.pop_back();
        --depth;
    }
    void declare(Ast *n, Type type, long size, bool initialized) {
        int old = lookup(n->text);
        if (old >= 0 && symbols[old].depth == depth) {
            report(n, "'" + string(n->text) + "' is already declared in this scope");
            return;
        }
        symbols.push_back({n->text, type, size, initialized, depth});
        n->type = type;
    }
    vector<int> initialization() const {
        vector<int> result;
        for (const Symbol &s : symbols) result.push_back(s.initialized);
        return result;
    }
    void restore(const vector<int> &state) {
        for (size_t i = 0; i < state.size(); ++i) symbols[i].initialized = state[i];
    }
    Ast *find_function(const char *name) const {
        for (Ast *fn = program->a; fn; fn = fn->next)
            if (strcmp(fn->text, name) == 0) return fn;
        return nullptr;
    }
    bool numeric(Type t) const { return t == INTEGER || t == FLOATING; }
    void require_type(Ast *n, Type wanted, const string &context) {
        if (!n || wanted == BAD) return;
        n->expected_type = wanted; // inherited attribute from declaration, call, or return
        if (n->type == INTEGER && wanted == FLOATING) n->promote = 1;
        else if (n->type != BAD && n->type != wanted)
            report(n, context + " expects " + type_name(wanted) + ", got " + type_name(n->type));
    }
    int variable(Ast *n, bool reading) {
        int index = lookup(n->text);
        if (n->a) {
            expression(n->a);
            require_type(n->a, INTEGER, "array index");
        }
        if (index < 0) {
            report(n, "undeclared variable '" + string(n->text) + "'");
            return -1;
        }
        Symbol &symbol = symbols[index];
        if ((n->a != nullptr) != (symbol.array_size > 0)) {
            report(n, symbol.array_size > 0 ?
                   "array '" + symbol.name + "' needs an index" :
                   "'" + symbol.name + "' is not an array");
            return -1;
        }
        if (n->a) {
            long position;
            if (integer_value(n->a, position)) {
                if (position < 0 || position >= symbol.array_size)
                    report(n->a, "array index " + to_string(position) +
                           " is out of bounds for '" + symbol.name + "'");
            } else n->check_bounds = 1;
            n->check_initialized = reading && !symbol.initialized;
        } else if (reading && !symbol.initialized)
            report(n, "'" + symbol.name + "' may be uninitialized");
        n->type = symbol.type;
        return index;
    }
    Type expression(Ast *n) {
        if (!n) return BAD;
        if (is_kind(n, "INT")) {
            long value;
            if (!integer_value(n, value)) report(n, "integer literal is out of range");
            return n->type = INTEGER;
        }
        if (is_kind(n, "FLOAT")) {
            errno = 0;
            strtod(n->text, nullptr);
            if (errno == ERANGE) report(n, "float literal is out of range");
            return n->type = FLOATING;
        }
        if (is_kind(n, "CHAR")) return n->type = CHARACTER;
        if (is_kind(n, "STRING")) return n->type = STRING;
        if (is_kind(n, "BOOL")) return n->type = BOOLEAN;
        if (is_kind(n, "VAR")) {
            variable(n, true);
            return n->type;
        }
        if (is_kind(n, "CALL")) {
            Ast *fn = find_function(n->text);
            Ast *param = fn ? fn->a : nullptr;
            bool extra = false;
            if (!fn) report(n, "undeclared function '" + string(n->text) + "'");
            for (Ast *arg = n->a; arg; arg = arg->next) {
                expression(arg);
                if (param) {
                    require_type(arg, declared_type(param->a), "function argument");
                    param = param->next;
                } else extra = true;
            }
            if (fn && (param || extra))
                report(n, "wrong argument count for '" + string(n->text) + "'");
            return n->type = fn ? declared_type(fn->c) : BAD;
        }
        Type left = expression(n->a);
        Type right = n->b ? expression(n->b) : BAD;
        if (is_kind(n, "NEGATE")) {
            if (left != BAD && !numeric(left)) report(n, "unary - requires a number");
            return n->type = numeric(left) ? left : BAD;
        }
        if (is_kind(n, "not") || is_kind(n, "and") || is_kind(n, "or")) {
            require_type(n->a, BOOLEAN, n->kind);
            if (n->b) require_type(n->b, BOOLEAN, n->kind);
            return n->type = BOOLEAN;
        }
        if (left == BAD || right == BAD) return n->type = BAD;
        bool equality = is_kind(n, "==") || is_kind(n, "!=");
        bool ordering = is_kind(n, "<") || is_kind(n, ">") ||
                        is_kind(n, "<=") || is_kind(n, ">=");
        if (equality && left == right) return n->type = BOOLEAN;
        if (!numeric(left) || !numeric(right) ||
            (is_kind(n, "%") && (left != INTEGER || right != INTEGER))) {
            report(n, "operator " + string(n->kind) + " cannot use " +
                   type_name(left) + " and " + type_name(right));
            return n->type = BAD;
        }
        Type common = left == FLOATING || right == FLOATING ? FLOATING : INTEGER;
        require_type(n->a, common, n->kind);
        require_type(n->b, common, n->kind);
        return n->type = equality || ordering ? BOOLEAN : common;
    }
    void condition(Ast *n) {
        expression(n);
        require_type(n, BOOLEAN, "condition");
    }
    bool block(Ast *n, bool new_scope) {
        if (new_scope) enter_scope();
        bool returns = false;
        for (Ast *item = n->a; item; item = item->next)
            if (statement(item)) returns = true;
        if (new_scope) leave_scope();
        return returns;
    }
    bool statement(Ast *n) {
        if (is_kind(n, "BLOCK")) return block(n, true);
        if (is_kind(n, "DECL") || is_kind(n, "ARRAY")) {
            Type type = declared_type(n->c);
            long size = 0, count = 0;
            if (is_kind(n, "ARRAY") && (!integer_value(n->b, size) || size <= 0)) {
                report(n, "array size must be a positive integer in range");
                size = 1;
            }
            for (Ast *init = n->a; init; init = init->next) {
                expression(init);
                require_type(init, type, "initializer");
                ++count;
            }
            if (n->a && size && count != size)
                report(n, "expected " + to_string(size) + " array initializers, got " + to_string(count));
            declare(n, type, size, n->a != nullptr);
        } else if (is_kind(n, "ASSIGN") || is_kind(n, "READ")) {
            int index = variable(n->a, false);
            if (n->b) {
                expression(n->b);
                require_type(n->b, n->a->type, "assignment");
            }
            if (index >= 0 && symbols[index].array_size == 0)
                symbols[index].initialized = true;
        } else if (is_kind(n, "PRINT")) {
            expression(n->a);
        } else if (is_kind(n, "CALL")) {
            expression(n);
        } else if (is_kind(n, "RETURN")) {
            expression(n->a);
            if (return_type == BAD) report(n, "return is not allowed in main");
            else require_type(n->a, return_type, "return");
            return true;
        } else if (is_kind(n, "IF")) {
            condition(n->a);
            vector<int> before = initialization();
            bool yes = block(n->b, true);
            vector<int> yes_state = initialization();
            restore(before);
            bool no = n->c && block(n->c, true);
            vector<int> no_state = initialization();
            restore(before);
            if (n->c)
                for (size_t i = 0; i < before.size(); ++i)
                    symbols[i].initialized = yes_state[i] && no_state[i];
            return yes && no;
        } else if (is_kind(n, "WHILE") || is_kind(n, "FOR")) {
            bool for_loop = is_kind(n, "FOR");
            if (for_loop) { enter_scope(); statement(n->a); }
            condition(for_loop ? n->b : n->a);
            vector<int> before = initialization();
            block(for_loop ? n->d : n->b, true);
            if (for_loop) statement(n->c);
            restore(before);
            if (for_loop) leave_scope();
        } else if (is_kind(n, "DO")) {
            bool returns = block(n->a, true);
            condition(n->b);
            return returns;
        } else if (is_kind(n, "SWITCH")) {
            Type selector = expression(n->a);
            if (selector != BAD && selector != INTEGER && selector != CHARACTER)
                report(n->a, "switch selector must be int or char");
            vector<CaseValue> labels;
            vector<int> before = initialization();
            vector<vector<int>> continuing;
            bool all_return = true;
            for (Ast *arm = n->b; arm; arm = arm->next) {
                bool character = is_kind(arm->a, "CHAR");
                expression(arm->a);
                require_type(arm->a, selector, "case label");
                long value = 0;
                bool valid = character || integer_value(arm->a, value);
                if (character) value = character_value(arm->a);
                if (valid) {
                    for (const CaseValue &old : labels)
                        if (old.character == character && old.value == value) {
                            report(arm->a, "duplicate case label");
                            break;
                        }
                    labels.push_back({character, value});
                }
                bool returns = block(arm->b, true);
                if (!returns) { all_return = false; continuing.push_back(initialization()); }
                restore(before);
            }
            bool default_returns = block(n->c, true);
            if (!default_returns) { all_return = false; continuing.push_back(initialization()); }
            restore(before);
            if (!continuing.empty())
                for (size_t i = 0; i < before.size(); ++i) {
                    bool initialized = true;
                    for (const vector<int> &branch : continuing)
                        initialized = initialized && branch[i];
                    symbols[i].initialized = initialized;
                }
            return all_return;
        }
        return false;
    }
public:
    explicit SemanticChecker(Ast *root) : program(root) {}
    bool check() {
        for (Ast *fn = program->a; fn; fn = fn->next) {
            if (find_function(fn->text) != fn)
                report(fn, "duplicate function '" + string(fn->text) + "'");
            enter_scope();
            return_type = declared_type(fn->c);
            fn->type = return_type;
            for (Ast *param = fn->a; param; param = param->next)
                declare(param, declared_type(param->a), 0, true);
            if (!block(fn->b, false))
                report(fn, "function '" + string(fn->text) + "' may exit without returning a value");
            leave_scope();
        }
        return_type = BAD;
        block(program->b, true);
        return errors == 0;
    }
};

int check_program(Ast *program) { return SemanticChecker(program).check(); }

class DagBuilder {
    struct Value {
        unsigned id;
        string kind;
        string text;
        unsigned left, right;
        Type type;
    };
    vector<Value> graph;
    unsigned next_id = 0;

    bool contains_call(const Ast *n) const {
        return n && (is_kind(n, "CALL") || contains_call(n->a) || contains_call(n->b));
    }
    bool is_expression(const Ast *n) const {
        return n->type != BAD && !is_kind(n, "FUNCTION") &&
               !is_kind(n, "PARAM") && !is_kind(n, "DECL") && !is_kind(n, "ARRAY");
    }
    unsigned number(Ast *n, bool share) {
        if (!n) return 0;
        unsigned left = number(n->a, share);
        unsigned right = number(n->b, share);
        if (is_kind(n, "VAR") && n->a) share = false; // indexed reads may change
        string text = n->text ? n->text : "";
        if (share)
            for (const Value &v : graph)
                if (v.kind == n->kind && v.text == text && v.left == left &&
                    v.right == right && v.type == n->type)
                    return n->value_id = v.id;
        unsigned id = ++next_id;
        graph.push_back({id, n->kind, text, left, right, n->type});
        return n->value_id = id;
    }
    void visit(Ast *list) {
        for (Ast *n = list; n; n = n->next) {
            if (is_expression(n) && !contains_call(n)) {
                graph.clear();
                number(n, true);
                if (graph.size() > 1) {
                    cout << "DAG for expression at line " << n->line << ":\n";
                    for (const Value &v : graph) {
                        cout << "  #" << v.id << " = " << v.kind;
                        if (!v.text.empty()) cout << ' ' << v.text;
                        if (v.left) cout << " (#" << v.left;
                        if (v.right) cout << ", #" << v.right;
                        if (v.left) cout << ')';
                        cout << " : " << type_name(v.type) << '\n';
                    }
                }
            } else {
                visit(n->a); visit(n->b); visit(n->c); visit(n->d);
            }
        }
    }
public:
    void build(Ast *root) { visit(root); }
};

void build_dags(Ast *nodes) { DagBuilder().build(nodes); }

void print_ast(const Ast *nodes, int depth) {
    for (const Ast *n = nodes; n; n = n->next) {
        cout << string(depth * 2, ' ') << n->kind;
        if (n->text) cout << ' ' << n->text;
        if (n->type != BAD) cout << " : " << type_name(n->type);
        if (n->expected_type != BAD) cout << " [expected " << type_name(n->expected_type) << ']';
        if (n->promote) cout << " [int -> float]";
        if (n->check_bounds) cout << " [runtime bounds check]";
        if (n->check_initialized) cout << " [runtime initialization check]";
        if (n->value_id) cout << " [DAG #" << n->value_id << ']';
        cout << '\n';
        print_ast(n->a, depth + 1);
        print_ast(n->b, depth + 1);
        print_ast(n->c, depth + 1);
        print_ast(n->d, depth + 1);
    }
}
