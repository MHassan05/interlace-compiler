// Phase 3 demonstrations on the complete Interlace predictive grammar.
// The production list below is the Phase 1 BNF with token classes normalized
// to the Flex/Bison token names. Bison's left-recursive grammar remains the
// production parser; this program shows predictive and LR construction.
#include <algorithm>
#include <cstdio>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "parser.tab.h"
#include "semantic.h"

using namespace std;

extern FILE *yyin;
int yylex(void);
YYSTYPE yylval{};
YYLTYPE yylloc{};

using Strings = vector<string>;
using StringSet = set<string>;

struct Rule {
    string lhs;
    Strings rhs;
};

struct Token {
    string symbol;
    string lexeme;
    int line;
    int column;
};

class Grammar {
public:
    vector<Rule> rules;
    StringSet nonterminals;
    StringSet terminals;
    map<string, StringSet> first;
    map<string, StringSet> follow;
    map<pair<string, string>, int> ll1;
    vector<string> ll1_conflicts;

    void add(const char *lhs, const Strings &rhs) { rules.push_back({lhs, rhs}); }

    void build_rules() {
        // This is the entire Interlace syntax, not a separate toy language.
        add("program", {"functions", "main", "block"});
        add("functions", {"function", "functions"}); add("functions", {});
        add("function", {"def", "id", "(", "params", ")", "->", "type", "block"});
        add("params", {"type", "id", "more_params"}); add("params", {});
        add("more_params", {",", "type", "id", "more_params"}); add("more_params", {});
        add("block", {"{", "statements", "}"});
        add("statements", {"statement", "statements"}); add("statements", {});
        add("statement", {"declaration", ";"});
        add("statement", {"id", "id_statement"});
        add("statement", {"if_stmt"}); add("statement", {"switch_stmt"});
        add("statement", {"for_stmt"}); add("statement", {"while_stmt"});
        add("statement", {"do_stmt"});
        add("statement", {"return", "expr", ";"});
        add("statement", {"read", "(", "lvalue", ")", ";"});
        add("statement", {"print", "(", "expr", ")", ";"});
        add("statement", {"block"});
        add("id_statement", {"(", "args", ")", ";"});
        add("id_statement", {"index", "=", "expr", ";"});
        add("declaration", {"type", "id", "decl_tail"});
        add("decl_tail", {"=", "expr"});
        add("decl_tail", {"[", "int_lit", "]", "array_init"});
        add("decl_tail", {});
        add("array_init", {"=", "[", "expr", "more_args", "]"});
        add("array_init", {});
        add("assignment", {"lvalue", "=", "expr"});
        add("lvalue", {"id", "index"});
        add("index", {"[", "expr", "]"}); add("index", {});
        add("if_stmt", {"if", "(", "expr", ")", "block", "else_opt"});
        add("else_opt", {"else", "block"}); add("else_opt", {});
        add("switch_stmt", {"switch", "(", "expr", ")", "{", "case_clause", "more_cases", "default", ":", "block", "}"});
        add("case_clause", {"case", "case_label", ":", "block"});
        add("case_label", {"int_lit"});
        add("case_label", {"-", "int_lit"});
        add("case_label", {"char_lit"});
        add("more_cases", {"case_clause", "more_cases"}); add("more_cases", {});
        add("for_stmt", {"for", "(", "for_init", ";", "expr", ";", "assignment", ")", "block"});
        add("for_init", {"declaration"}); add("for_init", {"assignment"});
        add("while_stmt", {"while", "(", "expr", ")", "block"});
        add("do_stmt", {"do", "block", "while", "(", "expr", ")", ";"});
        add("args", {"expr", "more_args"}); add("args", {});
        add("more_args", {",", "expr", "more_args"}); add("more_args", {});
        add("expr", {"and_expr", "or_tail"});
        add("or_tail", {"or", "and_expr", "or_tail"}); add("or_tail", {});
        add("and_expr", {"not_expr", "and_tail"});
        add("and_tail", {"and", "not_expr", "and_tail"}); add("and_tail", {});
        add("not_expr", {"not", "not_expr"}); add("not_expr", {"comparison"});
        add("comparison", {"sum", "comparison_tail"});
        add("comparison_tail", {"comparison_op", "sum"}); add("comparison_tail", {});
        add("comparison_op", {"=="}); add("comparison_op", {"!="});
        add("comparison_op", {"<"}); add("comparison_op", {"<="});
        add("comparison_op", {">"}); add("comparison_op", {">="});
        add("sum", {"product", "sum_tail"});
        add("sum_tail", {"+", "product", "sum_tail"});
        add("sum_tail", {"-", "product", "sum_tail"}); add("sum_tail", {});
        add("product", {"unary", "product_tail"});
        add("product_tail", {"*", "unary", "product_tail"});
        add("product_tail", {"/", "unary", "product_tail"});
        add("product_tail", {"%", "unary", "product_tail"}); add("product_tail", {});
        add("unary", {"-", "unary"}); add("unary", {"primary"});
        add("primary", {"literal"}); add("primary", {"(", "expr", ")"});
        add("primary", {"id", "primary_tail"});
        add("primary_tail", {"(", "args", ")"});
        add("primary_tail", {"[", "expr", "]"}); add("primary_tail", {});
        add("literal", {"int_lit"}); add("literal", {"float_lit"});
        add("literal", {"char_lit"}); add("literal", {"string_lit"});
        add("literal", {"bool_lit"});
    }

