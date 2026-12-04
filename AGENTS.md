# Repository Guidelines

## Project Structure & Module Organization

This is a C++23 compiler project for the Cerasus language (namespace `avium`)
with a separate C17 runtime library.

- `src/`: production compiler code. Core modules are `lexeme.*`, `scanner.*`,
  `parser.*`, `ast.hxx`, `diagnostics.*`, `symbols.*`, `semantic.*`,
  `nameanalysis.cxx`, `typechecking.cxx`, `astlisp.*`, `ircodegen.*`,
  `runtimeabi.*`, and the driver in `main.cxx`.
- `runtime/`: standalone C17 static library `avium-runtime`. Public C ABI
  headers are in `runtime/include/`, implementations in `runtime/src/`, and
  C ABI tests in `runtime/tests/`.
- `tests/`: Catch2 v3 unit tests, plus the C ABI probe. CMake builds one
  `build/tests/prunus-tests` executable and one
  `build/runtime/tests/avium-runtime-tests` executable.
- `specs/`: formal language and syntax descriptions plus numbered per-module
  implementation specs (`specs/README.md` is the index). `00-language.md` and
  `99-syntax.md` are the source of truth for language rules.
- `book/`: book sources. `book/ch03-compiler.md` is currently a writing plan,
  and `book/ch08-running.md` / `book/ch09-projects.md` are still stubs.
- `examples/`: runnable `.bas` examples. Some are intentionally invalid
  semantic examples, so not every file should compile or run.
- `experiments/`: standalone LLVM experiments, not part of the production
  build.
- Planning documents: `work-plan.md`, `ir-codegen-plan.md`, and
  `runtime/design.md`.

## Build, Test, and Development Commands

Requirements: CMake 4.2+, C++23 and C17 compilers, LLVM 23.x development
headers, and Catch2 v3.

Configure and build from a disposable build directory:

```sh
cmake -S . -B build
cmake --build build
```

Run the complete test suite with:

```sh
ctest --test-dir build --output-on-failure
```

The default executable is `build/prunus`. On success it prints LLVM IR for
the input program; the code generator is still incomplete, so only a subset
of valid programs currently reach IR output.

Formatting check:

```sh
clang-format --dry-run --Werror src/*.cxx src/*.hxx tests/*.cxx tests/*.hxx \
    runtime/src/*.c runtime/src/*.h runtime/include/*.h
```

## Coding Style & Naming Conventions

Use C++23 for `src/` and `tests/`, and C17 for `runtime/`. Format every C/C++
source or header with the repository's `_clang-format` file.

Use four spaces, no tabs; classes and public types use `PascalCase`, methods
and variables use `camelCase`, and private data members use a leading
underscore (for example, `_line`). Keep C++ code in the `avium` namespace.
Never split a code statement or declaration across multiple lines merely
because it is long. Preserve long lines; use a multiline layout only when the
code's structure, rather than its length, requires it.

Runtime public functions use the `avium_` prefix and the C ABI declared in
`runtime/include/*.h`. Any public ABI change must also update `RuntimeAbi` and
the C/LLVM ABI integration test.

## Testing Guidelines

Add or update Catch2 v3 tests under `tests/` when changing behavior. Name test
files after the module (`ast_test.cxx`, `scanner_test.cxx`) and group cases with
tags such as `[scanner]`. Every test should be deterministic and pass through
CTest before submission; no separate coverage threshold is currently defined.

Keep runtime C tests in `runtime/tests/` and register them in
`runtime/tests/CMakeLists.txt`. Codegen tests should verify the generated
module with `llvm::verifyModule` and check structural properties rather than
large IR snapshots. The parser example test only checks that bundled examples
follow the grammar; semantic validity is a separate concern. For runtime
ownership work, configure a sanitizer build with
`-DAVIUM_SANITIZE=address,undefined` and run the `avium.runtime.*` tests.

## Commit & Pull Request Guidelines

Existing history uses short, focused commit subjects, including Armenian
descriptions. Follow the same practice: describe one change in the imperative
or concise present tense and avoid unrelated cleanup. Pull requests should
explain the behavior change, identify affected modules, list validation
commands (especially `ctest`), and include relevant specification updates.

## Architecture Notes

The pipeline is lexeme scanning → parsing → AST → semantic analysis →
LLVM IR generation → runtime linking/execution.

- The AST is built by the parser and is effectively immutable afterward.
- Name resolution and type checking write their results to `SymbolTable` and
  `SemanticModel`, keyed by `SymbolId` and `NodeId`; they do not add fields to
  AST nodes.
- The frontend/backend boundary is `Program` + `SymbolTable` +
  `SemanticModel`. Codegen must not repeat name lookup or type checking.
- Codegen failures are internal compiler errors returned as
  `std::expected<..., Error>`; language errors are reported through
  `Diagnostics`.
- `runtime/` is a separate C library. `TEXT` is passed by pointer at the ABI
  boundary, ownership rules are explicit, and arrays are borrowed
  descriptors. Keep `runtime/include/*.h`, `RuntimeAbi`, and codegen in sync.
- Keep lexical rules aligned with `specs/00-language.md` and syntax aligned with
  `specs/99-syntax.md`; scanner errors are represented as `Token::None` and
  parser/semantic errors are collected by `Diagnostics`.
- Codegen currently supports scalar statement/expression lowering,
  `IF`/`ELSEIF`/`ELSE`, `WHILE`, `FOR`, and scalar user `CALL`/`Apply`
  (including forward, recursive, and mutual calls); `TEXT`, arrays, and
  builtins are still being implemented.
