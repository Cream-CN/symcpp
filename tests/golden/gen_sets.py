#!/usr/bin/env python3
"""Generate golden TSV for the symcpp sets first slice.

Run from the symcpp directory with PYTHONDONTWRITEBYTECODE=1 and PYTHONPATH=sympy.
"""
import os
import sys

from sympy import (
    Complement,
    FiniteSet,
    Float,
    Intersection,
    Interval,
    Rational,
    S,
    Symbol,
    SymmetricDifference,
    Union,
    srepr,
    sympify,
)

HERE = os.path.dirname(os.path.abspath(__file__))
LOCALS = {
    "EmptySet": S.EmptySet,
    "UniversalSet": S.UniversalSet,
    "Rational": Rational,
    "Float": Float,
    "Symbol": Symbol,
    "FiniteSet": FiniteSet,
    "Interval": Interval,
    "Union": Union,
    "Intersection": Intersection,
    "Complement": Complement,
    "SymmetricDifference": SymmetricDifference,
}

EXPRESSIONS = [
    # FiniteSet basics
    "FiniteSet()",
    "FiniteSet(1)",
    "FiniteSet(1, 2, 2)",
    "FiniteSet(2, 1)",
    "FiniteSet(Rational(3, 2), Rational(1, 2), 1)",
    "FiniteSet(1, 2, 3, 4, 5)",
    "FiniteSet(Symbol('x'))",
    "FiniteSet(Symbol('x'), 1)",
    "FiniteSet(FiniteSet(1, 2), 3)",
    "FiniteSet(FiniteSet(1), FiniteSet(2))",
    "FiniteSet(Float('0.5'), 1)",
    # Interval basics
    "Interval(0, 1)",
    "Interval(0, 1, True, False)",
    "Interval(0, 1, False, True)",
    "Interval(0, 1, True, True)",
    "Interval(0, 1, False, False)",
    "Interval(0, 0)",
    "Interval(0, 0, True, False)",
    "Interval(1, 0)",
    "Interval(-1, 2)",
    "Interval(Rational(1, 2), Rational(3, 2))",
    "Interval(Rational(-1, 2), 0, True, True)",
    # Union
    "Union()",
    "Union(FiniteSet(1))",
    "Union(EmptySet)",
    "Union(EmptySet, FiniteSet(1))",
    "Union(UniversalSet, FiniteSet(1))",
    "Union(FiniteSet(1), Interval(3, 4))",
    "Union(Interval(3, 4), FiniteSet(1))",
    "Union(FiniteSet(5, 6), FiniteSet(7))",
    "Union(FiniteSet(1), Interval(2, 3), FiniteSet(4))",
    "Union(FiniteSet(1), Interval(0, 2))",
    "Union(Interval(0, 2), Interval(1, 3))",
    "Union(Interval(0, 1), Interval(1, 2))",
    "Union(Interval(0, 1, True, True), Interval(1, 2, True, True))",
    "Union(Interval(0, 1, True, False), Interval(1, 2, False, True))",
    "Union(Interval(2, 3), Interval(0, 1))",
    "Union(Interval(0, 1), FiniteSet(1))",
    "Union(Interval(0, 1, True, True), FiniteSet(1))",
    "Union(Interval(0, 1, True, True), FiniteSet(0), FiniteSet(1))",
    "Union(Union(FiniteSet(1), FiniteSet(2)), FiniteSet(3))",
    "Union(FiniteSet(Symbol('x')), Interval(0, 1))",
    # Intersection
    "Intersection()",
    "Intersection(UniversalSet)",
    "Intersection(UniversalSet, FiniteSet(1))",
    "Intersection(UniversalSet, Interval(0, 1))",
    "Intersection(EmptySet, FiniteSet(1))",
    "Intersection(Interval(0, 2), Interval(1, 3))",
    "Intersection(Interval(0, 1), Interval(2, 3))",
    "Intersection(Interval(0, 1), Interval(1, 2))",
    "Intersection(Interval(0, 1, True, True), Interval(0, 1))",
    "Intersection(Interval(0, 1, True, False), Interval(0, 1))",
    "Intersection(FiniteSet(1, 2, 3), Interval(0, 2))",
    "Intersection(Interval(0, 2), FiniteSet(1, 2, 3))",
    "Intersection(FiniteSet(1, 2), FiniteSet(2, 3))",
    "Intersection(FiniteSet(1, 2), Interval(3, 4))",
    "Intersection(Interval(0, 3), Union(Interval(0, 1), Interval(2, 3)))",
    "Intersection(Interval(0, 2), Interval(1, 3), Interval(2, 4))",
    "Intersection(FiniteSet(Symbol('x'), 1), Interval(0, 2))",
    # Complement / SymmetricDifference
    "EmptySet - FiniteSet(1)",
    "FiniteSet(1, 2, 3) - FiniteSet(2)",
    "FiniteSet(1, 2) - FiniteSet(1, 2)",
    "FiniteSet(1, 2) - UniversalSet",
    "UniversalSet - FiniteSet(1, 2)",
    "UniversalSet - Interval(0, 1)",
    "UniversalSet - UniversalSet",
    "FiniteSet(1, 2, 3) - Interval(0, 1)",
    "Interval(0, 2) - Interval(0, 1)",
    "Interval(0, 2) - Interval(1, 2)",
    "Interval(0, 1) - FiniteSet(0, 1)",
    "Interval(0, 3) - Union(Interval(0, 1), Interval(2, 3))",
    "Interval(0, 1) - FiniteSet(Rational(1, 2))",
    "Interval(0, 1) - Interval(0, 1)",
    "Interval(0, 1) - Interval(2, 3)",
    "Interval(0, 1, True, True) - Interval(0, 1, True, True)",
    "Interval(0, 1) - Interval(0, 1, True, True)",
    "Interval(0, 1, True, True) - Interval(0, 1)",
    "Interval(0, 3) - Interval(1, 2)",
    "Interval(1, 2) - Interval(0, 3)",
    "Interval(0, 1) - FiniteSet(Rational(1, 2), Rational(1, 3))",
    "SymmetricDifference(FiniteSet(1, 2), FiniteSet(2, 3))",
    "SymmetricDifference(Interval(0, 2), Interval(1, 3))",
    "SymmetricDifference(FiniteSet(1, 2), FiniteSet(1, 2))",
    # Extra union boundary / ordering cases
    "Union(Interval(0, 1, True, False), FiniteSet(0))",
    "Union(Interval(0, 1, False, True), FiniteSet(1))",
    "Union(Interval(0, 1, True, True), FiniteSet(2))",
    "Union(Interval(0, 1, True, True), FiniteSet(1), Interval(1, 2, True, True))",
    "Union(FiniteSet(1, 2), Interval(0, 1))",
    "Union(FiniteSet(Symbol('x'), 1), Interval(0, 1))",
    "Union(Interval(0, 1), Interval(2, 3), Interval(1, 2))",
    "Union(Interval(0, 1, False, True), Interval(1, 2, False, True))",
    "Union(Interval(0, 1, False, True), Interval(1, 2, True, True))",
    "Union(Interval(0, 1, True, False), Interval(1, 2, True, False))",
    "Union(Interval(0, 1, True, True), FiniteSet(Rational(1, 2)), Interval(1, 2))",
    # Extra complement / symmetric difference cases
    "UniversalSet - Union(Interval(0, 1), Interval(2, 3))",
    "UniversalSet - Interval(0, 1, True, True)",
    "Interval(0, 5) - Union(FiniteSet(1), Interval(0, 2))",
    "Interval(0, 5) - Union(Interval(0, 2), FiniteSet(3))",
    "Interval(0, 1, True, True) - FiniteSet(0)",
    "Interval(0, 1) - FiniteSet(0)",
    "Interval(0, 1) - FiniteSet(1)",
    "FiniteSet(1, 2) - Interval(1, 2)",
    "Interval(0, 3) - Union(FiniteSet(1), Interval(2, 3))",
    "SymmetricDifference(Interval(0, 1), Interval(1, 2))",
    "SymmetricDifference(Union(FiniteSet(1), Interval(0, 2)), Interval(1, 3))",
    "Complement(Union(FiniteSet(1), Interval(0, 2)), Interval(1, 3))",
    "Intersection(Complement(Interval(0, 3), Interval(1, 2)), Interval(2, 4))",
    "Intersection(Union(Interval(0, 1), Interval(2, 3)), Interval(Rational(1, 2), Rational(5, 2)))",
    # Symbolic-boundary regressions distilled from random differential runs
    "SymmetricDifference(SymmetricDifference(Interval(0, 3, True, False), FiniteSet(-3, 0, Rational(1, 2))), FiniteSet(-3, -2, -3, Symbol('x')))",
    "Union(FiniteSet(1, Rational(-3, 2), -1), Interval(2, 3, False, False), Complement(FiniteSet(-3), FiniteSet(Symbol('x'))))",
    "Union(Complement(UniversalSet, Interval(-1, 1, False, True)), Interval(-3, Rational(2, 2), True, False))",
    "Union(SymmetricDifference(FiniteSet(Rational(1, 2), Symbol('x')), Interval(Rational(2, 3), 2, False, True)), Complement(EmptySet, Interval(2, 2, False, True)))",
    "Union(Intersection(Interval(0, 3, True, False), FiniteSet(-3, 3, 1, Symbol('x'))), Interval(-2, -2, False, False))",
    "Complement(FiniteSet(-2), SymmetricDifference(FiniteSet(0, Symbol('x')), Interval(Rational(2, 3), Rational(-2, 2), True, True)))",
    "Complement(Union(Interval(-3, -1, False, True), EmptySet, FiniteSet(3)), SymmetricDifference(Interval(1, Rational(2, 3), True, False), UniversalSet))",
    "SymmetricDifference(Complement(Interval(-1, 1, True, False), Interval(Rational(2, 3), Rational(2, 4), True, True)), Union(Interval(-1, -1, False, False), FiniteSet(Symbol('x')), Interval(3, -3, False, True)))",
]

