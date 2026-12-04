#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

class TargetGenerator {
    struct Assignment {
        string temporary;
        string reg;
    };
    vector<string> code;
    vector<Assignment> assignments;
    int total_cost = 0;
    int next_register = 0;

    bool starts(const string &line, const string &prefix) {
        return line.rfind(prefix, 0) == 0;
    }
    bool temporary(const string &name) {
        if (name.size() < 2 || name[0] != 't') return false;
        for (size_t i = 1; i < name.size(); ++i)
            if (name[i] < '0' || name[i] > '9') return false;
        return true;
    }
    int cost(const string &instruction) {
        if (starts(instruction, "FUNC ") || starts(instruction, "ARG ") ||
            starts(instruction, "ALLOC ") || instruction == "END" ||
            instruction.back() == ':') return 0;
        if (starts(instruction, "READ ") || starts(instruction, "PRINT ") ||
            starts(instruction, "CALL ")) return 5;
        if (starts(instruction, "DIV ") || starts(instruction, "MOD ")) return 4;
        if (starts(instruction, "MUL ") || starts(instruction, "CVT ") ||
            starts(instruction, "JMP ") || starts(instruction, "JNZ ") ||
            starts(instruction, "RET ") || starts(instruction, "CHECK_")) return 2;
        if (starts(instruction, "LOAD ") && instruction.find('[') != string::npos) return 2;
        if (starts(instruction, "STORE ") && instruction.find('[') != string::npos) return 2;
        return 1;
    }
    void emit(const string &instruction) {
        code.push_back(instruction);
        total_cost += cost(instruction);
    }
    string result_register(const string &name) {
        string reg = next_register++ % 2 == 0 ? "R2" : "R3";
        if (temporary(name)) assignments.push_back({name, reg});
        return reg;
    }
    size_t operator_at(const string &text, string &op) {
        const vector<string> operators = {" == ", " != ", " <= ", " >= ",
                                          " + ", " - ", " * ", " / ", " % ",
                                          " < ", " > "};
        bool quoted = false;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '"' && (i == 0 || text[i - 1] != '\\')) quoted = !quoted;
            if (quoted) continue;
            for (const string &candidate : operators)
                if (text.compare(i, candidate.size(), candidate) == 0) {
                    op = candidate.substr(1, candidate.size() - 2);
                    return i;
                }
        }
        return string::npos;
    }
    string opcode(const string &op) {
        if (op == "+") return "ADD";
        if (op == "-") return "SUB";
        if (op == "*") return "MUL";
        if (op == "/") return "DIV";
        if (op == "%") return "MOD";
        if (op == "==") return "CMPEQ";
        if (op == "!=") return "CMPNE";
        if (op == "<") return "CMPLT";
        if (op == "<=") return "CMPLE";
        if (op == ">") return "CMPGT";
        return "CMPGE";
    }
    void assignment(const string &left, const string &right) {
        string destination = result_register(left);
        if (starts(right, "call ")) {
            size_t comma = right.find(',');
            emit("CALL " + destination + "," + right.substr(5, comma - 5) +
                 "," + right.substr(comma + 2));
        } else if (starts(right, "int_to_float ")) {
            emit("LOAD R0," + right.substr(13));
            emit("CVT " + destination + ",R0");
        } else if (right.size() > 1 && right[0] == '-' &&
                   (right[1] < '0' || right[1] > '9') && right[1] != '\'') {
            emit("LOAD R0," + right.substr(1));
            emit("NEG " + destination + ",R0");
        } else {
            string op;
            size_t at = operator_at(right, op);
            if (at == string::npos) {
                emit("LOAD R0," + right);
                emit("MOV " + destination + ",R0");
            } else {
                emit("LOAD R0," + right.substr(0, at));
                emit("LOAD R1," + right.substr(at + op.size() + 2));
                emit(opcode(op) + " " + destination + ",R0,R1");
            }
        }
        emit("STORE " + left + "," + destination);
    }
    void instruction(const string &line) {
        if (starts(line, "func ")) {
            emit("FUNC " + line.substr(5, line.find(" -> ") - 5));
        } else if (line == "endfunc") emit("END");
        else if (starts(line, "arg ")) emit("ARG " + line.substr(4));
        else if (starts(line, "declare ")) emit("ALLOC " + line.substr(8));
        else if (line.back() == ':') emit(line);
        else if (starts(line, "bounds_check ")) {
            string rest = line.substr(13);
            size_t comma = rest.find(',');
            emit("LOAD R0," + rest.substr(0, comma));
            emit("CHECK_BOUNDS R0," + rest.substr(comma + 2));
        } else if (starts(line, "init_check ")) emit("CHECK_INIT " + line.substr(11));
        else if (starts(line, "param ")) {
            emit("LOAD R0," + line.substr(6));
            emit("PUSH R0");
        } else if (starts(line, "read ")) emit("READ " + line.substr(5));
        else if (starts(line, "print ")) {
            size_t space = line.find(' ', 6);
            emit("LOAD R0," + line.substr(space + 1));
            emit("PRINT " + line.substr(6, space - 6) + ",R0");
        } else if (starts(line, "return ")) {
            emit("LOAD R0," + line.substr(7));
            emit("RET R0");
        } else if (line == "halt") emit("HALT");
        else if (starts(line, "goto ")) emit("JMP " + line.substr(5));
        else if (starts(line, "if ")) {
            string rest = line.substr(3);
            size_t jump = rest.rfind(" goto ");
            string test = rest.substr(0, jump);
            string op;
            size_t at = operator_at(test, op);
            if (at == string::npos) emit("LOAD R0," + test);
            else {
                emit("LOAD R0," + test.substr(0, at));
                emit("LOAD R1," + test.substr(at + op.size() + 2));
                emit(opcode(op) + " R0,R0,R1");
            }
            emit("JNZ R0," + rest.substr(jump + 6));
        } else {
            size_t equal = line.find(" = ");
            if (equal != string::npos)
                assignment(line.substr(0, equal), line.substr(equal + 3));
        }
    }
public:
    bool generate(const char *source, const char *target, const char *report) {
        ifstream input(source);
        if (!input) { cerr << "Cannot read " << source << '\n'; return false; }
        string line;
        while (getline(input, line)) if (!line.empty()) instruction(line);
        ofstream output(target);
        ofstream costs(report);
        if (!output || !costs) return false;
        for (const string &item : code) output << item << '\n';
        costs << "Target instructions: " << code.size() << '\n';
        costs << "Total instruction cost: " << total_cost << '\n';
        costs << "R0 and R1 load operands. R2 and R3 hold results.\n";
        costs << "Each result is stored to memory before registers are reused.\n";
        costs << "Temporary assignments:\n";
        for (const Assignment &item : assignments)
            costs << item.temporary << " -> " << item.reg << '\n';
        cout << "Target code saved to " << target << '\n';
        cout << "Instruction cost: " << total_cost << '\n';
        return true;
    }
};

int main(int argc, char *argv[]) {
    if (argc != 4) {
        cerr << "Usage: target optimized.tac target.txt cost.txt\n";
        return 1;
    }
    return TargetGenerator().generate(argv[1], argv[2], argv[3]) ? 0 : 1;
}