    bool is_nonterminal(const string &s) const { return nonterminals.count(s) != 0; }

    void symbols() {
        for (const Rule &r : rules) nonterminals.insert(r.lhs);
        for (const Rule &r : rules)
            for (const string &s : r.rhs)
                if (!is_nonterminal(s)) terminals.insert(s);
        terminals.insert("$");
    }

    StringSet first_of(const Strings &seq) const {
        StringSet result;
        if (seq.empty()) { result.insert("eps"); return result; }
        bool all_nullable = true;
        for (const string &s : seq) {
            if (!is_nonterminal(s)) { result.insert(s); all_nullable = false; break; }
            auto it = first.find(s);
            if (it == first.end()) { all_nullable = false; break; }
            for (const string &x : it->second) if (x != "eps") result.insert(x);
            if (!it->second.count("eps")) { all_nullable = false; break; }
        }
        if (all_nullable) result.insert("eps");
        return result;
    }

    void calculate_first_follow() {
        bool changed;
        do {
            changed = false;
            for (const Rule &r : rules) {
                StringSet value = first_of(r.rhs);
                for (const string &x : value) changed |= first[r.lhs].insert(x).second;
            }
        } while (changed);
        follow["program"].insert("$");
        do {
            changed = false;
            for (const Rule &r : rules) {
                for (size_t i = 0; i < r.rhs.size(); ++i) {
                    const string &b = r.rhs[i];
                    if (!is_nonterminal(b)) continue;
                    Strings beta(r.rhs.begin() + i + 1, r.rhs.end());
                    StringSet f = first_of(beta);
                    for (const string &x : f)
                        if (x != "eps") changed |= follow[b].insert(x).second;
                    if (f.count("eps"))
                        for (const string &x : follow[r.lhs])
                            changed |= follow[b].insert(x).second;
                }
            }
        } while (changed);
    }

    void build_ll1() {
        for (size_t i = 0; i < rules.size(); ++i) {
            const Rule &r = rules[i];
            StringSet look = first_of(r.rhs);
            if (look.erase("eps")) look.insert(follow[r.lhs].begin(), follow[r.lhs].end());
            for (const string &t : look) {
                pair<string,string> key(r.lhs, t);
                auto old = ll1.find(key);
                if (old != ll1.end() && old->second != static_cast<int>(i))
                    ll1_conflicts.push_back(r.lhs + " / " + t + ": r" +
                        to_string(old->second + 1) + " vs r" + to_string(i + 1));
                else ll1[key] = static_cast<int>(i);
            }
        }
    }

    Grammar() { build_rules(); symbols(); calculate_first_follow(); build_ll1(); }
};