RELATIONS = [
    # contains
    ("contains", "FiniteSet(1, 2)", "1"),
    ("contains", "FiniteSet(1, 2)", "3"),
    ("contains", "FiniteSet(1, 2)", "Rational(1, 2)"),
    ("contains", "Interval(0, 1)", "Rational(1, 2)"),
    ("contains", "Interval(0, 1)", "0"),
    ("contains", "Interval(0, 1)", "1"),
    ("contains", "Interval(0, 1, True, True)", "0"),
    ("contains", "Interval(0, 1, True, True)", "1"),
    ("contains", "Interval(0, 1, True, True)", "Rational(1, 2)"),
    ("contains", "Interval(0, 1, True, False)", "0"),
    ("contains", "Interval(0, 1, True, False)", "1"),
    ("contains", "Interval(0, 1, False, True)", "0"),
    ("contains", "Interval(0, 1, False, True)", "1"),
    ("contains", "EmptySet", "1"),
    ("contains", "UniversalSet", "1"),
    ("contains", "Union(FiniteSet(1), Interval(3, 4))", "1"),
    ("contains", "Union(FiniteSet(1), Interval(3, 4))", "3"),
    ("contains", "Union(FiniteSet(1), Interval(3, 4))", "2"),
    ("contains", "Intersection(Interval(0, 3), Interval(1, 2))", "Rational(3, 2)"),
    ("contains", "Intersection(Interval(0, 3), Interval(1, 2))", "0"),
    ("contains", "Complement(Interval(0, 2), Interval(1, 3))", "Rational(1, 2)"),
    ("contains", "Complement(Interval(0, 2), Interval(1, 3))", "2"),
    ("contains", "Complement(UniversalSet, FiniteSet(1, 2))", "1"),
    ("contains", "FiniteSet(Symbol('x'), 1)", "1"),
    # is_subset
    ("issubset", "FiniteSet(1, 2)", "Interval(0, 3)"),
    ("issubset", "FiniteSet(1, 4)", "Interval(0, 3)"),
    ("issubset", "FiniteSet(1, 2)", "FiniteSet(1, 2, 3)"),
    ("issubset", "FiniteSet(1, 2, 3)", "FiniteSet(1, 2)"),
    ("issubset", "EmptySet", "FiniteSet(1)"),
    ("issubset", "FiniteSet(1)", "EmptySet"),
    ("issubset", "FiniteSet(1)", "UniversalSet"),
    ("issubset", "Interval(0, 1)", "Interval(0, 1, True, False)"),
    ("issubset", "Interval(0, 1, True, True)", "Interval(0, 1)"),
    ("issubset", "Interval(0, 1)", "Interval(-1, 2)"),
    ("issubset", "Interval(0, 1)", "Interval(0, 1)"),
    ("issubset", "Interval(0, 1)", "Union(Interval(-1, 2), FiniteSet(5))"),
    ("issubset", "Interval(0, 2)", "Union(Interval(0, 1), Interval(1, 2))"),
    ("issubset", "Interval(0, 2)", "Union(Interval(0, 1), Interval(2, 3))"),
    ("issubset", "Union(FiniteSet(1), FiniteSet(2))", "Interval(0, 3)"),
    ("issubset", "Union(FiniteSet(1), Interval(4, 5))", "Interval(0, 3)"),
    # proper subset / superset
    ("proper_subset", "FiniteSet(1, 2)", "FiniteSet(1, 2, 3)"),
    ("proper_subset", "FiniteSet(1, 2)", "FiniteSet(1, 2)"),
    ("proper_subset", "Interval(0, 1)", "Interval(0, 1)"),
    ("proper_subset", "Interval(0, 1)", "Interval(-1, 2)"),
    ("proper_subset", "Interval(0, 1, True, True)", "Interval(0, 1)"),
    ("superset", "Interval(0, 3)", "FiniteSet(1, 2)"),
    ("superset", "FiniteSet(1, 2)", "FiniteSet(1, 2, 3)"),
    ("proper_superset", "FiniteSet(1, 2, 3)", "FiniteSet(1, 2)"),
    ("proper_superset", "FiniteSet(1, 2)", "FiniteSet(1, 2)"),
    # disjoint / empty / finite
    ("disjoint", "Interval(0, 1)", "Interval(2, 3)"),
    ("disjoint", "Interval(0, 1)", "Interval(1, 2)"),
    ("disjoint", "FiniteSet(1, 2)", "Interval(0, 2)"),
    ("disjoint", "FiniteSet(3, 4)", "Interval(0, 2)"),
    ("disjoint", "EmptySet", "Interval(0, 2)"),
    ("is_empty", "EmptySet", ""),
    ("is_empty", "FiniteSet(1)", ""),
    ("is_empty", "Interval(0, 1)", ""),
    ("is_empty", "UniversalSet", ""),
    ("is_finite_set", "EmptySet", ""),
    ("is_finite_set", "FiniteSet(1, 2)", ""),
    ("is_finite_set", "Interval(0, 1)", ""),
    ("is_finite_set", "UniversalSet", ""),
    ("is_finite_set", "Union(FiniteSet(1), FiniteSet(2))", ""),
    # interval subset boundary combinations
    ("issubset", "Interval(0, 1)", "Interval(0, 1, True, False)"),
    ("issubset", "Interval(0, 1, True, False)", "Interval(0, 1)"),
    ("issubset", "Interval(0, 1, True, True)", "Interval(0, 1)"),
    ("issubset", "Interval(0, 1)", "Interval(0, 1, True, True)"),
    ("issubset", "Interval(0, 1, True, False)", "Interval(0, 1, True, True)"),
    ("issubset", "Interval(0, 1, True, True)", "Interval(0, 1, True, False)"),
    ("issubset", "FiniteSet(1, Symbol('x'))", "Interval(0, 2)"),
    ("issubset", "Interval(0, 1)", "Union(FiniteSet(0), Interval(0, 1, True, False))"),
    ("issubset", "Interval(0, 1)", "FiniteSet(0, 1)"),
    ("contains", "Union(Interval(0, 1), Interval(2, 3))", "1"),
    ("contains", "Union(Interval(0, 1), Interval(2, 3))", "Rational(3, 2)"),
    ("contains", "Complement(UniversalSet, FiniteSet(1))", "2"),
    ("disjoint", "Interval(0, 1, True, True)", "Interval(1, 2, True, True)"),
    ("disjoint", "Interval(0, 1, False, True)", "Interval(1, 2, True, True)"),
    ("disjoint", "Interval(0, 1, False, False)", "Interval(1, 2, True, True)"),
    ("disjoint", "Interval(0, 1, False, False)", "Interval(1, 2, False, True)"),
    ("is_empty", "Complement(UniversalSet, FiniteSet(1))", ""),
    ("is_empty", "Complement(FiniteSet(1), FiniteSet(1))", ""),
    ("is_empty", "Complement(FiniteSet(1), Interval(0, 2))", ""),
    ("is_empty", "Union(EmptySet)", ""),
    ("is_empty", "Intersection(Interval(0, 1), Interval(2, 3))", ""),
    ("is_finite_set", "Complement(UniversalSet, FiniteSet(1))", ""),
    ("is_finite_set", "Complement(FiniteSet(1, 2), FiniteSet(1))", ""),
    ("proper_superset", "Interval(0, 3)", "FiniteSet(1, 2)"),
    ("proper_subset", "Interval(0, 1)", "Union(Interval(0, 1), Interval(2, 3))"),
]


