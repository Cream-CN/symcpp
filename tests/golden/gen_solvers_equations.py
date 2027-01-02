#!/usr/bin/env python3
"""Generate golden TSV for the solvers/equations single-equation slice.

Run from the symcpp directory with PYTHONDONTWRITEBYTECODE=1 and the frozen
SymPy checkout on PYTHONPATH.
"""
import os

from sympy import Rational, exp, latex, log, srepr, solve, sqrt, sstr, symbols

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_solvers_equations.tsv")

x, y, a, b = symbols("x y a b")


def esc(text):
    return text.replace("\n", "\\n")


def render(solutions):
    outs = []
    for renderer in (sstr, srepr, latex):
        outs.append(esc(" @@ ".join(renderer(sol) for sol in solutions)))
    return tuple(outs)


def row(op, equation="", symbol="", param="", value=None):
    if value is not None:
        s, r, l = value
    else:
        s = r = l = ""
    return "\t".join([op, equation, symbol, param, s, r, l])


cases = []

# Linear, identities, contradictions, symbolic coefficients.
for expr in [
    2*x - 4, x / 2 - 1, x / 3 + Rational(1, 2),
    (x - 1) * (x - 2), (x - 1) * (x - 2) * (x - 3),
    a*x + b, a*x + 2*a, x/a - b, x + y, x - y,
    Rational(1, 2)*x - 1, 0*x + 1, 0*x, x - x, 3*x, x,
]:
    cases.append((expr, x))

# Polynomials over Q: rational roots, quadratics, repeats, factorable cubics /
# quartics with at most one irreducible quadratic factor.
for expr in [
    x**2 - 5*x + 6, x**2 - 5*x - 2, x**2 + 1, x**2 - 2,
    x**2 + 2*x + 1, x**2 - 4*x + 5, 2*x**2 + 3*x - 2,
    3*x**2 - 2*x - 1, x**2, x**2 - 2*x + 1, (x - 1)**3,
    x**3 - 6*x**2 + 11*x - 6, x**3 - x, x**3 + 1, x**3 - 1,
    x**3 + 3*x**2 + 3*x + 1, x**3 - 3*x**2 + 4,
    x**4 - 1, x**4 - 5*x**2 + 4, (x - 1)*(x + 1)*(x - 2),
    x**4 - 2*x**3 - x**2 + 2*x,
    Rational(1, 2)*x**2 - Rational(1, 2), x**2/4 - 1,
]:
    cases.append((expr, x))

# Rational equations and denominator rejection.
for expr in [
    (x - 1)/(x - 2), 1/x - 2, (x**2 - 1)/(x - 1), 1/x,
    3 + 2/x, x/(x + 1) - 2, (x**2 - 4)/(x - 2),
    x**2/(x - 1), (x + 1)/(x - 1) - 2,
    (x - 1)/(x - 1), (x**2 + 1)/(x**2 - 1),
]:
    cases.append((expr, x))

# Elementary inversions (sqrt / exp / log) supported by this slice.
for expr in [
    sqrt(x) - 2, sqrt(x) - 3, sqrt(x) + 1, sqrt(x) + 3,
    sqrt(2*x + 1) - 3, sqrt(x + 1) - 2, sqrt(x + 1) + 2,
    exp(x) - 2, exp(x) - 1, 2*exp(x) - 4,
    log(x) - 1, log(x), log(2*x) - 1, log(x + 1) - 1,
    log(3*x), log(x) - 2,
]:
    cases.append((expr, x))

# Inferred-symbol calls (single free symbol).
inferred = [
    2*x - 4, x**2 - 5*x + 6, (x**2 - 1)/(x - 1),
    sqrt(x) - 2, exp(x) - 2, log(2*x) - 1,
]

rows = []
for expr, sym in cases:
    sols = solve(expr, sym)
    rows.append(row("solve", sstr(expr), sstr(sym), "", render(sols)))
for expr in inferred:
    sols = solve(expr)
    rows.append(row("solve_inferred", sstr(expr), "", "", render(sols)))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    f.write("\n".join(rows) + "\n")
print("wrote %s: %d cases" % (OUT, len(rows)))