string token_name(int code) {
    switch (code) {
    case MAIN: return "main"; case DEF: return "def"; case RETURN: return "return";
    case IF: return "if"; case ELSE: return "else"; case SWITCH: return "switch";
    case CASE: return "case"; case DEFAULT: return "default"; case FOR: return "for";
    case WHILE: return "while"; case DO: return "do"; case READ: return "read";
    case PRINT: return "print"; case AND: return "and"; case OR: return "or";
    case NOT: return "not"; case ARROW: return "->"; case EQ: return "==";
    case NE: return "!="; case LE: return "<="; case GE: return ">=";
    case TYPE: return "type"; case ID: return "id";
    case INT_LITERAL: return "int_lit"; case FLOAT_LITERAL: return "float_lit";
    case CHAR_LITERAL: return "char_lit"; case STRING_LITERAL: return "string_lit";
    case BOOL_LITERAL: return "bool_lit";
    default: if (code > 0 && code < 128) return string(1, static_cast<char>(code));
    }
    return "?";
}

bool scan_file(const string &path, vector<Token> &out) {
    FILE *source = path.empty() ? stdin : fopen(path.c_str(), "r");
    if (!source) { perror(path.c_str()); return false; }
    yyin = source;
    for (;;) {
        int code = yylex();
        if (code == YYerror || code == YYUNDEF) {
            if (source != stdin) fclose(source);
            free_ast();
            return false;
        }
        if (code == 0) break;
        string kind = token_name(code);
        if (kind == "?") {
            cerr << "Unknown scanner token " << code << '\n';
            if (source != stdin) fclose(source);
            free_ast();
            return false;
        }
        string lexeme = yylval.node &&
            (code == TYPE || code == ID || code == INT_LITERAL || code == FLOAT_LITERAL ||
             code == CHAR_LITERAL || code == STRING_LITERAL || code == BOOL_LITERAL)
            ? yylval.node->text : kind;
        out.push_back({kind, lexeme, yylloc.first_line, yylloc.first_column});
    }
    out.push_back({"$", "end of input", yylloc.first_line, yylloc.first_column});
    if (source != stdin) fclose(source);
    free_ast();
    return true;
}

void syntax_error(const Token &t, const string &expectation) {
    cerr << "Line " << t.line << ", column " << t.column << ": syntax error near '"
              << t.lexeme << "'; expected " << expectation << '\n';
}

