# Interlace Compiler

A complete seven-phase compiler for **Interlace**, a small statically typed language that blends **C++-style syntax** — explicit type declarations, braces, and semicolons — with **Python-inspired keywords** such as `def`, `#` comments, and `and` / `or` / `not`.

Built with Flex, Bison, C++17, and LLVM 18 as a university compiler-construction semester project.

## Compiler pipeline

```text
Interlace source
      │
      ▼
Flex scanner          (Phase 2)
      │  tokens
      ▼
Bison parser + AST    (Phase 3)
      │
      ▼
Semantic analysis     (Phase 4)
      │  checked, typed AST
      ▼
TAC → LLVM IR         (Phase 5)
      │
      ▼
Optimization          (Phase 6)
      │  DAG-optimized TAC + optimized LLVM IR
      ▼
Target code           (Phase 7)
      ├─ custom 4-register target + simulator
      └─ native x86-64 assembly via llc-18
```

## Language at a glance

- **Types:** `int`, `float`, `char`, `string`, `bool`
- **Declarations:** `int n;`, `int n = 20;`, `int values[3] = [1, 2, 3];`
- **Statements:** assignment, `if` / `else`, `switch` / `case` / `default`, `for`, `while`, `do`-`while`
- **Functions:** `def name(type param) -> type { ... }`
- **I/O:** `read(variable_or_element);`, `print(expression);`
- **Operators:** `+ - * / %`, `== != < <= > >=`, `and`, `or`, `not`, unary `-`
- **Comments:** `#` to end of line
- **Rules:** variables must be initialized before read; conditions must be `bool`; arrays are fixed-size and zero-indexed; `switch` requires a `default`

Example:

```text
def eligible(int age) -> bool {
    return age >= 18;
}

main {
    int age;
    read(age);

    if (eligible(age) and not (age > 65)) {
        print("Eligible");
    } else {
        print("Outside the age range");
    }
}
```

## Repository layout

```text
.
├── Phase 2/                 Flex scanner
│   └── lexer.l
├── Phase 3/                 Bison parser and parsing demonstrations
│   ├── parser.y
│   └── parsing_lab.cpp      recursive descent, LL(1), LR(0)/SLR/CLR/LALR
├── Phase 4/                 Semantic analysis
│   ├── semantic.h
│   └── semantic.cpp
├── Phase 5/                 TAC and LLVM IR generation
│   ├── tac.h / tac.cpp
│   └── llvm_ir.h / llvm_ir.cpp
├── Phase 6/                 Optimization and CFG reporting
│   ├── dag_opt.cpp
│   └── cfg_report.cpp
├── Phase 7/                 Custom target code generation
│   ├── target.cpp
│   └── simulator.cpp
├── docs/                    Phase documentation and language specification
├── sample test/             Example programs, simple to advanced
├── phases.sh                Phase-by-phase build/run driver
└── run                      One-command compile and execute
```

## Requirements

- Linux with Flex, Bison, `g++` (C++17), and LLVM 18
- `llvm-config-18`, `opt-18`, and `llc-18` available on `PATH`

> **Assumption:** If you are using WSL, open the WSL terminal first and run all commands from there.

On Ubuntu:

```bash
sudo apt install flex bison g++ llvm-18 llvm-18-dev
```

## Quick start

```bash
git clone https://github.com/MHassan05/interlace-compiler.git
cd interlace-compiler

# Compile and run a program
./run "sample test/01_hello.il"

# Programs that use read() accept an input file
./run "sample test/14_interactive.il" "sample test/14_interactive.in"
```

If the scripts are not executable after cloning:

```bash
chmod +x phases.sh run
```

With an input file, `run` executes both the custom target simulator and the native x86-64 binary, compares their outputs, and prints the result. Without an input file, it runs the native binary directly.

## Phase-by-phase usage

```bash
# Phase 1 — language specification (documentation only)
./phases.sh 1

# Phase 2 — print scanner tokens
./phases.sh 2 "sample test/01_hello.il"

# Phase 3 — parsing demonstrations
./phases.sh 3 --stats
./phases.sh 3 --sets
./phases.sh 3 --ll1-table
./phases.sh 3 --rd   "sample test/01_hello.il"
./phases.sh 3 --ll1  "sample test/01_hello.il"
./phases.sh 3 --slr  "sample test/01_hello.il"
./phases.sh 3 --clr  "sample test/01_hello.il"
./phases.sh 3 --lalr "sample test/01_hello.il"

# Phase 4 — semantic analysis
./phases.sh 4 "sample test/13_advanced.il"

# Phase 5 — TAC and LLVM IR generation
./phases.sh 5 "sample test/13_advanced.il"

# Phase 6 — optimization snapshots and CFG report
./phases.sh 6 "sample test/13_advanced.il"

# Phase 7 — custom target code, simulator, and native executable
./phases.sh 7 "sample test/13_advanced.il"
```

Running these commands writes generated files to `build/`.

## Sample programs

The `sample test/` directory contains one program per file, ordered from simple to advanced:

| File | Concepts |
| --- | --- |
| `01_hello.il` | `print`, string and integer literals |
| `02_arithmetic.il` | arithmetic operators, unary minus, int-to-float promotion |
| `03_types.il` | all five primitive types |
| `04_if_else.il` | conditionals, comparisons, logical operators |
| `05_loops.il` | `while`, `do`-`while`, `for` |
| `06_arrays.il` | array initialization, indexed reads and writes |
| `07_functions.il` | parameters, return values, call-site promotion |
| `08_recursion.il` | recursive factorial and Fibonacci |
| `09_switch.il` | `switch` with `int`, negative, and `char` selectors |
| `10_strings_chars.il` | strings, characters, escapes, string equality |
| `11_boolean_logic.il` | boolean parameters and `and` / `or` / `not` |
| `12_scopes.il` | nested scopes and shadowing |
| `13_advanced.il` | arrays, functions, loops, `switch`, and floats combined |
| `14_interactive.il` | `read()`, plus `14_interactive.in` as sample input |

## Documentation

Detailed phase documentation is in [`docs/`](docs/), with the complete report in [`docs/Complete Compiler Documentation.docx`](docs/Complete%20Compiler%20Documentation.docx). The language specification and grammar are covered in Phase 1.

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE) for details.

## Notes

- The target machine is a teaching model with four registers; the reported instruction cost is a comparison metric, not a claim of optimal code generation.
- This project was developed for the CS4031 Compiler Construction semester project.

## Contributors

- [Hamza-s2004](https://github.com/Hamza-s2004)
- [znlaig](https://github.com/znlaig)
