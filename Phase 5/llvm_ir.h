#ifndef LLVM_IR_H
#define LLVM_IR_H

#include <string>
#include <vector>

bool generate_llvm_ir(const std::vector<std::string> &tac, const char *output_file);

#endif
