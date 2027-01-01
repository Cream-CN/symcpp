#!/usr/bin/env python3
"""Regenerate tests/golden/golden_elementary*.tsv from the frozen SymPy checkout.

Usage:
    python tests/golden/gen_elementary.py [--random N] [--seed S]
"""
from __future__ import annotations

import argparse
import random
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parents[2]
GOLDEN_DIR = Path(__file__).resolve().parent
GOLDEN_FILE = GOLDEN_DIR / "golden_elementary.tsv"
ASSUMPTIONS_FILE = GOLDEN_DIR / "golden_elementary_assumptions.tsv"
EVALF_FILE = GOLDEN_DIR / "golden_elementary_evalf.tsv"

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from _sympyenv import import_sympy, ensure_version_stub  # noqa: E402

FACTS = [
    "algebraic", "commutative", "complex", "composite", "even",
    "extended_negative", "extended_nonnegative", "extended_nonpositive",
    "extended_nonzero", "extended_positive", "extended_real", "finite",
    "imaginary", "infinite", "integer", "irrational", "negative",
    "noninteger", "nonnegative", "nonpositive", "nonzero", "odd", "positive",
    "prime", "rational", "real", "transcendental", "zero",
]


def parse_sexpr(text: str):
    tokens = re.findall(r"\(|\)|[^\s()]+", text)
    pos = 0

    def parse():
        nonlocal pos
        if pos >= len(tokens):
            raise ValueError("unexpected end of recipe: " + text)
        tok = tokens[pos]
        pos += 1
        if tok == "(":
            out = []
            while True:
                if pos >= len(tokens):
                    raise ValueError("unclosed '(' in recipe: " + text)
                if tokens[pos] == ")":
                    pos += 1
                    return out
                out.append(parse())
        if tok == ")":
            raise ValueError("unexpected ')' in recipe: " + text)
        return tok

    node = parse()
    if pos != len(tokens):
        raise ValueError("trailing tokens in recipe: " + text)
    return node


def build_sympy(node, sp):
    if isinstance(node, str):
        raise ValueError("atom outside operator: " + node)
    op = node[0]
    args = node[1:]

    def ev(a):
        return build_sympy(a, sp)

    if op == "sym":
        return sp.Symbol(args[0])
    if op == "int":
        return sp.Integer(int(args[0]))
    if op == "rat":
        return sp.Rational(int(args[0]), int(args[1]))
    if op == "I":
        return sp.I
    if op == "E":
        return sp.E
    if op == "pi":
        return sp.pi
    if op == "add":
        return sp.Add(*[ev(a) for a in args])
    if op == "mul":
        return sp.Mul(*[ev(a) for a in args])
    if op == "pow":
        return sp.Pow(ev(args[0]), ev(args[1]))
    if op == "sub":
        return ev(args[0]) - ev(args[1])
    if op == "exp":
        return sp.exp(ev(args[0]))
    if op == "log":
        return sp.log(ev(args[0]))
    raise ValueError("unknown op: " + op)


def contains_nonfinite(expr, sp) -> bool:
    return bool(expr.has(sp.zoo, sp.oo, -sp.oo, sp.nan, sp.S.ComplexInfinity))


def curated_recipes():
    return [
        "(E)", "(pi)", "(I)", "(int 2)", "(rat 1 2)",
        "(exp (int 0))", "(exp (int 1))", "(exp (int -1))",
        "(exp (int 2))", "(exp (rat 1 2))", "(exp (I))",
        "(add (int 1) (I))", "(add (int 1) (I))",
        "(exp (sym x))", "(exp (mul (int 2) (sym x)))",
        "(exp (add (sym x) (sym y)))",
        "(exp (log (sym x)))", "(exp (add (log (sym x)) (sym y)))",
        "(exp (mul (int 2) (log (sym x))))",
        "(exp (add (mul (int 3) (log (sym x))) (mul (int 2) (log (sym y)))))",
        "(exp (add (log (sym x)) (log (sym y))))",
        "(exp (add (add (log (sym x)) (log (sym y))) (int 1)))",
        "(exp (add (log (sym x)) (int 2)))",
        "(exp (mul (I) (pi)))",
        "(exp (mul (int 2) (I) (pi)))",
        "(exp (mul (int -1) (I) (pi)))",
        "(exp (mul (int 4) (I) (pi)))",
        "(exp (mul (rat 1 2) (I) (pi)))",
        "(exp (mul (rat 3 2) (I) (pi)))",
        "(exp (mul (rat 5 2) (I) (pi)))",
        "(exp (mul (rat -1 2) (I) (pi)))",
        "(exp (mul (rat 1 3) (I) (pi)))",
        "(exp (mul (rat 5 3) (I) (pi)))",
        "(exp (mul (rat 2 3) (I) (pi)))",
        "(exp (mul (rat 1 4) (I) (pi)))",
        "(log (sym x))", "(log (int 2))", "(log (int 3))", "(log (int 1))",
        "(log (E))", "(log (exp (sym x)))", "(log (exp (int 2)))",
        "(log (int -2))", "(log (rat 1 2))", "(log (rat -1 2))",
        "(log (I))", "(log (mul (int -1) (I)))",
        "(log (mul (int 2) (I)))", "(log (mul (int -2) (I)))",
        "(log (mul (int 3) (I)))", "(log (mul (int -3) (I)))",
        "(log (add (int 2) (mul (int 2) (I))))",
        "(log (add (int 2) (mul (int -2) (I))))",
        "(log (add (int -2) (mul (int 2) (I))))",
        "(log (add (int -2) (mul (int -2) (I))))",
        "(log (add (int 4) (mul (int 4) (I))))",
        "(log (add (int 1) (I)))",
        "(log (add (rat 1 2) (mul (rat 1 2) (I))))",
        "(log (pow (int 2) (rat 1 2)))",
        "(pow (E) (sym x))", "(pow (E) (int 2))",
        "(pow (exp (sym x)) (int 2))",
        "(pow (exp (int 2)) (sym x))",
        "(pow (exp (sym x)) (sym y))",
        "(pow (exp (sym x)) (int -1))",
        "(mul (sym x) (exp (sym x)))",
        "(add (int 2) (E))", "(add (sym x) (E))",
        "(mul (I) (pi))",
        "(add (log (int 2)) (mul (I) (pi)))",
        "(mul (pi) (sym x))",
        "(mul (int 2) (exp (sym x)))",
        "(mul (rat 1 2) (exp (sym x)))",
    ]