// Hand-written recursive descent: these procedures follow the same BNF as
// Grammar::build_rules. LL(1) mode below uses the generated table instead.
class RecursiveDescent {
    const vector<Token> &input;
    size_t position = 0;
    const string &look() const { return input[min(position,input.size()-1)].symbol; }
    bool accept(const string &s) {
        if (look() != s) return false;
        ++position;
        return true;
    }
    bool expect(const string &s) {
        if (accept(s)) return true;
        syntax_error(input[min(position,input.size()-1)],s);
        return false;
    }
    bool fail(const string &s) {
        syntax_error(input[min(position,input.size()-1)],s);
        return false;
    }
    bool starts_expr() const {
        const StringSet starts{"not","-","(","id","int_lit","float_lit",
                                      "char_lit","string_lit","bool_lit"};
        return starts.count(look()) != 0;
    }
    bool params() {
        if (look() == ")") return true;
        if (!expect("type") || !expect("id")) return false;
        while (accept(",")) if (!expect("type") || !expect("id")) return false;
        return true;
    }
    bool function() {
        return expect("def") && expect("id") && expect("(") && params() &&
               expect(")") && expect("->") && expect("type") && block();
    }
    bool block() {
        if (!expect("{")) return false;
        while (look() != "}" && look() != "$") if (!statement()) return false;
        return expect("}");
    }
    bool index() {
        if (!accept("[")) return true;
        return expr() && expect("]");
    }
    bool lvalue() { return expect("id") && index(); }
    bool assignment() { return lvalue() && expect("=") && expr(); }
    bool declaration() {
        if (!expect("type") || !expect("id")) return false;
        if (accept("=")) return expr();
        if (accept("[")) {
            if (!expect("int_lit") || !expect("]")) return false;
            if (accept("=")) {
                if (!expect("[") || !expr()) return false;
                while (accept(",")) if (!expr()) return false;
                return expect("]");
            }
        }
        return true;
    }
    bool args() {
        if (!starts_expr()) return true;
        if (!expr()) return false;
        while (accept(",")) if (!expr()) return false;
        return true;
    }
    bool case_label() {
        if (accept("int_lit") || accept("char_lit")) return true;
        if (accept("-")) return expect("int_lit");
        return fail("integer or character case label");
    }
    bool case_clause() {
        return expect("case") && case_label() && expect(":") && block();
    }
    bool statement() {
        if (look() == "type") return declaration() && expect(";");
        if (accept("id")) {
            if (accept("(")) return args() && expect(")") && expect(";");
            return index() && expect("=") && expr() && expect(";");
        }
        if (accept("if")) {
            if (!expect("(") || !expr() || !expect(")") || !block()) return false;
            return !accept("else") || block();
        }
        if (accept("switch")) {
            if (!expect("(") || !expr() || !expect(")") || !expect("{") ||
                !case_clause()) return false;
            while (look() == "case") if (!case_clause()) return false;
            return expect("default") && expect(":") && block() && expect("}");
        }
        if (accept("for")) {
            if (!expect("(")) return false;
            if (look() == "type") { if (!declaration()) return false; }
            else if (!assignment()) return false;
            return expect(";") && expr() && expect(";") && assignment() &&
                   expect(")") && block();
        }
        if (accept("while")) return expect("(") && expr() && expect(")") && block();
        if (accept("do")) return block() && expect("while") && expect("(") &&
                                expr() && expect(")") && expect(";");
        if (accept("return")) return expr() && expect(";");
        if (accept("read")) return expect("(") && lvalue() && expect(")") && expect(";");
        if (accept("print")) return expect("(") && expr() && expect(")") && expect(";");
        if (look() == "{") return block();
        return fail("a statement");
    }
    bool expr() {
        if (!and_expr()) return false;
        while (accept("or")) if (!and_expr()) return false;
        return true;
    }
    bool and_expr() {
        if (!not_expr()) return false;
        while (accept("and")) if (!not_expr()) return false;
        return true;
    }
    bool not_expr() { return accept("not") ? not_expr() : comparison(); }
    bool comparison() {
        if (!sum()) return false;
        const StringSet ops{"==","!=","<","<=",">",">="};
        if (ops.count(look())) { ++position; return sum(); }
        return true;
    }
    bool sum() {
        if (!product()) return false;
        while (look() == "+" || look() == "-") { ++position; if (!product()) return false; }
        return true;
    }
    bool product() {
        if (!unary()) return false;
        while (look() == "*" || look() == "/" || look() == "%") {
            ++position; if (!unary()) return false;
        }
        return true;
    }
    bool unary() { return accept("-") ? unary() : primary(); }
    bool primary() {
        if (accept("int_lit") || accept("float_lit") || accept("char_lit") ||
            accept("string_lit") || accept("bool_lit")) return true;
        if (accept("(")) return expr() && expect(")");
        if (accept("id")) {
            if (accept("(")) return args() && expect(")");
            return index();
        }
        return fail("an expression operand");
    }
public:
    explicit RecursiveDescent(const vector<Token> &tokens) : input(tokens) {}
    bool parse() {
        while (look() == "def") if (!function()) return false;
        return expect("main") && block() && expect("$") && position == input.size();
    }
};

bool ll1_stack_parse(const Grammar &g, const vector<Token> &input) {
    Strings stack{"$", "program"};
    size_t position = 0;
    while (!stack.empty()) {
        string top = stack.back(); stack.pop_back();
        const Token &look = input[min(position, input.size()-1)];
        if (!g.is_nonterminal(top)) {
            if (top != look.symbol) { syntax_error(look, top); return false; }
            ++position;
            continue;
        }
        auto entry = g.ll1.find({top, look.symbol});
        if (entry == g.ll1.end()) { syntax_error(look, "a valid start of " + top); return false; }
        const Strings &rhs = g.rules[entry->second].rhs;
        for (auto it = rhs.rbegin(); it != rhs.rend(); ++it) stack.push_back(*it);
    }
    return position == input.size();
}

struct Item0 {
    int rule, dot;
    bool operator<(const Item0 &o) const {
        return rule < o.rule || (rule == o.rule && dot < o.dot);
    }
};
struct Item1 {
    int rule, dot;
    string look;
    bool operator<(const Item1 &o) const {
        if (rule != o.rule) return rule < o.rule;
        if (dot != o.dot) return dot < o.dot;
        return look < o.look;
    }
};
using State0 = set<Item0>;
using State1 = set<Item1>;

struct Automaton0 {
    vector<State0> states;
    map<pair<int,string>,int> edges;
};
struct Automaton1 {
    vector<State1> states;
    map<pair<int,string>,int> edges;
};

