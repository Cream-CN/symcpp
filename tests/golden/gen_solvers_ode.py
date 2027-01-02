#!/usr/bin/env python3
"""Generate golden TSV for the solvers first-order ODE slice."""
import os
from sympy import symbols, Eq, Derivative, Function, dsolve, sstr, srepr, latex, exp, sympify

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_solvers_ode.tsv")
x, y = symbols("x y")
a = symbols("a")
yy = Function("y")(x)

def esc(text): return text.replace("\n", "\\n")

def render_list(exprs):
    vals = []
    for renderer in (sstr, srepr, latex):
        vals.append(esc(" @@ ".join(renderer(e) for e in exprs)))
    return tuple(vals)

cases = [
    2*x, 0, x, x**2, 3*x**2, 1, a, y, a*y, y + 1, 2*y + 4,
    y - 1, a*y + 1, x*y, x**2*y, exp(x),
]
rows = []
for rhs in cases:
    rhs = sympify(rhs)
    rhs_sym = rhs.subs(y, yy)
    sol = dsolve(Eq(Derivative(yy, x), rhs_sym), yy)
    if isinstance(sol, list):
        sol = sol[0]
    val = render_list([sol.rhs])
    rows.append("\t".join(["dsolve", sstr(rhs), "", "", val[0], val[1], val[2]]))
with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    f.write("\n".join(rows) + "\n")
print("wrote %s: %d cases" % (OUT, len(rows)))
