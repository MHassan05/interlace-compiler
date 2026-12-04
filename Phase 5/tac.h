#ifndef TAC_H
#define TAC_H

#include "semantic.h"
#include <string>
#include <vector>

std::vector<std::string> generate_tac(const Ast *program);

#endif