class LRGrammar {
public:
    const Grammar &grammar;
    vector<Rule> rules;
    map<string, vector<int>> by_lhs;
    explicit LRGrammar(const Grammar &g) : grammar(g) {
        rules.push_back({"@start", {"program"}});
        rules.insert(rules.end(), g.rules.begin(), g.rules.end());
        for (size_t i = 0; i < rules.size(); ++i)
            by_lhs[rules[i].lhs].push_back(static_cast<int>(i));
    }
    bool nonterminal(const string &s) const {
        return s == "@start" || grammar.is_nonterminal(s);
    }
    State0 closure(State0 state) const {
        bool changed;
        do {
            changed = false;
            for (Item0 item : State0(state)) {
                const Rule &r = rules[item.rule];
                if (item.dot == static_cast<int>(r.rhs.size())) continue;
                auto found = by_lhs.find(r.rhs[item.dot]);
                if (found != by_lhs.end())
                    for (int p : found->second) changed |= state.insert({p,0}).second;
            }
        } while (changed);
        return state;
    }
    State1 closure(State1 state) const {
        bool changed;
        do {
            changed = false;
            for (Item1 item : State1(state)) {
                const Rule &r = rules[item.rule];
                if (item.dot == static_cast<int>(r.rhs.size())) continue;
                auto found = by_lhs.find(r.rhs[item.dot]);
                if (found == by_lhs.end()) continue;
                Strings beta(r.rhs.begin()+item.dot+1, r.rhs.end());
                beta.push_back(item.look);
                StringSet look = grammar.first_of(beta);
                for (int p : found->second)
                    for (const string &t : look)
                        if (t != "eps") changed |= state.insert({p,0,t}).second;
            }
        } while (changed);
        return state;
    }
    Automaton0 build_lr0() const {
        Automaton0 a;
        a.states.push_back(closure(State0{{0,0}}));
        map<State0,int> seen{{a.states[0],0}};
        for (size_t i = 0; i < a.states.size(); ++i) {
            map<string,State0> shifts;
            for (Item0 item : a.states[i]) {
                const Rule &r = rules[item.rule];
                if (item.dot < static_cast<int>(r.rhs.size()))
                    shifts[r.rhs[item.dot]].insert({item.rule,item.dot+1});
            }
            for (auto &entry : shifts) {
                State0 dest = closure(entry.second);
                auto found = seen.find(dest);
                int target;
                if (found == seen.end()) {
                    target = static_cast<int>(a.states.size());
                    seen.emplace(dest,target); a.states.push_back(dest);
                } else target = found->second;
                a.edges[{static_cast<int>(i),entry.first}] = target;
            }
        }
        return a;
    }
    Automaton1 build_clr() const {
        Automaton1 a;
        a.states.push_back(closure(State1{{0,0,"$"}}));
        map<State1,int> seen{{a.states[0],0}};
        for (size_t i = 0; i < a.states.size(); ++i) {
            map<string,State1> shifts;
            for (const Item1 &item : a.states[i]) {
                const Rule &r = rules[item.rule];
                if (item.dot < static_cast<int>(r.rhs.size()))
                    shifts[r.rhs[item.dot]].insert({item.rule,item.dot+1,item.look});
            }
            for (auto &entry : shifts) {
                State1 dest = closure(entry.second);
                auto found = seen.find(dest);
                int target;
                if (found == seen.end()) {
                    target = static_cast<int>(a.states.size());
                    seen.emplace(dest,target); a.states.push_back(dest);
                } else target = found->second;
                a.edges[{static_cast<int>(i),entry.first}] = target;
            }
        }
        return a;
    }
    Automaton1 merge_lalr(const Automaton1 &clr) const {
        Automaton1 out;
        map<State0,int> cores;
        vector<int> map_state(clr.states.size());
        for (size_t i = 0; i < clr.states.size(); ++i) {
            State0 core;
            for (const Item1 &item : clr.states[i]) core.insert({item.rule,item.dot});
            auto found = cores.find(core);
            if (found == cores.end()) {
                int index = static_cast<int>(out.states.size());
                cores.emplace(core,index); out.states.emplace_back(); map_state[i] = index;
            } else map_state[i] = found->second;
            out.states[map_state[i]].insert(clr.states[i].begin(),clr.states[i].end());
        }
        for (const auto &edge : clr.edges)
            out.edges[{map_state[edge.first.first],edge.first.second}] = map_state[edge.second];
        return out;
    }
};

