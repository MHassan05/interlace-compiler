#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

class TargetSimulator {
    struct Value {
        string type;
        string text;
    };
    struct Variable {
        string name;
        string type;
        vector<Value> values;
        vector<bool> initialized;
    };
    struct Frame {
        vector<Variable> variables;
        Value registers[4];
        vector<Value> arguments;
        vector<Value> pending;
        size_t next_argument = 0;
        size_t return_pc = 0;
        int return_register = 0;
    };
    vector<string> code;
    vector<Frame> frames;
    size_t pc = 0;

    bool starts(const string &text, const string &prefix) {
        return text.rfind(prefix, 0) == 0;
    }
    string decode(const string &text) {
        string result;
        for (size_t i = 1; i + 1 < text.size(); ++i) {
            if (text[i] != '\\') { result += text[i]; continue; }
            ++i;
            if (text[i] == 'n') result += '\n';
            else if (text[i] == 't') result += '\t';
            else result += text[i];
        }
        return result;
    }
    int register_number(const string &name) {
        return name.size() == 2 && name[0] == 'R' ? name[1] - '0' : -1;
    }
    Variable *find(const string &name) {
        for (Variable &item : frames.back().variables)
            if (item.name == name) return &item;
        return nullptr;
    }
    size_t location(const string &name) {
        for (size_t i = 0; i < code.size(); ++i)
            if (code[i] == name + ":" || code[i] == "FUNC " + name) return i;
        return code.size();
    }
    double number(const Value &item) {
        if (item.type == "bool") return item.text == "true" || item.text == "1" ? 1 : 0;
        return strtod(item.text.c_str(), nullptr);
    }
    Value literal(const string &text) {
        if (text == "true" || text == "false") return {"bool", text};
        if (text.size() >= 2 && text[0] == '"') return {"string", decode(text)};
        if (text.size() >= 2 && text[0] == '\'')
            return {"char", to_string(static_cast<unsigned char>(decode(text)[0]))};
        if (text.find('.') != string::npos) return {"float", text};
        return {"int", text};
    }
    Value get(const string &name) {
        int reg = register_number(name);
        if (reg >= 0) return frames.back().registers[reg];
        size_t bracket = name.find('[');
        string base = bracket == string::npos ? name : name.substr(0, bracket);
        Variable *variable = find(base);
        if (!variable) return literal(name);
        size_t index = bracket == string::npos ? 0 :
            static_cast<size_t>(number(get(name.substr(bracket + 1,
                                                name.size() - bracket - 2))));
        if (index >= variable->values.size() || !variable->initialized[index]) {
            cerr << "Uninitialized or invalid target memory access: " << name << '\n';
            exit(1);
        }
        return variable->values[index];
    }
    void put(const string &name, Value item) {
        int reg = register_number(name);
        if (reg >= 0) { frames.back().registers[reg] = item; return; }
        size_t bracket = name.find('[');
        string base = bracket == string::npos ? name : name.substr(0, bracket);
        Variable *variable = find(base);
        if (!variable) {
            frames.back().variables.push_back({base, item.type, {item}, {true}});
            return;
        }
        size_t index = bracket == string::npos ? 0 :
            static_cast<size_t>(number(get(name.substr(bracket + 1,
                                                name.size() - bracket - 2))));
        if (index >= variable->values.size()) {
            cerr << "Target array index out of bounds: " << name << '\n';
            exit(1);
        }
        variable->values[index] = item;
        variable->initialized[index] = true;
    }
    Value calculate(const string &op, Value a, Value b) {
        bool floating = a.type == "float" || b.type == "float";
        double left = number(a), right = number(b);
        if (starts(op, "CMP")) {
            bool result = false;
            if (a.type == "string" && b.type == "string") {
                result = op == "CMPEQ" ? a.text == b.text : a.text != b.text;
            } else if (op == "CMPEQ") result = left == right;
            else if (op == "CMPNE") result = left != right;
            else if (op == "CMPLT") result = left < right;
            else if (op == "CMPLE") result = left <= right;
            else if (op == "CMPGT") result = left > right;
            else result = left >= right;
            return {"bool", result ? "true" : "false"};
        }
        if ((op == "DIV" || op == "MOD") && right == 0) {
            cerr << "Division by zero in target program\n";
            exit(1);
        }
        if (floating) {
            double result = op == "ADD" ? left + right : op == "SUB" ? left - right :
                            op == "MUL" ? left * right : left / right;
            return {"float", to_string(result)};
        }
        long x = static_cast<long>(left), y = static_cast<long>(right);
        long result = op == "ADD" ? x + y : op == "SUB" ? x - y :
                      op == "MUL" ? x * y : op == "DIV" ? x / y : x % y;
        return {"int", to_string(result)};
    }
    void allocate(const string &rest) {
        size_t space = rest.find(' ');
        string type = rest.substr(0, space);
        string name = rest.substr(space + 1);
        size_t bracket = name.find('[');
        size_t count = 1;
        if (bracket != string::npos) {
            count = stoul(name.substr(bracket + 1));
            name = name.substr(0, bracket);
        }
        frames.back().variables.push_back({name, type, vector<Value>(count),
                                           vector<bool>(count, false)});
    }
    void execute(const string &line) {
        if (line.back() == ':' || starts(line, "FUNC ") || line == "END") { ++pc; return; }
        size_t space = line.find(' ');
        string op = space == string::npos ? line : line.substr(0, space);
        string args = space == string::npos ? "" : line.substr(space + 1);
        size_t comma = args.find(',');
        string first = args.substr(0, comma);
        string rest = comma == string::npos ? "" : args.substr(comma + 1);
        if (op == "ALLOC") allocate(args);
        else if (op == "ARG") {
            size_t gap = args.find(' ');
            put(args.substr(gap + 1), frames.back().arguments[frames.back().next_argument++]);
        } else if (op == "LOAD") put(first, get(rest));
        else if (op == "STORE") put(first, get(rest));
        else if (op == "MOV") put(first, get(rest));
        else if (op == "CVT") put(first, {"float", to_string(number(get(rest)))});
        else if (op == "NEG") {
            Value item = get(rest);
            put(first, item.type == "float" ? Value{"float", to_string(-number(item))} :
                       Value{"int", to_string(-static_cast<long>(number(item)))});
        } else if (op == "ADD" || op == "SUB" || op == "MUL" ||
                   op == "DIV" || op == "MOD" || starts(op, "CMP")) {
            size_t second = rest.find(',');
            put(first, calculate(op, get(rest.substr(0, second)), get(rest.substr(second + 1))));
        } else if (op == "CHECK_BOUNDS") {
            long index = static_cast<long>(number(get(first)));
            long size = stol(rest);
            if (index < 0 || index >= size) { cerr << "Bounds check failed\n"; exit(1); }
        } else if (op == "CHECK_INIT") { (void)get(args); }
        else if (op == "READ") {
            size_t gap = args.find(' ');
            string type = args.substr(0, gap), name = args.substr(gap + 1), text;
            if (!(cin >> text)) { cerr << "Target input missing\n"; exit(1); }
            if (type == "char") text = to_string(static_cast<unsigned char>(text[0]));
            put(name, {type, text});
        } else if (op == "PRINT") {
            Value item = get(rest);
            if (first == "float") { cout.setf(ios::fixed); cout.precision(6); cout << number(item); }
            else if (first == "char") cout << static_cast<char>(static_cast<int>(number(item)));
            else if (first == "bool") cout << static_cast<int>(number(item));
            else if (first == "int") cout << static_cast<long>(number(item));
            else cout << item.text;
            cout << '\n';
        } else if (op == "PUSH") frames.back().pending.push_back(get(args));
        else if (op == "JMP") { pc = location(args) + 1; return; }
        else if (op == "JNZ") {
            if (number(get(first)) != 0) { pc = location(rest) + 1; return; }
        } else if (op == "CALL") {
            size_t second = rest.find(',');
            string name = rest.substr(0, second);
            int count = stoi(rest.substr(second + 1));
            Frame child;
            child.return_pc = pc + 1;
            child.return_register = register_number(first);
            size_t start = frames.back().pending.size() - count;
            for (size_t i = start; i < frames.back().pending.size(); ++i)
                child.arguments.push_back(frames.back().pending[i]);
            frames.back().pending.resize(start);
            frames.push_back(child);
            pc = location(name) + 1;
            return;
        } else if (op == "RET") {
            Value result = get(args);
            size_t return_pc = frames.back().return_pc;
            int reg = frames.back().return_register;
            frames.pop_back();
            frames.back().registers[reg] = result;
            pc = return_pc;
            return;
        } else if (op == "HALT") { pc = code.size(); return; }
        else { cerr << "Unknown target instruction: " << op << '\n'; exit(1); }
        ++pc;
    }
public:
    bool run(const char *path) {
        ifstream input(path);
        if (!input) return false;
        string line;
        while (getline(input, line)) if (!line.empty()) code.push_back(line);
        pc = location("main") + 1;
        if (pc > code.size()) return false;
        frames.push_back(Frame{});
        while (pc < code.size()) execute(code[pc]);
        return true;
    }
};

int main(int argc, char *argv[]) {
    if (argc != 2) {
        cerr << "Usage: simulator target.txt < input.txt\n";
        return 1;
    }
    return TargetSimulator().run(argv[1]) ? 0 : 1;
}