def random_expr(rng: random.Random, sp, depth: int, allow_log: bool = True):
    if depth <= 0 or rng.random() < 0.35:
        r = rng.random()
        if r < 0.35:
            return sp.Symbol(rng.choice(["x", "y", "z"]))
        if r < 0.60:
            return sp.Integer(rng.randint(-3, 3))
        if r < 0.72:
            return sp.Rational(rng.choice([-3, -2, -1, 1, 2, 3]), rng.randint(1, 4))
        if r < 0.82:
            return sp.I
        if r < 0.91:
            return sp.pi
        return sp.E
    kind = rng.choice(["add", "mul", "exp", "log", "pow"])
    if kind in ("add", "mul"):
        n = rng.randint(2, 3)
        return (sp.Add if kind == "add" else sp.Mul)(
            *[random_expr(rng, sp, depth - 1) for _ in range(n)])
    if kind == "exp":
        return sp.exp(random_expr(rng, sp, depth - 1))
    if kind == "log":
        if not allow_log:
            return sp.Symbol("x")
        return sp.log(random_expr(rng, sp, depth - 1))
    b = random_expr(rng, sp, depth - 1)
    if rng.random() < 0.6:
        e = sp.Integer(rng.choice([-2, -1, 0, 1, 2, 3]))
    else:
        e = sp.Rational(rng.choice([-1, 1]), rng.choice([2, 3]))
    return sp.Pow(b, e)


def recipe_of(expr, sp) -> str:
    if expr.is_Symbol:
        return "(sym %s)" % expr.name
    if expr.is_Integer:
        return "(int %d)" % int(expr)
    if expr.is_Rational:
        return "(rat %d %d)" % (int(expr.p), int(expr.q))
    if expr is sp.I:
        return "(I)"
    if expr is sp.E:
        return "(E)"
    if expr is sp.pi:
        return "(pi)"
    if expr.is_Add:
        return "(add %s)" % " ".join(recipe_of(a, sp) for a in expr.args)
    if expr.is_Mul:
        return "(mul %s)" % " ".join(recipe_of(a, sp) for a in expr.args)
    if expr.is_Pow:
        return "(pow %s %s)" % (recipe_of(expr.base, sp), recipe_of(expr.exp, sp))
    if expr.func is sp.exp:
        return "(exp %s)" % recipe_of(expr.args[0], sp)
    if expr.func is sp.log:
        return "(log %s)" % recipe_of(expr.args[0], sp)
    raise ValueError("cannot encode expression: %r" % expr)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--random", type=int, default=120)
    ap.add_argument("--seed", type=int, default=20261227)
    args = ap.parse_args()

    stub = ensure_version_stub()
    sp = import_sympy(stub)

    recipes = list(curated_recipes())
    rng = random.Random(args.seed)
    seen = set(recipes)
    attempts = 0
    while len(recipes) - len(curated_recipes()) < args.random and attempts < args.random * 20:
        attempts += 1
        e = random_expr(rng, sp, 3)
        if contains_nonfinite(e, sp):
            continue
        try:
            rec = recipe_of(e, sp)
        except ValueError:
            continue
        if rec in seen:
            continue
        seen.add(rec)
        recipes.append(rec)

    lines = []
    assump_lines = []
    eval_lines = []
    for rec in recipes:
        node = parse_sexpr(rec)
        try:
            expr = build_sympy(node, sp)
        except Exception:
            continue
        if contains_nonfinite(expr, sp):
            continue
        lines.append("%s\t%s\t%s\n" % (rec, str(expr), sp.srepr(expr)))
        for fact in FACTS:
            val = getattr(expr, "is_" + fact)
            sval = "True" if val is True else ("False" if val is False else "None")
            assump_lines.append("%s\t%s\t%s\n" % (rec, fact, sval))
        # numeric evalf goldens for numeric expressions
        if expr.is_number and not contains_nonfinite(expr, sp):
            try:
                ev = sp.N(expr, 15)
            except Exception:
                continue
            if contains_nonfinite(ev, sp):
                continue
            erec = "(evalf %s 15)" % rec
            eval_lines.append("%s\t%s\t%s\n" % (erec, str(ev), sp.srepr(ev)))

    GOLDEN_FILE.write_text("".join(lines), encoding="utf-8")
    ASSUMPTIONS_FILE.write_text("".join(assump_lines), encoding="utf-8")
    EVALF_FILE.write_text("".join(eval_lines), encoding="utf-8")
    print("wrote %d elementary, %d assumption, %d evalf rows" %
          (len(lines), len(assump_lines), len(eval_lines)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())