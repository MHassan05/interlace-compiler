#include "llvm_ir.h"
#include <cstdlib>
#include <iostream>
#include <string>
#include <system_error>
#include <vector>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>

using namespace std;

class LlvmGenerator {
    struct Variable {
        string name;
        llvm::Type *type;
        llvm::Type *storage_type;
        llvm::AllocaInst *slot;
        llvm::AllocaInst *flags;
        long size;
    };
    struct FunctionPart {
        string name;
        string result;
        vector<string> arguments;
        size_t first;
        size_t last;
    };
    llvm::LLVMContext context;
    llvm::Module module;
    llvm::IRBuilder<> builder;
    llvm::Function *function = nullptr;
    vector<Variable> variables;
    vector<pair<string, llvm::BasicBlock *>> labels;
    vector<llvm::Value *> parameters;
    int branch_number = 0;

    string trim(const string &text) {
        size_t first = text.find_first_not_of(' ');
        if (first == string::npos) return "";
        return text.substr(first, text.find_last_not_of(' ') - first + 1);
    }
    bool starts(const string &text, const string &prefix) {
        return text.rfind(prefix, 0) == 0;
    }
    llvm::Type *type_of(const string &name) {
        if (name == "int") return builder.getInt64Ty();
        if (name == "float") return builder.getDoubleTy();
        if (name == "char") return builder.getInt8Ty();
        if (name == "bool") return builder.getInt1Ty();
        return llvm::PointerType::getUnqual(context);
    }
    llvm::FunctionCallee external(const string &name, llvm::Type *result,
                                  const vector<llvm::Type *> &args, bool variadic = false) {
        return module.getOrInsertFunction(name, llvm::FunctionType::get(result, args, variadic));
    }
    string decode(const string &quoted) {
        string result;
        for (size_t i = 1; i + 1 < quoted.size(); ++i) {
            if (quoted[i] != '\\') { result += quoted[i]; continue; }
            ++i;
            if (quoted[i] == 'n') result += '\n';
            else if (quoted[i] == 't') result += '\t';
            else result += quoted[i];
        }
        return result;
    }
    Variable *find(const string &name) {
        for (Variable &variable : variables)
            if (variable.name == name) return &variable;
        return nullptr;
    }
    llvm::AllocaInst *entry_slot(llvm::Type *type, const string &name) {
        llvm::IRBuilder<> entry(context);
        entry.SetInsertPoint(&function->getEntryBlock(), function->getEntryBlock().begin());
        return entry.CreateAlloca(type, nullptr, name);
    }
    Variable *new_variable(const string &name, llvm::Type *type, long size = 0) {
        llvm::Type *storage = size ? static_cast<llvm::Type *>(llvm::ArrayType::get(type, size)) : type;
        auto *slot = entry_slot(storage, name);
        llvm::AllocaInst *flags = nullptr;
        if (size) {
            auto *flag_type = llvm::ArrayType::get(builder.getInt1Ty(), size);
            flags = entry_slot(flag_type, name + ".flags");
            for (long i = 0; i < size; ++i) {
                llvm::Value *place = builder.CreateInBoundsGEP(
                    flag_type, flags, {builder.getInt64(0), builder.getInt64(i)});
                builder.CreateStore(builder.getFalse(), place);
            }
        }
        variables.push_back({name, type, storage, slot, flags, size});
        return &variables.back();
    }
    llvm::BasicBlock *label(const string &name) {
        for (auto &entry : labels)
            if (entry.first == name) return entry.second;
        return nullptr;
    }
    void branch_if_open(llvm::BasicBlock *target) {
        if (!builder.GetInsertBlock()->getTerminator()) builder.CreateBr(target);
    }
    void require_true(llvm::Value *test) {
        auto *good = llvm::BasicBlock::Create(context, "check.ok", function);
        auto *bad = llvm::BasicBlock::Create(context, "check.fail", function);
        builder.CreateCondBr(test, good, bad);
        builder.SetInsertPoint(bad);
        builder.CreateCall(external("abort", builder.getVoidTy(), {}));
        builder.CreateUnreachable();
        builder.SetInsertPoint(good);
    }
    llvm::Value *flag_address(Variable *variable, llvm::Value *index) {
        auto *flags_type = llvm::ArrayType::get(builder.getInt1Ty(), variable->size);
        return builder.CreateInBoundsGEP(flags_type, variable->flags,
                                         {builder.getInt64(0), index});
    }
    llvm::Value *place(const string &text, bool writing = false) {
        size_t bracket = text.find('[');
        if (bracket == string::npos) return find(text)->slot;
        Variable *variable = find(text.substr(0, bracket));
        llvm::Value *index = value(text.substr(bracket + 1, text.size() - bracket - 2));
        if (writing) builder.CreateStore(builder.getTrue(), flag_address(variable, index));
        return builder.CreateInBoundsGEP(variable->storage_type, variable->slot,
                                         {builder.getInt64(0), index}, "element");
    }
    llvm::Value *value(const string &text) {
        string item = trim(text);
        if (item == "true") return builder.getTrue();
        if (item == "false") return builder.getFalse();
        if (item.size() >= 2 && item.front() == '"')
            return builder.CreateGlobalStringPtr(decode(item));
        if (item.size() >= 2 && item.front() == '\'')
            return builder.getInt8(static_cast<unsigned char>(decode(item)[0]));
        if (item.find('[') != string::npos) {
            Variable *variable = find(item.substr(0, item.find('[')));
            return builder.CreateLoad(variable->type, place(item), "array.value");
        }
        if (find(item)) return builder.CreateLoad(find(item)->type, find(item)->slot, item);
        if (item.find('.') != string::npos)
            return llvm::ConstantFP::get(builder.getDoubleTy(), strtod(item.c_str(), nullptr));
        return builder.getInt64(strtol(item.c_str(), nullptr, 10));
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
                    op = trim(candidate);
                    return i;
                }
        }
        return string::npos;
    }
    llvm::Value *expression(const string &text) {
        if (starts(text, "int_to_float "))
            return builder.CreateSIToFP(value(text.substr(13)), builder.getDoubleTy());
        if (starts(text, "call ")) {
            string name = text.substr(5, text.find(',') - 5);
            auto *called = module.getFunction(name);
            llvm::Value *result = builder.CreateCall(called, parameters, "call");
            parameters.clear();
            return result;
        }
        if (text.size() > 1 && text[0] == '-' && text[1] != '\'' &&
            (text[1] < '0' || text[1] > '9')) {
            llvm::Value *operand = value(text.substr(1));
            return operand->getType()->isDoubleTy() ? builder.CreateFNeg(operand) :
                                                      builder.CreateNeg(operand);
        }
        string op;
        size_t at = operator_at(text, op);
        if (at == string::npos) return value(text);
        llvm::Value *a = value(text.substr(0, at));
        llvm::Value *b = value(text.substr(at + op.size() + 2));
        bool floating = a->getType()->isDoubleTy();
        if (op == "+") return floating ? builder.CreateFAdd(a,b) : builder.CreateAdd(a,b);
        if (op == "-") return floating ? builder.CreateFSub(a,b) : builder.CreateSub(a,b);
        if (op == "*") return floating ? builder.CreateFMul(a,b) : builder.CreateMul(a,b);
        if (op == "/") return floating ? builder.CreateFDiv(a,b) : builder.CreateSDiv(a,b);
        if (op == "%") return builder.CreateSRem(a,b);
        if (a->getType()->isPointerTy()) {
            llvm::Value *comparison = builder.CreateCall(
                external("strcmp", builder.getInt32Ty(), {type_of("string"), type_of("string")}),
                {a,b});
            return op == "==" ? builder.CreateICmpEQ(comparison, builder.getInt32(0)) :
                                builder.CreateICmpNE(comparison, builder.getInt32(0));
        }
        if (floating) {
            if (op == "==") return builder.CreateFCmpOEQ(a,b);
            if (op == "!=") return builder.CreateFCmpONE(a,b);
            if (op == "<") return builder.CreateFCmpOLT(a,b);
            if (op == "<=") return builder.CreateFCmpOLE(a,b);
            if (op == ">") return builder.CreateFCmpOGT(a,b);
            return builder.CreateFCmpOGE(a,b);
        }
        if (op == "==") return builder.CreateICmpEQ(a,b);
        if (op == "!=") return builder.CreateICmpNE(a,b);
        if (op == "<") return builder.CreateICmpSLT(a,b);
        if (op == "<=") return builder.CreateICmpSLE(a,b);
        if (op == ">") return builder.CreateICmpSGT(a,b);
        return builder.CreateICmpSGE(a,b);
    }
    void store(const string &name, llvm::Value *result) {
        if (name.find('[') == string::npos && !find(name))
            new_variable(name, result->getType());
        builder.CreateStore(result, place(name, true));
    }
    void input(const string &type, const string &name) {
        llvm::Type *target_type = type_of(type);
        if (!find(name) && name.find('[') == string::npos) new_variable(name, target_type);
        llvm::Value *destination = place(name);
        string format = type == "int" ? "%ld" : type == "float" ? "%lf" :
                        type == "char" ? " %c" : type == "bool" ? "%d" : "%255s";
        if (type == "bool") destination = builder.CreateAlloca(builder.getInt32Ty());
        if (type == "string") {
            auto *buffer_type = llvm::ArrayType::get(builder.getInt8Ty(), 256);
            auto *buffer = builder.CreateAlloca(buffer_type);
            llvm::Value *pointer = builder.CreateInBoundsGEP(buffer_type, buffer,
                                         {builder.getInt64(0), builder.getInt64(0)});
            builder.CreateStore(pointer, destination);
            destination = pointer;
        }
        builder.CreateCall(external("scanf", builder.getInt32Ty(), {type_of("string")}, true),
                           {builder.CreateGlobalStringPtr(format), destination});
        if (type == "bool") {
            llvm::Value *read = builder.CreateLoad(builder.getInt32Ty(), destination);
            builder.CreateStore(builder.CreateICmpNE(read, builder.getInt32(0)), place(name));
        }
        if (name.find('[') != string::npos) place(name, true);
    }
    void output(const string &type, const string &name) {
        llvm::Value *item = value(name);
        string format = type == "int" ? "%ld\n" : type == "float" ? "%f\n" :
                        type == "char" ? "%c\n" : type == "bool" ? "%d\n" : "%s\n";
        if (type == "char" || type == "bool") item = builder.CreateZExt(item, builder.getInt32Ty());
        builder.CreateCall(external("printf", builder.getInt32Ty(), {type_of("string")}, true),
                           {builder.CreateGlobalStringPtr(format), item});
    }
    void instruction(const string &line) {
        if (line.back() == ':') {
            auto *target = label(line.substr(0, line.size() - 1));
            branch_if_open(target);
            builder.SetInsertPoint(target);
            return;
        }
        if (builder.GetInsertBlock()->getTerminator()) return;
        if (starts(line, "arg ")) return;
        if (starts(line, "declare ")) {
            size_t space = line.find(' ', 8);
            string type = line.substr(8, space - 8);
            string name = line.substr(space + 1);
            size_t bracket = name.find('[');
            long size = 0;
            if (bracket != string::npos) {
                size = strtol(name.substr(bracket + 1).c_str(), nullptr, 10);
                name = name.substr(0, bracket);
            }
            new_variable(name, type_of(type), size);
        } else if (starts(line, "bounds_check ")) {
            string args = line.substr(13);
            size_t comma = args.find(',');
            llvm::Value *index = value(args.substr(0, comma));
            llvm::Value *size = value(trim(args.substr(comma + 1)));
            require_true(builder.CreateICmpULT(index, size));
        } else if (starts(line, "init_check ")) {
            string item = line.substr(11);
            size_t bracket = item.find('[');
            Variable *variable = find(item.substr(0, bracket));
            llvm::Value *index = value(item.substr(bracket + 1, item.size() - bracket - 2));
            require_true(builder.CreateLoad(builder.getInt1Ty(), flag_address(variable, index)));
        } else if (starts(line, "param ")) {
            parameters.push_back(value(line.substr(6)));
        } else if (starts(line, "read ") || starts(line, "print ")) {
            bool reading = starts(line, "read ");
            size_t first = reading ? 5 : 6;
            size_t space = line.find(' ', first);
            string type = line.substr(first, space - first);
            string name = line.substr(space + 1);
            if (reading) input(type, name);
            else output(type, name);
        } else if (starts(line, "return ")) {
            builder.CreateRet(value(line.substr(7)));
        } else if (line == "halt") {
            builder.CreateRet(builder.getInt32(0));
        } else if (starts(line, "goto ")) {
            builder.CreateBr(label(line.substr(5)));
        } else if (starts(line, "if ")) {
            string body = line.substr(3);
            size_t at = body.rfind(" goto ");
            llvm::Value *test = expression(body.substr(0, at));
            if (!test->getType()->isIntegerTy(1))
                test = builder.CreateICmpNE(test, llvm::Constant::getNullValue(test->getType()));
            auto *next = llvm::BasicBlock::Create(context,
                               "next" + to_string(++branch_number), function);
            builder.CreateCondBr(test, label(body.substr(at + 6)), next);
            builder.SetInsertPoint(next);
        } else {
            size_t equal = line.find(" = ");
            if (equal != string::npos)
                store(line.substr(0, equal), expression(line.substr(equal + 3)));
        }
    }
    vector<FunctionPart> functions(const vector<string> &tac) {
        vector<FunctionPart> result;
        for (size_t i = 0; i < tac.size(); ++i) {
            if (!starts(tac[i], "func ")) continue;
            size_t arrow = tac[i].find(" -> ");
            FunctionPart part;
            part.name = tac[i].substr(5, arrow - 5);
            part.result = tac[i].substr(arrow + 4, tac[i].size() - arrow - 5);
            part.first = i + 1;
            size_t end = part.first;
            while (end < tac.size() && tac[end] != "endfunc") {
                if (starts(tac[end], "arg ")) part.arguments.push_back(tac[end]);
                ++end;
            }
            part.last = end;
            result.push_back(part);
            i = end;
        }
        return result;
    }
    void declare_functions(const vector<FunctionPart> &parts) {
        for (const FunctionPart &part : parts) {
            vector<llvm::Type *> args;
            for (const string &line : part.arguments) {
                size_t space = line.find(' ', 4);
                args.push_back(type_of(line.substr(4, space - 4)));
            }
            llvm::Type *result = part.name == "main" ? builder.getInt32Ty() : type_of(part.result);
            llvm::Function::Create(llvm::FunctionType::get(result, args, false),
                                   llvm::Function::ExternalLinkage, part.name, module);
        }
    }
    void function_body(const vector<string> &tac, const FunctionPart &part) {
        function = module.getFunction(part.name);
        variables.clear();
        labels.clear();
        parameters.clear();
        builder.SetInsertPoint(llvm::BasicBlock::Create(context, "entry", function));
        auto arg = function->arg_begin();
        for (const string &line : part.arguments) {
            size_t space = line.find(' ', 4);
            string name = line.substr(space + 1);
            new_variable(name, type_of(line.substr(4, space - 4)));
            builder.CreateStore(&*arg, find(name)->slot);
            ++arg;
        }
        for (size_t i = part.first; i < part.last; ++i)
            if (tac[i].back() == ':')
                labels.push_back({tac[i].substr(0, tac[i].size() - 1),
                                  llvm::BasicBlock::Create(context,
                                      tac[i].substr(0, tac[i].size() - 1), function)});
        for (size_t i = part.first; i < part.last; ++i) instruction(tac[i]);
        if (!builder.GetInsertBlock()->getTerminator()) builder.CreateUnreachable();
    }
public:
    LlvmGenerator() : module("Interlace TAC", context), builder(context) {}
    bool generate(const vector<string> &tac, const char *path) {
        vector<FunctionPart> parts = functions(tac);
        declare_functions(parts);
        for (const FunctionPart &part : parts) function_body(tac, part);
        if (llvm::verifyModule(module, &llvm::errs())) return false;
        error_code error;
        llvm::raw_fd_ostream output(path, error, llvm::sys::fs::OF_Text);
        if (error) { cerr << "Cannot write LLVM IR: " << error.message() << '\n'; return false; }
        module.print(output, nullptr);
        cout << "LLVM IR translated from TAC: " << path << '\n';
        return true;
    }
};

bool generate_llvm_ir(const vector<string> &tac, const char *output_file) {
    return LlvmGenerator().generate(tac, output_file);
}
