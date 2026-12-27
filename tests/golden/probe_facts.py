"""Scratch probe: show which assumption facts the frozen SymPy actually decides.

Not part of the golden corpus; used while porting core.assumptions to see how
far the handler set has to go for the expression classes we already implement.
"""
from __future__ import annotations

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import _sympyenv  # noqa: E402

stub = _sympyenv.ensure_version_stub()
sp = _sympyenv.import_sympy(stub)

FACTS = [
    "commutative", "real", "extended_real", "complex", "imaginary",
    "finite", "infinite", "zero", "nonzero", "negative", "positive",
    "nonnegative", "nonpositive", "extended_negative", "extended_positive",
    "extended_nonnegative", "extended_nonpositive", "extended_nonzero",
    "integer", "noninteger", "rational", "irrational", "algebraic",
    "transcendental", "even", "odd", "prime", "composite", "number",
]

x, y = sp.Symbol("x"), sp.Symbol("y")
I, R, N = sp.I, sp.Rational, sp.Integer
exprs = [
    x, N(3), R(-2, 3), I, R(1, 2), N(0), N(-1),
    x + 1, 2 * x, x ** 2, x ** 2 + 1, 1 / x, x * y, -x,
    x ** -1, x ** R(1, 2), R(1, 2) * x, x ** 3, N(2) ** x,
    x + y, x ** 2 * y, (x + 1) ** 2, 2 * x + 3,
    I * x, (1 + I) * x, x / y, 1 + I, (1 + I) ** x,
    x ** R(1, 2) + 1, (x ** 2 + 1) ** R(1, 2), 3 * x ** 2 + 2,
    (2 * x) ** 2, -(x ** 2), x ** 2 - 1, (x + I) ** 2, (x + 1) * (x + 2),
    x ** I, I ** x, x ** N(4), R(4) ** R(1, 2) * x, (x * y) ** 2,
]

for e in exprs:
    got = []
    for f in FACTS:
        v = getattr(e, "is_" + f)
        if v is not None:
            got.append("%s=%s" % (f, v))
    print("%-34s | %s" % (sp.srepr(e), ", ".join(got) if got else "-"))
