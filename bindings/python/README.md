# SymC++ Python binding

Pure `ctypes` binding to the SymC++ shared C ABI (`libsymcpp_c.so` /
`libsymcpp_c.dylib` / `libsymcpp_c.dll` on MinGW or `symcpp_c.dll` on MSVC),
with no third-party runtime dependency.

## Build the native library

From the repository root:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_TESTS=OFF
cmake --build build --target symcpp_c_shared
```

## Install

From PyPI (the wheel contains the pure-Python binding; the native shared
library is still required at runtime and can be built from this repository or
taken from a SymC++ release):

```bash
pip install symcpp
```

From a checkout:

```bash
pip install ./bindings/python
```

## Use

Point the loader at the shared library through `SYMCPP_LIBRARY` (exact file)
or `SYMCPP_LIB_DIR` (directory), and add `bindings/python/src` to
`PYTHONPATH` (or use the installed package):

```bash
SYMCPP_LIB_DIR=build PYTHONPATH=bindings/python/src python bindings/python/examples/basic.py
```

```python
import symcpp

x = symcpp.Symbol("x")
e = (x + 1) ** 2
print(symcpp.expand(e))        # x**2 + 2*x + 1
print(e.latex())
print(symcpp.pi().evalf(20))
print(symcpp.ntheory.factorint(360))   # {2: 3, 3: 2, 5: 1}

p = symcpp.Poly.from_expr(x**2 - 1, ["x"])
q = symcpp.Poly.from_expr(x - 1, ["x"])
print(p.div(q))                # (Poly(x + 1, ...), Poly(0, ...))
```

## Modules

- `symcpp` / `symcpp.expr`: `Expr`, constructors (`Symbol`, `Integer`,
  `Rational`, `I`, `E`, `pi`, `zoo`), arithmetic operators, `sympify`,
  `parse_expr`, `evalf`, `expand` and `expand_*`, `assumption`.
- `symcpp.logic`: boolean constructors, NNF/CNF/DNF/ANF conversions,
  truth tables, minterm/maxterm/monomial and simplification helpers.
- `symcpp.ntheory`: prime generation, factorization, divisor functions,
  CRT/congruences, residues/primitive roots, digits.
- `symcpp.polys`: `Poly` over ZZ/QQ with arithmetic, division, gcd/lcm,
  derivatives, evaluation, homogenization, square-free part, resultants.

Handles are owned by their Python objects and freed deterministically when the
object is garbage-collected (or when its `__del__` runs). Errors are raised as
`symcpp.SymCppError` carrying the C ABI status code and message.

## Test

```bash
SYMCPP_LIB_DIR=build PYTHONPATH=bindings/python/src python -m unittest discover -s bindings/python/tests -v
```

## Release

PyPI releases are published only by the repository owner through PyPI Trusted
Publishing (no API tokens). See [`docs/pypi-release.md`](../../docs/pypi-release.md)
for the one-time GitHub Environment and PyPI pending-publisher settings,
permission model, and release steps.
