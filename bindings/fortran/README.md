# SymC++ Fortran binding

Fortran 2008 binding over the shared SymC++ C ABI using `iso_c_binding`.

## Build and test

Build the C shared library first, then:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_TESTS=OFF
cmake --build build --target symcpp_c_shared

cmake -S bindings/fortran -B bindings/fortran/build -G Ninja \
  -DSYMCPP_LIB_DIR="$PWD/build"
cmake --build bindings/fortran/build
ctest --test-dir bindings/fortran/build --output-on-failure
```

`SYMCPP_LIB_DIR` defaults to `<repo>/build`. A Fortran 2008 compiler (gfortran
9+) and the shared library at runtime are required.

## API

The module is named `symcpp`. `sym_expr_t` owns a `sym_expr_t` C handle and
provides type-bound `str()`, `srepr()`, `latex()`, `evalf(n)`, `expand()` and
`free()`; module procedures mirror the C ABI: constructors (`sym_symbol`,
`sym_integer`, `sym_rational`, `sym_pi`, `sym_exp1`, ...), arithmetic
(`sym_add`, `sym_mul`, `sym_pow`, `sym_div`, `sym_neg`), parsing
(`sym_sympify`, `sym_parse_expr`, `sym_parse_expr_ex` with
`sym_parse_implicit`/`sym_parse_convert_xor`/`sym_parse_rational`), evaluation
and expansion (`sym_evalf`, `sym_expand`, `sym_expand_with_options` with
`sym_expand_options_t`, `sym_expand_mul`, `sym_expand_power_exp`,
`sym_expand_func`), printing and assumptions (`sym_assumption`, returning
`sym_true`/`sym_false`/`sym_unknown`).

Every fallible call updates `sym_status()` (0 on success, C ABI status
otherwise) and `sym_error_message()`. On error, expression-returning functions
return a null handle; check `sym_status()` before using results. Handles must
be released with `sym_free` (or the type-bound `%free()`); string results are
allocated Fortran strings, so no manual string cleanup is needed. SymC++ is
not thread-safe internally; call from one thread at a time.
