# SymC++ Rust binding

Safe RAII wrapper around the SymC++ shared C ABI.

## Build and test

Build the shared library from the repository root, then run Cargo with
`SYMCPP_LIB_DIR` pointing at the directory containing `libsymcpp_c.so` /
`libsymcpp_c.dll`:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_TESTS=OFF
cmake --build build --target symcpp_c_shared

# Linux/macOS
SYMCPP_LIB_DIR="$PWD/build" cargo test --manifest-path bindings/rust/Cargo.toml
SYMCPP_LIB_DIR="$PWD/build" cargo run --manifest-path bindings/rust/Cargo.toml --example basic

# Windows (PowerShell)
$env:SYMCPP_LIB_DIR = "$PWD\build"
$env:PATH = "$PWD\build;$env:PATH"
cargo test --manifest-path bindings/rust/Cargo.toml
```

`SYMCPP_LIBRARY` can instead point directly at the shared library file.
`build.rs` links dynamically against `symcpp_c` and searches the directory
given by either variable (falling back to `../../build` relative to the crate).
On Linux run tests with `LD_LIBRARY_PATH="$PWD/build"` so the loader can find
`libsymcpp_c.so`; on Windows add `build` to `PATH`.

## API

- `Expr`: `symbol`, `integer`, `rational`, `imaginary_unit`, `exp1`, `pi`,
  `zoo`, `exp`, `log`, `factorial`, `subfactorial`, `factorial2`,
  `rising_factorial`, `falling_factorial`, `binomial`, `add_all`, `mul_all`,
  fallible arithmetic methods (`add`, `sub`, `mul`, `div`, `neg`, `pow`),
  `evalf`, `expand`, `expand_with(&ExpandOptions)`, `expand_*`, `sympify`,
  `parse_expr`, `parse_expr_ex`, `to_str`, `srepr`, `latex`, `assumption`.
- `logic`: boolean constructors, predicates, NNF/CNF/DNF/ANF conversions and
  `simplify_logic`.
- `ntheory`: prime generation, `factorint`, `divisors`, `totient`, `mobius`,
  `crt`, residue symbols.
- `ExpandOptions` mirrors the C struct with SymPy-compatible defaults.

Every handle is freed in `Drop`; failures return `SymError { status, message }`.
The binding intentionally does not implement `Send`/`Sync` because SymC++ is
single-threaded unless the caller serializes calls.