class Table {
public:
    map<pair<int,string>,set<string>> actions;
    map<pair<int,string>,int> gotos;
    int states = 0;
    int conflict_cells() const {
        int count = 0;
        for (const auto &cell : actions) if (cell.second.size() > 1) ++count;
        return count;
    }
};

void add_shift_goto(Table &t, const Grammar &g,
                           const map<pair<int,string>,int> &edges) {
    for (const auto &edge : edges) {
        if (g.is_nonterminal(edge.first.second)) t.gotos[edge.first] = edge.second;
        else t.actions[edge.first].insert("s" + to_string(edge.second));
    }
}

Table table0(const Grammar &g, const LRGrammar &lg, const Automaton0 &a, bool slr) {
    Table t; t.states = static_cast<int>(a.states.size());
    add_shift_goto(t,g,a.edges);
    for (size_t s = 0; s < a.states.size(); ++s)
        for (Item0 item : a.states[s]) {
            const Rule &r = lg.rules[item.rule];
            if (item.dot != static_cast<int>(r.rhs.size())) continue;
            if (item.rule == 0) { t.actions[{static_cast<int>(s),"$"}].insert("acc"); continue; }
            const StringSet &look = slr ? g.follow.at(r.lhs) : g.terminals;
            for (const string &x : look)
                t.actions[{static_cast<int>(s),x}].insert("r" + to_string(item.rule));
        }
    return t;
}

Table table1(const Grammar &g, const LRGrammar &lg, const Automaton1 &a) {
    Table t; t.states = static_cast<int>(a.states.size());
    add_shift_goto(t,g,a.edges);
    for (size_t s = 0; s < a.states.size(); ++s)
        for (const Item1 &item : a.states[s]) {
            const Rule &r = lg.rules[item.rule];
            if (item.dot != static_cast<int>(r.rhs.size())) continue;
            if (item.rule == 0) t.actions[{static_cast<int>(s),"$"}].insert("acc");
            else t.actions[{static_cast<int>(s),item.look}].insert("r" + to_string(item.rule));
        }
    return t;
}

void print_set(const StringSet &items) {
    cout << '{';
    bool first = true;
    for (const string &s : items) {
        if (!first) cout << ", ";
        cout << s; first = false;
    }
    cout << '}';
}

void print_rule(const Rule &r, int number) {
    cout << 'r' << number << "  " << r.lhs << " ->";
    if (r.rhs.empty()) cout << " eps";
    else for (const string &s : r.rhs) cout << ' ' << s;
    cout << '\n';
}

void print_table(const Table &t) {
    cout << "state\tkind\tsymbol\tentry\n";
    for (const auto &cell : t.actions) {
        bool first = true;
        cout << cell.first.first << "\tACTION\t" << cell.first.second << '\t';
        for (const string &value : cell.second) {
            if (!first) cout << '/';
            cout << value; first = false;
        }
        cout << '\n';
    }
    for (const auto &cell : t.gotos)
        cout << cell.first.first << "\tGOTO\t" << cell.first.second << '\t' << cell.second << '\n';
}

bool shift_reduce(const Table &t, const LRGrammar &lg, const vector<Token> &input) {
    if (t.conflict_cells()) {
        cerr << "This table has " << t.conflict_cells()
                  << " conflict cells; a deterministic parse is undefined. Inspect --table output.\n";
        return false;
    }
    vector<int> stack{0};
    size_t position = 0;
    for (size_t steps = 0; steps < 1000000; ++steps) {
        const Token &look = input[min(position,input.size()-1)];
        auto found = t.actions.find({stack.back(),look.symbol});
        if (found == t.actions.end() || found->second.empty()) {
            syntax_error(look,"an ACTION entry in state " + to_string(stack.back()));
            return false;
        }
        const string &action = *found->second.begin();
        if (action == "acc") return true;
        int target = stoi(action.substr(1));
        if (action[0] == 's') { stack.push_back(target); ++position; continue; }
        const Rule &r = lg.rules.at(target);
        if (stack.size() <= r.rhs.size()) return false;
        for (size_t i = 0; i < r.rhs.size(); ++i) stack.pop_back();
        auto go = t.gotos.find({stack.back(),r.lhs});
        if (go == t.gotos.end()) return false;
        stack.push_back(go->second);
    }
    cerr << "Parser step limit exceeded\n";
    return false;
}