def build(expr):
    if " - " in expr:
        left, right = expr.split(" - ", 1)
        return Complement(build(left), build(right))
    return sympify(expr, locals=LOCALS)


def tri_str(value):
    if value is True:
        return "True"
    if value is False:
        return "False"
    if value is None:
        return "None"
    return str(value)


def input_src(expr):
    if " - " in expr:
        left, right = expr.split(" - ", 1)
        return "Complement(%s, %s)" % (input_src(left), input_src(right))
    return expr


def main():
    out = os.path.join(HERE, "golden_sets.tsv")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        for src in EXPRESSIONS:
            val = build(src)
            f.write("%s\t%s\t%s\n" % (input_src(src), str(val), srepr(val)))
    rel_out = os.path.join(HERE, "golden_sets_relations.tsv")
    with open(rel_out, "w", encoding="utf-8", newline="\n") as f:
        for op, src, arg_src in RELATIONS:
            a = build(src)
            if op == "contains":
                v = a.contains(build(arg_src))
            elif op == "issubset":
                v = a.is_subset(build(arg_src))
            elif op == "proper_subset":
                v = a.is_proper_subset(build(arg_src))
            elif op == "superset":
                v = a.is_superset(build(arg_src))
            elif op == "proper_superset":
                v = a.is_proper_superset(build(arg_src))
            elif op == "disjoint":
                v = a.is_disjoint(build(arg_src))
            elif op == "is_empty":
                v = a.is_empty
            elif op == "is_finite_set":
                v = a.is_finite_set
            else:
                raise ValueError(op)
            f.write("%s\t%s\t%s\t%s\n" % (op, src, arg_src, tri_str(v)))
    print("wrote", out, len(EXPRESSIONS))
    print("wrote", rel_out, len(RELATIONS))


if __name__ == "__main__":
    sys.exit(main())
