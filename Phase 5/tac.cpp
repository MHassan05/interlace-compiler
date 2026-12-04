#include "tac.h"
#include <iostream>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

class TacGenerator {
    struct Binding {
        string name;
        string alias;
        string size;
        int depth;
    };
    vector<Binding> bindings;
    vector<string> instructions;
    int depth = 0;
    int next_variable = 0;
    int next_temp = 0;
    int next_label = 0;

    bool is(const Ast *n, const char *kind) const {
        return n && string(n->kind) == kind;
    }
    string temp() { return "t" + to_string(++next_temp); }
    string label() { return "L" + to_string(++next_label); }
    void emit(const string &line) { instructions.push_back(line); }
    void enter_scope() { ++depth; }
    void leave_scope() {
        while (!bindings.empty() && bindings.back().depth == depth) bindings.pop_back();
        --depth;
    }
    string declare(const Ast *n, const string &size = "") {
        string alias = string(n->text) + "_" + to_string(++next_variable);
        bindings.push_back({n->text, alias, size, depth});
        return alias;
    }
    const Binding *find(const char *name) const {
        for (int i = static_cast<int>(bindings.size()) - 1; i >= 0; --i)
            if (bindings[i].name == name) return &bindings[i];
        return nullptr;
    }
    string name_of(const char *name) const {
        const Binding *binding = find(name);
        return binding ? binding->alias : name;
    }
    string promote(const Ast *n, const string &value) {
        if (!n->promote) return value;
        string result = temp();
        emit(result + " = int_to_float " + value);
        return result;
    }
    string array_place(const Ast *n) {
        string alias = name_of(n->text);
        string index = expression(n->a);
        const Binding *binding = find(n->text);
        if (n->check_bounds && binding)
            emit("bounds_check " + index + ", " + binding->size);
        if (n->check_initialized)
            emit("init_check " + alias + "[" + index + "]");
        return alias + "[" + index + "]";
    }
    void condition(const Ast *n, const string &yes, const string &no) {
        if (is(n, "not")) { condition(n->a, no, yes); return; }
        if (is(n, "and")) {
            string next = label();
            condition(n->a, next, no);
            emit(next + ":");
            condition(n->b, yes, no);
            return;
        }
        if (is(n, "or")) {
            string next = label();
            condition(n->a, yes, next);
            emit(next + ":");
            condition(n->b, yes, no);
            return;
        }
        string value = expression(n);
        emit("if " + value + " goto " + yes);
        emit("goto " + no);
    }
    string boolean_value(const Ast *n) {
        string result = temp();
        string yes = label(), no = label(), end = label();
        condition(n, yes, no);
        emit(yes + ":");
        emit(result + " = true");
        emit("goto " + end);
        emit(no + ":");
        emit(result + " = false");
        emit(end + ":");
        return result;
    }
    string expression(const Ast *n) {
        if (is(n, "INT") || is(n, "FLOAT") || is(n, "CHAR") ||
            is(n, "STRING") || is(n, "BOOL"))
            return promote(n, n->text);
        if (is(n, "VAR")) {
            if (!n->a) return promote(n, name_of(n->text));
            string result = temp();
            emit(result + " = " + array_place(n));
            return promote(n, result);
        }
        if (is(n, "CALL")) {
            vector<string> args;
            for (const Ast *arg = n->a; arg; arg = arg->next)
                args.push_back(expression(arg));
            for (const string &arg : args) emit("param " + arg);
            string result = temp();
            emit(result + " = call " + string(n->text) + ", " + to_string(args.size()));
            return promote(n, result);
        }
        if (is(n, "and") || is(n, "or") || is(n, "not"))
            return boolean_value(n);
        if (is(n, "NEGATE")) {
            string value = expression(n->a);
            string result = temp();
            emit(result + " = -" + value);
            return promote(n, result);
        }
        string left = expression(n->a);
        string right = expression(n->b);
        string result = temp();
        emit(result + " = " + left + " " + n->kind + " " + right);
        return promote(n, result);
    }
    void block(const Ast *n, bool new_scope = true) {
        if (new_scope) enter_scope();
        for (const Ast *item = n->a; item; item = item->next) statement(item);
        if (new_scope) leave_scope();
    }
    void statement(const Ast *n) {
        if (is(n, "BLOCK")) { block(n); return; }
        if (is(n, "DECL") || is(n, "ARRAY")) {
            string size = is(n, "ARRAY") ? n->b->text : "";
            string alias = declare(n, size);
            string type = n->c->text;
            emit("declare " + type + " " + alias + (size.empty() ? "" : "[" + size + "]"));
            int index = 0;
            for (const Ast *init = n->a; init; init = init->next) {
                string value = expression(init);
                emit(size.empty() ? alias + " = " + value :
                     alias + "[" + to_string(index++) + "] = " + value);
            }
            return;
        }
        if (is(n, "ASSIGN")) {
            string place = n->a->a ? array_place(n->a) : name_of(n->a->text);
            string value = expression(n->b);
            emit(place + " = " + value);
            return;
        }
        if (is(n, "READ")) {
            if (!n->a->a) emit("read " + string(n->a->type == INTEGER ? "int" : n->a->type == FLOATING ? "float" : n->a->type == CHARACTER ? "char" : n->a->type == BOOLEAN ? "bool" : "string") + " " + name_of(n->a->text));
            else {
                string place = array_place(n->a);
                string value = temp();
                emit("read " + string(n->a->type == INTEGER ? "int" : n->a->type == FLOATING ? "float" : n->a->type == CHARACTER ? "char" : n->a->type == BOOLEAN ? "bool" : "string") + " " + value);
                emit(place + " = " + value);
            }
            return;
        }
        if (is(n, "PRINT")) {
            string type = n->a->type == INTEGER ? "int" : n->a->type == FLOATING ? "float" :
                          n->a->type == CHARACTER ? "char" : n->a->type == BOOLEAN ? "bool" : "string";
            emit("print " + type + " " + expression(n->a));
            return;
        }
        if (is(n, "CALL")) { expression(n); return; }
        if (is(n, "RETURN")) { emit("return " + expression(n->a)); return; }
        if (is(n, "IF")) {
            string yes = label(), no = label(), end = n->c ? label() : no;
            condition(n->a, yes, no);
            emit(yes + ":");
            block(n->b);
            if (n->c) emit("goto " + end);
            emit(no + ":");
            if (n->c) { block(n->c); emit(end + ":"); }
            return;
        }
        if (is(n, "WHILE")) {
            string test = label(), body = label(), end = label();
            emit(test + ":");
            condition(n->a, body, end);
            emit(body + ":");
            block(n->b);
            emit("goto " + test);
            emit(end + ":");
            return;
        }
        if (is(n, "DO")) {
            string body = label(), end = label();
            emit(body + ":");
            block(n->a);
            condition(n->b, body, end);
            emit(end + ":");
            return;
        }
        if (is(n, "FOR")) {
            enter_scope();
            statement(n->a);
            string test = label(), body = label(), end = label();
            emit(test + ":");
            condition(n->b, body, end);
            emit(body + ":");
            block(n->d);
            statement(n->c);
            emit("goto " + test);
            emit(end + ":");
            leave_scope();
            return;
        }
        if (is(n, "SWITCH")) {
            string selector = expression(n->a);
            string end = label(), fallback = label();
            vector<string> cases;
            for (const Ast *arm = n->b; arm; arm = arm->next) {
                string target = label();
                cases.push_back(target);
                string value = is(arm->a, "NEGATE") ? "-" + string(arm->a->a->text) : arm->a->text;
                emit("if " + selector + " == " + value + " goto " + target);
            }
            emit("goto " + fallback);
            size_t index = 0;
            for (const Ast *arm = n->b; arm; arm = arm->next) {
                emit(cases[index++] + ":");
                block(arm->b);
                emit("goto " + end);
            }
            emit(fallback + ":");
            block(n->c);
            emit(end + ":");
        }
    }
public:
    vector<string> generate(const Ast *program) {
        for (const Ast *fn = program->a; fn; fn = fn->next) {
            emit("func " + string(fn->text) + " -> " + string(fn->c->text) + ":");
            enter_scope();
            for (const Ast *param = fn->a; param; param = param->next) {
                string alias = declare(param);
                emit("arg " + string(param->a->text) + " " + alias);
            }
            block(fn->b, false);
            leave_scope();
            emit("endfunc");
        }
        emit("func main -> int:");
        block(program->b);
        emit("halt");
        emit("endfunc");
        cout << "=== Three-Address Code ===\n";
        for (const string &line : instructions) cout << line << '\n';
        ofstream file("build/interlace.tac");
        for (const string &line : instructions) file << line << '\n';
        return instructions;
    }
};

vector<string> generate_tac(const Ast *program) { return TacGenerator().generate(program); }
