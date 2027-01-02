"""Smoke example for the SymC++ Python binding.

Build the shared library first, then run with:
    SYMCPP_LIB_DIR=<build-dir> PYTHONPATH=bindings/python/src python bindings/python/examples/basic.py
"""

import symcpp

x = symcpp.Symbol("x")
expr = (x + 1) ** 2
print("expr =", expr)
print("expanded =", symcpp.expand(expr))
print("latex =", symcpp.expand(expr).latex())
print("evalf(pi, 20) =", symcpp.pi().evalf(20))
print("is x positive? =", x.assumption("positive"))
print("factorint(360) =", symcpp.ntheory.factorint(360))
poly = symcpp.Poly.from_expr(symcpp.expand(expr), ["x"])
print("poly =", poly, "degree =", poly.degree())