void usage(const char *name) {
    cerr << "Usage: " << name << " MODE [source-file]\n"
              << "Modes: --rd --ll1 --lr0 --slr --clr --lalr --sets --rules\n"
              << "       --stats --ll1-table --table=lr0|slr|clr|lalr\n"
              << "For large LR tables, redirect output to a file.\n";
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) { usage(argv[0]); return 2; }
    string mode = argv[1];
    Grammar g;
    if (mode == "--rules") {
        for (size_t i = 0; i < g.rules.size(); ++i) print_rule(g.rules[i],static_cast<int>(i+1));
        return 0;
    }
    if (mode == "--sets") {
        for (const string &nt : g.nonterminals) {
            cout << nt << "  FIRST="; print_set(g.first[nt]);
            cout << "  FOLLOW="; print_set(g.follow[nt]); cout << '\n';
        }
        return 0;
    }
    if (mode == "--ll1-table") {
        cout << "nonterminal\tlookahead\trule\n";
        for (const auto &cell : g.ll1)
            cout << cell.first.first << '\t' << cell.first.second << "\tr" << cell.second+1 << '\n';
        for (const string &c : g.ll1_conflicts) cerr << "LL(1) conflict: " << c << '\n';
        return g.ll1_conflicts.empty() ? 0 : 1;
    }
    bool needs_lr = mode == "--stats" || mode == "--lr0" || mode == "--slr" ||
                    mode == "--clr" || mode == "--lalr" || mode.rfind("--table=",0) == 0;
    if (!needs_lr && mode != "--rd" && mode != "--ll1") { usage(argv[0]); return 2; }
    LRGrammar lg(g);
    Table lr0, slr, clr, lalr;
    if (needs_lr) {
        Automaton0 a0 = lg.build_lr0();
        lr0 = table0(g,lg,a0,false); slr = table0(g,lg,a0,true);
        if (mode == "--stats" || mode == "--clr" || mode == "--lalr" ||
            mode == "--table=clr" || mode == "--table=lalr") {
            Automaton1 a1 = lg.build_clr();
            clr = table1(g,lg,a1);
            lalr = table1(g,lg,lg.merge_lalr(a1));
        }
    }
    if (mode == "--stats") {
        cout << "Interlace predictive grammar: " << g.rules.size() << " rules, "
                  << g.terminals.size()-1 << " terminals, " << g.nonterminals.size()
                  << " nonterminals; LL(1) conflicts: " << g.ll1_conflicts.size() << '\n';
        for (const auto &entry : vector<pair<string,const Table *>>{
                {"LR(0)",&lr0},{"SLR(1)",&slr},{"CLR(1)",&clr},{"LALR(1)",&lalr}})
            cout << entry.first << ": " << entry.second->states << " states, "
                      << entry.second->conflict_cells() << " conflict cells\n";
        return 0;
    }
    if (mode.rfind("--table=",0) == 0) {
        string kind = mode.substr(8);
        const Table *t = kind == "lr0" ? &lr0 : kind == "slr" ? &slr :
                         kind == "clr" ? &clr : kind == "lalr" ? &lalr : nullptr;
        if (!t) { usage(argv[0]); return 2; }
        for (size_t i = 0; i < lg.rules.size(); ++i) print_rule(lg.rules[i],static_cast<int>(i));
        print_table(*t);
        return 0;
    }
    if (!g.ll1_conflicts.empty() && (mode == "--rd" || mode == "--ll1")) {
        for (const string &c : g.ll1_conflicts) cerr << "LL(1) conflict: " << c << '\n';
        return 1;
    }
    vector<Token> input;
    if (!scan_file(argc == 3 ? argv[2] : "",input)) return 1;
    bool accepted;
    if (mode == "--rd") accepted = RecursiveDescent(input).parse();
    else if (mode == "--ll1") accepted = ll1_stack_parse(g,input);
    else accepted = shift_reduce(mode == "--lr0" ? lr0 : mode == "--slr" ? slr :
                                mode == "--clr" ? clr : lalr,lg,input);
    cout << (accepted ? "Syntax OK" : "Syntax rejected") << " (" << mode << ")\n";
    return accepted ? 0 : 1;
}
