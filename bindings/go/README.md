# SymC++ Go binding

Go module `github.com/Cream-CN/symcpp/bindings/go` (`package symcpp`): a cgo
wrapper around the SymC++ shared C ABI.

The module is self-contained for compilation: the public C header is vendored
at `include/symcpp/symcpp.h` and the copy of `LICENSE` is at the module root,
so `go get` only needs the native shared library (`libsymcpp_c.so`,
`libsymcpp_c.dylib`, or `symcpp_c.dll` / `libsymcpp_c.dll`) at link and run
time.

## Build and test in this repository

From the repository root, build the native shared library, then run Go with
CGO enabled and the link/loader paths pointing at the build directory:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_TESTS=OFF
cmake --build build --target symcpp_c_shared

cd bindings/go
CGO_ENABLED=1 \
CGO_LDFLAGS="-L$PWD/../../build" \
LD_LIBRARY_PATH="$PWD/../../build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
go test -v ./...
go vet ./...
```

Or from the repository root in one command:

```bash
(cd bindings/go && CGO_ENABLED=1 CGO_LDFLAGS="-L$PWD/../../build" \
  LD_LIBRARY_PATH="$PWD/../../build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  go test -v ./...)
```

The example can be run the same way:

```bash
cd bindings/go
CGO_ENABLED=1 CGO_LDFLAGS="-L$PWD/../../build" \
  LD_LIBRARY_PATH="$PWD/../../build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  go run ./examples/basic
```

The cgo directives only declare `-I${SRCDIR}/include` and `-lsymcpp_c`; they
do not hardcode any repository-relative build directory. Point cgo at the
native library directory with `CGO_LDFLAGS` (or `CGO_CFLAGS`/`CGO_LDFLAGS`
together if you also want another header search path), and configure the
runtime loader path:

- Linux: `LD_LIBRARY_PATH=/path/to/lib`
- macOS: `DYLD_LIBRARY_PATH=/path/to/lib`
- Windows (MinGW/cgo): `PATH` containing the DLL, plus `CGO_LDFLAGS` pointing
  at the directory containing the import library/`symcpp_c.lib`

## Use as a module (`go get`)

```bash
go get github.com/Cream-CN/symcpp/bindings/go@v0.1.0
```

```go
import symcpp "github.com/Cream-CN/symcpp/bindings/go"
```

The native shared library is not compiled by `go get`. Build it from the
SymC++ repository (`cmake --build build --target symcpp_c_shared`) or install
it through your package manager, then make sure both link-time and run-time
paths are visible as shown above. `CGO_ENABLED=1` and a C compiler are
required.

### Versions and tags

This module stays in the current repository under `bindings/go` (it is a
nested Go module). Because the module path is
`github.com/Cream-CN/symcpp/bindings/go`, release tags must use the
subdirectory prefix:

```bash
# after the release commit is on the protected branch
git tag bindings/go/v0.1.0
git push origin bindings/go/v0.1.0
```

Users then request `@v0.1.0` for this module. For a future major version v2+,
Go's semantic import versioning requires changing the module path to end in
`/v2` (and the directory/tag layout accordingly).

Check what the public Go proxy sees:

```bash
GOPROXY=https://proxy.golang.org,direct \
  go list -m -versions github.com/Cream-CN/symcpp/bindings/go
```

The documentation page is
`https://pkg.go.dev/github.com/Cream-CN/symcpp/bindings/go`.

Tag creation for `bindings/go/v*` is intended to be protected by a repository
ruleset/tag protection rule so only the repository owner can publish versions.
Do not create release tags before that protection is configured.

### Keeping vendored files in sync

`include/symcpp/symcpp.h` is a verbatim copy of the repository's
`include/symcpp/symcpp.h`, and `LICENSE` is a copy of the repository root
`LICENSE` (so the Go module zip and `pkg.go.dev` carry the license). CI checks
both with `cmp`; update the copies whenever the public C header or license
changes:

```bash
cp ../../include/symcpp/symcpp.h include/symcpp/symcpp.h
cp ../../LICENSE LICENSE
```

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
