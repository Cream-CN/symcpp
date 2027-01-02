#!/usr/bin/env python3
"""Generate golden TSV for the solvers univariate-inequality slice."""
import os
from sympy import symbols, sstr, srepr, latex
from sympy.solvers.inequalities import solve_univariate_inequality

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_solvers_inequalities.tsv")
x = symbols("x")

def relation(expr, op):
    if op == "<": return expr < 0
    if op == "<=": return expr <= 0
    if op == ">": return expr > 0
    if op == ">=": return expr >= 0
    from sympy import Eq, Ne
    if op == "==": return Eq(expr, 0)
    return Ne(expr, 0)

cases = [
    (x**2 - 1, "<"), (x**2 - 1, "<="), (x**2 - 1, "=="),
    (x**2 - 3*x + 2, "<"), (x**2 - 3*x + 2, "<="),
    (x**2 - 4, "<"), (x**2 - 4, "<="), (x**2 + 2*x + 2, "<"),
    (x**2 + 2*x + 2, "<="), ((x - 1)**2, "<="), ((x - 1)**2, "<"),
    (x**2, "<="), (x**2, "<"),
    (1/x - 1, ">"), ((x - 1)/(x - 2), "<="), (x/(x - 1), "<"),
    ((x - 1)/(x + 1), "<="), ((x**2 - 1)/(x**2 - 4), "<="),
]

def esc(text): return text.replace("\n", "\\n")
rows = []
for expr, op in cases:
    r = relation(expr, op)
    res = solve_univariate_inequality(r, x, relational=False)
    vals = (esc(sstr(res)), esc(srepr(res)), esc(latex(res)))
    rows.append("\t".join(["solve_inequality", sstr(expr), "", op, vals[0], vals[1], vals[2]]))
with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    f.write("\n".join(rows) + "\n")
print("wrote %s: %d cases" % (OUT, len(rows)))
