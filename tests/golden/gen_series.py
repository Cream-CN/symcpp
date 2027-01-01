#!/usr/bin/env python3
"""Generate golden TSV for the series first slice (removeO comparisons)."""
import os
from sympy import symbols, exp, log, series, sstr, srepr, latex, Rational
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_series.tsv")
x = symbols("x")
def esc(t): return t.replace("\n", "\\n")
cases = [
    (exp(x), 5), (exp(2*x), 5), (exp(-x), 5), (log(1 + x), 5),
    (1/(1 - x), 5), (1/(1 - x)**2, 5), (x/(1 - x), 5),
    ((1 + x)**Rational(3, 2), 5), ((1 + x)**Rational(1, 2), 5),
    ((1 + x)**(-1), 5), (2*x**2 + 3*x + 1, 5), (x**5, 5),
    (exp(x)*log(1 + x), 5), ((1 + x)*exp(x), 5), (exp(x)/(1 - x), 5),
    (exp(x), 3), (log(1 + x), 7), ((1 + x)**Rational(1, 3), 4),
    (x**2/(1 - x), 6), ((1 + x + x**2)*exp(x), 4),
    (exp(x)**2, 5), (1/(1 + x), 6), (x**3*exp(x), 6),
    (log(1 + x)**2, 6), (x + x**2/(1 - x), 4),
]
rows = []
for expr, n in cases:
    rem = series(expr, x, 0, n).removeO()
    rows.append("\t".join(["series", sstr(expr), "", str(n), esc(sstr(rem)), esc(srepr(rem)), esc(latex(rem))]))
with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    f.write("\n".join(rows) + "\n")
print("wrote %s: %d cases" % (OUT, len(rows)))
