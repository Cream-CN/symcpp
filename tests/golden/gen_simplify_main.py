#!/usr/bin/env python3
"""Generate golden TSV for the symcpp simplify()/radsimp() main slices.

Run from the symcpp directory with PYTHONDONTWRITEBYTECODE=1 and the frozen
SymPy checkout on PYTHONPATH.
"""
import os

from sympy import (E, I, Symbol, binomial, exp, factorial, factorial2, log, pi,
                   srepr, sympify, zoo)
from sympy.simplify.radsimp import radsimp
from sympy.simplify.simplify import simplify

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_simplify_main.tsv")

x, y, z, a, b, c, n, k = [Symbol(v) for v in "xyzabcnk"]
LOCALS = {
    "x": x, "y": y, "z": z, "a": a, "b": b, "c": c, "n": n, "k": k,
    "E": E, "I": I, "pi": pi, "zoo": zoo,
    "exp": exp, "log": log, "binomial": binomial,
    "factorial": factorial, "factorial2": factorial2,
}

SIMPLIFY_EXPRESSIONS = [
    "x", "0", "1", "-1", "1/2", "-3/2", "x+x", "x+x+x", "x-x", "x+0",
    "x*1", "x*0", "0/3", "2*x+3*x", "3*x-x", "x*x", "x*y*x", "x**2*x**3",
    "x**2/x**5", "x**(-2)*x**5", "x**0", "2**3", "2**x*2**y", "x**y*x**z",
    "x**y/x**z", "(x**2)**3", "(x**3)**2", "(x**2)**(1/2)", "(x*y)**2",
    "(2*x)**2", "(2*x)**y", "(x/y)**2",
    "(x+y)**2", "(x+y)**3", "(x+1)*(x-1)", "(x+1)*(x+2)",
    "(x+1)*(x+2)+1", "x*(y+z)", "x*(y+z)+x*y", "x*(y+z)-x*y",
    "(x+y)**2-(x-y)**2", "(x+1)**2-(x-1)**2", "x**2-1", "x**2+2*x+1",
    "x**3-1", "x**3-x",
    "(x**2-1)/(x-1)", "(x**2+2*x+1)/(x+1)", "(x**2-1)/(x+1)",
    "(x**2+1)/(x+1)", "(x**3-1)/(x-1)", "(x**3-x)/(x**2-1)",
    "1/x+1/y", "x/y+y/x", "(x+y)/2+x/2", "1/x+1/y+1/z",
    "1/(x+1)+1/(x-1)", "x/(x+1)+1/(x+1)", "1/x-1/y", "x/(x*y)",
    "(2*x+2)/(x+1)", "(2*x**2-2)/(x**2-2*x+1)", "(x**2-1)/(x-1)**2",
    "2*x+2*y", "2*x+4*y", "x*y+x*z", "a*x+a*y", "x**2+x*y",
    "3*x+6*y+9*z",
    "sqrt(2)", "sqrt(8)", "sqrt(12)", "sqrt(18)", "sqrt(2)*sqrt(8)",
    "sqrt(2)*sqrt(3)", "sqrt(2)+sqrt(2)", "sqrt(2)+sqrt(8)",
    "1/sqrt(2)", "sqrt(2)/2", "sqrt(x)**2", "sqrt(x**2)", "sqrt(x*y)",
    "sqrt(x)*sqrt(y)", "sqrt(x)*sqrt(x)", "x**Rational(1,2)*x**Rational(1,2)",
    "x**Rational(1,2)*x**Rational(1,3)", "x**a*x**b", "x**(a+b)",
    "x**(2*y)", "x**(y+1)", "(x**y)**2", "(x**2)**y", "2**(-x)*2**x",
    "2**(1/2)*2**(1/2)",
    "1/(sqrt(2)+1)", "1/(sqrt(2)-1)", "1/(2+sqrt(2))", "(1+sqrt(2))**2",
    "1/(sqrt(3)+sqrt(2))", "(2+sqrt(2))/(2-sqrt(2))",
    "1/(1+sqrt(2)+sqrt(3))",
    "exp(x)", "exp(0)", "exp(log(x))", "log(exp(x))", "exp(x)*exp(y)",
    "exp(x)*exp(-x)", "exp(x)/exp(y)", "exp(x)**2", "exp(2*x)*exp(3*x)",
    "exp(x+y)", "exp(x)*exp(y)*exp(z)", "exp(x)**2*exp(y)",
    "exp(x)*x+exp(x)*y", "exp(x)/2+exp(x)/3",
    "log(x)", "log(1)", "log(E)", "log(2)", "log(4)", "log(2)+log(3)",
    "log(2)-log(3)", "2*log(2)", "-2*log(2)", "log(x)+log(y)", "log(x*y)",
    "log(x)+log(2)", "log(x)+log(y)+log(2)", "log(2*x**2)",
    "log(exp(2*x))", "log(x)*y+log(x)*z", "log(2)**2", "log(2)*log(3)",
    "a*log(x)+log(y)-log(z)", "I*log(2)+log(3)", "log(x)/2+log(y)/2",
    "exp(log(2)+log(3))",
    "factorial(n)", "factorial(5)", "factorial(n)/factorial(n-1)",
    "factorial(n+1)/factorial(n)", "factorial(n)/factorial(n-2)",
    "factorial(n+2)/factorial(n)", "factorial(n-1)/factorial(n)",
    "factorial(n+1)/factorial(n-1)", "factorial(2*n)/factorial(2*n-1)",
    "factorial(5)/factorial(3)", "factorial(k)/factorial(k-2)",
    "factorial2(n+2)/factorial2(n)",
    "binomial(n,2)", "binomial(n,k)", "binomial(n,1)", "binomial(n,0)",
    "binomial(5,2)", "binomial(n+1,k+1)/binomial(n,k)",
    "binomial(n+1,2)/binomial(n,2)", "binomial(n,2)/binomial(n+1,2)",
    "binomial(n,k)*factorial(k)*factorial(n-k)/factorial(n)",
    "(x+1)**2/(x+1)", "(exp(x)+1)**2", "exp((x+1)**2-(x-1)**2)",
    "log((x+1)**2/(x+1))", "sqrt((x+1)**2)",
    "I**2", "I+I", "(1+I)**2", "1/I", "I*x+I*y", "E**2*E**3",
    "E**x/E**y", "pi+pi", "pi/2+pi/2", "zoo", "1/zoo",
    "x-y", "-(x-y)", "y-x", "-y+x", "(y-x)**2", "(y-x)**3",
    "x*(y-x)", "(1-x)*(y-x)", "1/(1-x)",
]

