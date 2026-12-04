#include <iostream>
#include <string>
#include <system_error>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instruction.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>

using namespace std;

class CfgReport {
    long blocks = 0;
    long instructions = 0;
    long edges = 0;

public:
    bool describe(const char *path, llvm::raw_ostream &out) {
        llvm::LLVMContext context;
        llvm::SMDiagnostic error;
        auto module = llvm::parseIRFile(path, error, context);
        if (!module) {
            error.print("cfg_report", llvm::errs());
            return false;
        }
        out << "IR file: " << path << "\n";
        for (llvm::Function &function : *module) {
            if (function.isDeclaration()) continue;
            out << "Function " << function.getName() << "\n";
            for (llvm::BasicBlock &block : function) {
                ++blocks;
                out << "  " << block.getName() << " ->";
                for (llvm::BasicBlock *next : llvm::successors(&block)) {
                    ++edges;
                    out << ' ' << next->getName();
                }
                out << "\n";
                for (llvm::Instruction &instruction : block) {
                    (void)instruction;
                    ++instructions;
                }
            }
        }
        out << "Basic blocks: " << blocks << "\n";
        out << "CFG edges: " << edges << "\n";
        out << "Instructions: " << instructions << "\n\n";
        return true;
    }
};

int main(int argc, char *argv[]) {
    if (argc < 4) {
        cerr << "Usage: cfg_report original.ll [pass.ll ...] optimized.ll report.txt\n";
        return 1;
    }
    error_code error;
    llvm::raw_fd_ostream output(argv[argc - 1], error, llvm::sys::fs::OF_Text);
    if (error) {
        cerr << error.message() << '\n';
        return 1;
    }
    for (int i = 1; i < argc - 1; ++i) {
        CfgReport stage;
        if (!stage.describe(argv[i], output)) return 1;
    }
    cout << "CFG comparison saved to " << argv[argc - 1] << '\n';
    return 0;
}
