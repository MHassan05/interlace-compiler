#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"

# Usage: bash phases.sh PHASE [program.il]
phase="${1:-}"
program="${2:-tests/valid.txt}"
llvm_config="${LLVM_CONFIG:-llvm-config-18}"
opt_tool="${OPT:-opt-18}"
llc_tool="${LLC:-llc-18}"
mkdir -p build

build_compiler() {
  bison -d -o build/parser.tab.c "Phase 3/parser.y"
  flex -o build/lex.yy.c "Phase 2/lexer.l"
  g++ -std=c++17 -Ibuild -I"Phase 4" -I"Phase 5" -DPARSER_MODE \
    $("$llvm_config" --cxxflags) -x c++ \
    -o build/parser build/parser.tab.c build/lex.yy.c "Phase 4/semantic.cpp" \
    "Phase 5/tac.cpp" "Phase 5/llvm_ir.cpp" -x none \
    $("$llvm_config" --ldflags --system-libs --libs core)
}

compile_program() {
  build_compiler
  ./build/parser "$program"
}

optimize_program() {
  # Phase 6: optimize TAC locally and LLVM IR pass by pass.
  g++ -std=c++17 "Phase 6/dag_opt.cpp" -o build/dag_opt
  ./build/dag_opt build/interlace.tac build/interlace.dag.tac
  "$opt_tool" -S -passes=instcombine build/interlace.ll -o build/interlace.fold.ll
  "$opt_tool" -S -passes=sccp build/interlace.fold.ll -o build/interlace.propagated.ll
  "$opt_tool" -S -passes=gvn build/interlace.propagated.ll -o build/interlace.cse.ll
  "$opt_tool" -S -passes=dce build/interlace.cse.ll -o build/interlace.local.ll
  "$opt_tool" -S -passes='default<O2>' build/interlace.local.ll -o build/interlace.optimized.ll
  "$llc_tool" -O0 build/interlace.ll -o build/interlace.O0.s
  "$llc_tool" -O2 build/interlace.optimized.ll -o build/interlace.O2.s
  g++ -std=c++17 $("$llvm_config" --cxxflags) "Phase 6/cfg_report.cpp" \
    -o build/cfg_report $("$llvm_config" --ldflags --system-libs --libs core irreader)
  ./build/cfg_report build/interlace.ll build/interlace.fold.ll \
    build/interlace.propagated.ll build/interlace.cse.ll \
    build/interlace.local.ll build/interlace.optimized.ll build/phase6_cfg_report.txt
}

target_program() {
  # Phase 7: custom target machine and executable LLVM target.
  g++ -std=c++17 "Phase 7/target.cpp" -o build/target_generator
  g++ -std=c++17 "Phase 7/simulator.cpp" -o build/target_simulator
  ./build/target_generator build/interlace.dag.tac build/interlace.target build/phase7_cost.txt
  "$llc_tool" -O2 build/interlace.optimized.ll -o build/interlace.final.s
  g++ -no-pie build/interlace.final.s -o build/interlace.final
}

case "$phase" in
  1)
    # Phase 1 is the language specification, not an executable program.
    echo "Read docs/Phase 1 - Language Specification.docx"
    ;;
  2)
    # Phase 2: show scanner tokens for a source file.
    flex -o build/lex.yy.c "Phase 2/lexer.l"
    g++ -std=c++17 -x c++ build/lex.yy.c -o build/lexer
    ./build/lexer "$program"
    ;;
  3)
    # Phase 3: parser demonstrations, e.g. bash phases.sh 3 --stats.
    bison -d -o build/parser.tab.c "Phase 3/parser.y"
    flex -o build/lex.yy.c "Phase 2/lexer.l"
    g++ -std=c++17 -Ibuild -I"Phase 4" -DPARSER_MODE -x c++ \
      -o build/parsing_lab "Phase 3/parsing_lab.cpp" build/lex.yy.c "Phase 4/semantic.cpp"
    if [ $# -eq 1 ]; then
      ./build/parsing_lab --stats
    else
      shift
      ./build/parsing_lab "$@"
    fi
    ;;
  4|5)
    # Phase 4 checks semantics; Phase 5 emits TAC and LLVM IR.
    compile_program
    ;;
  6)
    compile_program
    optimize_program
    ;;
  7)
    compile_program
    optimize_program
    target_program
    ;;
  *)
    echo "Usage: bash phases.sh PHASE [program.il]" >&2
    echo "PHASE is 1, 2, 3, 4, 5, 6, or 7." >&2
    exit 1
    ;;
esac