OPTION_CASES = [
    ("simplify_inverse", "log(exp(x))", ""),
    ("simplify_inverse", "exp(log(x))", ""),
    ("simplify_inverse", "log(exp(2*x))", ""),
    ("simplify_inverse", "log(exp(x))+1", ""),
    ("simplify_inverse", "log(exp(x))*y", ""),
    ("simplify_ratio", "1/(sqrt(2)+1)", "1"),
    ("simplify_ratio", "1/(sqrt(2)+1)", "2"),
    ("simplify_ratio", "x+x", "0.1"),
    ("simplify_ratio", "x+x", "0.5"),
    ("simplify_rational_true", "0.75*x", ""),
    ("simplify_rational_none", "0.75*x", ""),
    ("simplify_rational_true", "0.5*x+0.25*x", ""),
    ("simplify_rational_none", "0.5*x+0.25*x", ""),
    ("simplify_rational_true", "0.25*x**2+0.5*x", ""),
    ("simplify_rational_none", "0.25*x**2+0.5*x", ""),
    ("simplify_rational_true", "1.5*x+3.0*y", ""),
    ("simplify_rational_none", "1.5*x+3.0*y", ""),
    ("simplify_rational_true", "(0.1+0.2)*x", ""),
    ("simplify_rational_none", "(0.1+0.2)*x", ""),
    ("simplify_rational_true", "0.1+0.2", ""),
    ("simplify_rational_true", "0.1+x", ""),
    ("simplify_rational_true", "0.1*x+0.2*x", ""),
    ("simplify_rational_true", "0.333333333333333*x", ""),
    ("simplify_rational_none", "0.333333333333333*x", ""),
    ("simplify_rational_none", "x**2/2+x", ""),
    ("simplify_rational_none", "x**2-4", ""),
    ("simplify_rational_none", "x**Rational(1,2)+2", ""),
]

