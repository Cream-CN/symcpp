#!/usr/bin/env python3
"""Generate golden TSV for the solvers linear-systems slice."""
import os
from sympy import symbols, solve, sstr, srepr, latex

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_solvers_systems.tsv")
x, y, z, a, b = symbols("x y z a b")

cases = [
    ([x + y - 1, x - y], [x, y]),
    ([2*x + 3*y - 7, x - y + 1], [x, y]),
    ([x + y - 1, x + y - 2], [x, y]),
    ([a*x + y - 1, x - b*y], [x, y]),
    ([x + 2*y - z - 6, 2*x + y + z - 3, 3*x - y + 2*z - 6], [x, y, z]),
    ([x, y], [x, y]),
    ([2*x - 4, 3*y + 6], [x, y]),
    ([x/2 + y, 2*x - y - 5], [x, y]),
    ([a*x + b*y - 1, x + y], [x, y]),
]


def render_map(sol, syms, renderer):
    parts = []
    for s in syms:
        name = str(s)
        parts.append(name + "=" + renderer(sol[s]))
    return "##".join(parts)


def esc(text):
    return text.replace("\n", "\\n")


rows = []
for eqs, syms in cases:
    sol = solve(eqs, syms)
    if sol == []:
        outs = ("", "", "")
    else:
        if isinstance(sol, list):
            sol = sol[0]
        vals = []
        for renderer in (sstr, srepr, latex):
            vals.append(esc(render_map(sol, syms, renderer)))
        outs = tuple(vals)
    eqenc = "|".join(sstr(e) for e in eqs)
    symenc = "|".join(sstr(s) for s in syms)
    rows.append("\t".join(["solve_system", eqenc, symenc, "", outs[0], outs[1], outs[2]]))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    f.write("\n".join(rows) + "\n")
print("wrote %s: %d cases" % (OUT, len(rows)))
