# SymC++ Go binding

cgo wrapper around the SymC++ shared C ABI.

## Build and test

From the repository root, build the shared library, then run Go with CGO
enabled and library discovery paths configured:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_TESTS=OFF
cmake --build build --target symcpp_c_shared

CGO_ENABLED=1 \
LD_LIBRARY_PATH="$PWD/build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
go test ./bindings/go/...
```

If the library lives elsewhere, put `-L<dir>` in `CGO_LDFLAGS` and the
directory in the loader path (`LD_LIBRARY_PATH` on Linux, `DYLD_LIBRARY_PATH`
on macOS, `PATH` on Windows). The package compiles with `-I../../include` and
`-L../../build` relative to the binding directory; cgo also honors
`CGO_CFLAGS` / `CGO_LDFLAGS` overrides.

## API

- `Expr` owns a `sym_expr_t` handle and has a finalizer as safety net; call
  `Close()` for deterministic cleanup.
- Constructors and arithmetic: `Symbol`, `Integer`, `Rational`,
  `ImaginaryUnit`, `Exp1`, `Pi`, `Zoo`, `Exp`, `Log`, `Factorial`, ..., `Add`,
  `Mul`, `Pow`, plus `Add`, `Sub`, `Mul`, `Div`, `Neg` methods.
- Parsing/printing: `Sympify`, `ParseExpr`, `ParseExprEx`, `Str`, `SRepr`,
  `Latex`.
- `Evalf`, `Expand`, `ExpandWithOptions`, `ExpandMul`, `ExpandPowerExp`,
  `ExpandFunc`, `Assumption` (returns `TriState`).
- Boolean logic constructors/conversions and number theory helpers
  (`Prime`, `IsPrime`, `FactorInt`, `Divisors`, `Totient`, `Mobius`, `CRT`,
  residue symbols).

All failures return a `*symcpp.Error` carrying the C ABI status and message.
SymC++ is not thread-safe internally; serialize calls if using multiple
goroutines.
