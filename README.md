# Monolithic Lambda Calculus REPL & Script Interpreter

A high-performance, monolithic Lambda Calculus interpreter written from scratch in pure C. This engine features an interactive Readline-like REPL architecture, an isolated batch script loader, and a flexible bitmask configuration pipeline for reduction modes.

## 🔥 Features

- **Interactive $\alpha$-Conversion**: Dynamic runtime binding conflict resolution. When name collision occurs during substitution, it prompts the user in real-time via a custom console buffer.
- **Isolated Heap Script Loader**: Safely reads and evaluates standalone `.lam` program scripts with single-line (`//`) and multi-line (`/* */`) C-style comments without stressing the stack memory.
- **Bitmask Reduction Engine**: Granular runtime execution pipeline management powered by bitwise positions:
  - `P_BETA`  (1 << 0) — Beta Reduction
  - `P_ETA`   (1 << 1) — Eta Reduction
  - `P_DELTA` (1 << 2) — Delta Macro Expansion
- **AST Depth Tracker**: Tracks and reports maximum abstract syntax tree node compilation and evaluation depth for performance profiling.
- **Macro Persistence Layer**: Built-in macro storage subsystem backed by local environment tables and external `macros.db` snapshots.

## 🛠️ Compilation & Usage

Ensure you are using `MSYS2` / `MinGW-w64` toolchain. To compile the executable:

```bash
make clean && make
```

### Running Interactive REPL Mode
```bash
./build/linterp --all
```

### Running Batch Script Mode
```bash
INTERACTIVE_ALPHA=1 REDUCTION_MASK=7 ./build/linterp ./test.lam
```

## 📐 Project Architecture

- `src/main.c`: Shell entry-point, custom console line editing buffer loops, configuration bitmasks, and file IO stream decoders.
- `src/lambda.c`: Lexer tokenization buffers, recursive AST parsers, $\beta/\eta/\Delta$-reduction graph nodes management algorithms.
- `src/lambda.h`: Monolithic types alignments definitions and strict modules function footprints.
