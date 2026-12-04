#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

class DagOptimizer {
    struct Node {
        string expression;
        string result;
    };
    vector<Node> nodes;

    bool starts(const string &line, const string &prefix) {
        return line.rfind(prefix, 0) == 0;
    }
    bool temporary(const string &name) {
        if (name.size() < 2 || name[0] != 't') return false;
        for (size_t i = 1; i < name.size(); ++i)
            if (name[i] < '0' || name[i] > '9') return false;
        return true;
    }
    bool binary(const string &expression) {
        const vector<string> operators = {" + ", " - ", " * ", " / ", " % ",
                                          " == ", " != ", " < ", " <= ",
                                          " > ", " >= "};
        for (const string &op : operators)
            if (expression.find(op) != string::npos) return true;
        return false;
    }
    string operand(const string &expression, bool left) {
        size_t space = expression.find(' ');
        if (left) return expression.substr(0, space);
        return expression.substr(expression.rfind(' ') + 1);
    }
    void invalidate(const string &name) {
        vector<Node> kept;
        for (const Node &node : nodes)
            if (node.result != name && operand(node.expression, true) != name &&
                operand(node.expression, false) != name)
                kept.push_back(node);
        nodes = kept;
    }

public:
    bool optimize(const char *source, const char *target) {
        ifstream input(source);
        ofstream output(target);
        if (!input || !output) return false;
        string line;
        int reused = 0;
        while (getline(input, line)) {
            if (line.empty()) continue;
            if (line.back() == ':' || starts(line, "goto ") ||
                starts(line, "if ") || starts(line, "read ") ||
                starts(line, "param ") || starts(line, "return ") ||
                line == "halt" || line == "endfunc") nodes.clear();
            size_t equal = line.find(" = ");
            if (equal != string::npos) {
                string result = line.substr(0, equal);
                string expression = line.substr(equal + 3);
                if (starts(expression, "call ")) nodes.clear();
                if (temporary(result) && binary(expression)) {
                    bool found = false;
                    for (const Node &node : nodes)
                        if (node.expression == expression) {
                            output << result << " = " << node.result << '\n';
                            ++reused;
                            found = true;
                            break;
                        }
                    if (found) continue;
                    nodes.push_back({expression, result});
                } else invalidate(result);
            }
            output << line << '\n';
        }
        cout << "DAG expression reuses: " << reused << '\n';
        cout << "DAG-optimized TAC saved to " << target << '\n';
        return true;
    }
};

int main(int argc, char *argv[]) {
    if (argc != 3) {
        cerr << "Usage: dag_opt original.tac optimized.tac\n";
        return 1;
    }
    return DagOptimizer().optimize(argv[1], argv[2]) ? 0 : 1;
}
