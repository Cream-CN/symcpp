#!/usr/bin/env python3
import os
from sympy import symbols, ccode, pycode, Rational, pi, E, I, Float, exp, log, sqrt
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, "golden_codegen.tsv")
x, y, z = symbols("x y z")
exprs = [x, 2*x+3, x**2+2*x+1, Rational(1,2)*x + Rational(3,4), (x+1)**2,
         x**3, x**(-1), x**2/(y+1), Rational(1,3)*x**2 - Rational(2,5),
         exp(x), log(x), sqrt(x), x**Rational(1,2), E**x, I*x, x**y, 2,
         Rational(1,2), -Rational(1,2), Float(1.5), pi, E, x**(-2),
         -x**2/3, (x+1)*(x-1), exp(x+1), log(x**2), (x+1)**(-1), x**2*y,
         Rational(1,2)**x, (-2)**x, (x**2)**y, x**Rational(-1,2),
         (x+1)**Rational(-1,2), 1/(x*y), 2/x**2, x/(y*z), -(x+1)/2,
         1/(x**2+1), sqrt(x+1), x**(y+1), (x+1)**(y+1), (x*y)**(-1),
         x**Rational(1,3), (x+y)**Rational(1,3)]
def esc(t): return t.replace("\n", "\\n")
rows = []
for e in exprs:
    rows.append("\t".join([esc(str(e)), esc(ccode(e)), esc(pycode(e))]))
with open(OUT, "w", encoding="utf-8") as f:
    f.write("# expr\tccode\tpycode\n"); f.write("\n".join(rows) + "\n")
print("wrote", OUT, len(rows))