RADSIMP_CASES = [
    ("1/(sqrt(2)+1)", 1, 4), ("1/(sqrt(2)-1)", 1, 4),
    ("1/(2+sqrt(2))", 1, 4), ("1/(2-sqrt(2))", 1, 4),
    ("1/(sqrt(3)+sqrt(2))", 1, 4), ("1/(1+sqrt(2)+sqrt(3))", 1, 4),
    ("1/(sqrt(2)+sqrt(3)+sqrt(5))", 1, 4),
    ("(2+sqrt(2))/(2-sqrt(2))", 1, 4), ("(1+sqrt(2))**2", 1, 4),
    ("sqrt(2)/(1+sqrt(2))", 1, 4), ("x/(1+sqrt(2))", 1, 4),
    ("x/(1+sqrt(2))", 0, 4), ("1/(a+b*sqrt(c))", 1, 4),
    ("1/(a+b*sqrt(c))", 0, 4), ("1/(x+sqrt(2))", 0, 4),
    ("1/(x+sqrt(2))", 1, 4), ("1/(x+sqrt(y))", 1, 4),
    ("1/(1+sqrt(2)+sqrt(3)+sqrt(5))", 1, 4),
    ("1/(1+sqrt(2)+sqrt(3)+sqrt(5))", 1, 2),
    ("1/(1+sqrt(2)+sqrt(3)+sqrt(5)+sqrt(7))", 1, 4),
    ("1/(1+sqrt(2)+sqrt(3)+sqrt(5)+sqrt(7))", 1, 5),
    ("1/(2+sqrt(2))*x", 1, 4),
    ("((2+2*sqrt(2))*x+(2+sqrt(8))*y)/(2+sqrt(2))", 1, 4),
    ("sqrt(2)*x+sqrt(2)", 1, 4), ("x+y", 1, 4),
    ("sqrt(2)", 1, 4), ("1/sqrt(2)", 1, 4), ("1/sqrt(8)", 1, 4),
    ("2/(sqrt(2)+1)", 1, 4), ("1/(1+sqrt(2))**2", 1, 4),
    ("1/(sqrt(2)+sqrt(3)+1)", 1, 4), ("(1+sqrt(2))/(1-sqrt(2))", 1, 4),
    ("1/(sqrt(2)+sqrt(3)-sqrt(5))", 1, 4),
    ("1/(sqrt(2)+1)+1/(sqrt(2)-1)", 1, 4),
    ("1/(2*sqrt(2)+3)", 1, 4), ("1/(sqrt(8)+sqrt(2))", 1, 4),
    ("1/(sqrt(2)/2+1)", 1, 4),
]

rows = []
for s in SIMPLIFY_EXPRESSIONS:
    e = sympify(s, locals=LOCALS)
    r = simplify(e)
    rows.append(("simplify", s, "", str(r), srepr(r)))

for op, s, param in OPTION_CASES:
    e = sympify(s, locals=LOCALS)
    kwargs = {}
    if op == "simplify_inverse":
        kwargs["inverse"] = True
    elif op == "simplify_ratio":
        kwargs["ratio"] = float(param)
    elif op == "simplify_rational_true":
        kwargs["rational"] = True
    elif op == "simplify_rational_none":
        kwargs["rational"] = None
    r = simplify(e, **kwargs)
    rows.append((op, s, param, str(r), srepr(r)))

for s, symbolic, max_terms in RADSIMP_CASES:
    e = sympify(s, locals=LOCALS)
    r = radsimp(e, symbolic=bool(symbolic), max_terms=max_terms)
    rows.append(("radsimp", s, f"{symbolic}:{max_terms}", str(r), srepr(r)))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\tinput\tparam\tstr\trepr\n")
    for row in rows:
        f.write("\t".join(row) + "\n")
print(f"wrote {OUT}: {len(rows)} cases")
