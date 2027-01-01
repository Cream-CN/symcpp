#!/usr/bin/env python3
"""Regenerate tests/golden/golden_combinatorial*.tsv from the frozen SymPy checkout.

Usage:
    python tests/golden/gen_combinatorial.py [--random N] [--seed S]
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
GOLDEN_FILE = GOLDEN_DIR / "golden_combinatorial.tsv"
ASSUMPTIONS_FILE = GOLDEN_DIR / "golden_combinatorial_assumptions.tsv"
EVALF_FILE = GOLDEN_DIR / "golden_combinatorial_evalf.tsv"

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
    if op == "zoo":
        return sp.zoo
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
    if op == "factorial":
        return sp.factorial(ev(args[0]))
    if op == "subfactorial":
        return sp.subfactorial(ev(args[0]))
    if op == "factorial2":
        return sp.factorial2(ev(args[0]))
    if op == "rf":
        return sp.rf(ev(args[0]), ev(args[1]))
    if op == "ff":
        return sp.ff(ev(args[0]), ev(args[1]))
    if op == "binomial":
        return sp.binomial(ev(args[0]), ev(args[1]))
    raise ValueError("unknown op: " + op)


def curated_recipes():
    return [
        # factorial
        "(factorial (int 0))", "(factorial (int 1))", "(factorial (int 2))",
        "(factorial (int 3))", "(factorial (int 5))", "(factorial (int 10))",
        "(factorial (int 20))", "(factorial (int -1))", "(factorial (int -2))",
        "(factorial (rat 1 2))", "(factorial (rat -1 2))",
        "(factorial (rat 3 2))", "(factorial (rat 5 2))",
        "(factorial (rat -3 2))", "(factorial (rat 2 3))",
        "(factorial (sym x))", "(factorial (add (sym x) (int 1)))",
        "(factorial (mul (int 2) (sym x)))", "(factorial (pi))",
        "(factorial (E))", "(factorial (I))",
        # subfactorial
        "(subfactorial (int 0))", "(subfactorial (int 1))",
        "(subfactorial (int 2))", "(subfactorial (int 3))",
        "(subfactorial (int 4))", "(subfactorial (int 5))",
        "(subfactorial (int 6))", "(subfactorial (int 7))",
        "(subfactorial (int -1))", "(subfactorial (rat 1 2))",
        "(subfactorial (pi))", "(subfactorial (sym x))",
        "(subfactorial (add (sym x) (int 1)))",
        # factorial2
        "(factorial2 (int 0))", "(factorial2 (int 1))",
        "(factorial2 (int 2))", "(factorial2 (int 3))",
        "(factorial2 (int 4))", "(factorial2 (int 5))",
        "(factorial2 (int 6))", "(factorial2 (int 7))",
        "(factorial2 (int 8))", "(factorial2 (int 10))",
        "(factorial2 (int -1))", "(factorial2 (int -3))",
        "(factorial2 (int -5))", "(factorial2 (int -7))",
        "(factorial2 (int -9))", "(factorial2 (sym x))",
        "(factorial2 (add (sym x) (int 1)))",
        # RisingFactorial
        "(rf (sym x) (int 0))", "(rf (sym x) (int 1))",
        "(rf (sym x) (int 2))", "(rf (sym x) (int 3))",
        "(rf (sym x) (int -1))", "(rf (sym x) (int -2))",
        "(rf (sym x) (sym y))", "(rf (sym x) (rat 1 2))",
        "(rf (int 1) (int 5))", "(rf (int 1) (sym x))",
        "(rf (int 1) (int 0))", "(rf (int 1) (int -2))",
        "(rf (int 2) (int 3))", "(rf (int -2) (int 3))",
        "(rf (int 2) (int -3))", "(rf (int 0) (int 3))",
        "(rf (int -3) (int 3))", "(rf (rat 1 2) (int 2))",
        "(rf (rat 1 2) (int -2))", "(rf (int 2) (rat 1 2))",
        "(rf (int -2) (rat 1 2))", "(rf (int -2) (pi))",
        "(rf (add (sym x) (int 1)) (int 3))",
        # FallingFactorial
        "(ff (sym x) (int 0))", "(ff (sym x) (int 1))",
        "(ff (sym x) (int 2))", "(ff (sym x) (int 3))",
        "(ff (sym x) (int -1))", "(ff (sym x) (int -2))",
        "(ff (sym x) (sym y))", "(ff (sym x) (rat 1 2))",
        "(ff (int 2) (int 2))", "(ff (int -1) (int -1))",
        "(ff (int 0) (int 0))", "(ff (int 3) (int 3))",
        "(ff (int 1) (int 4))", "(ff (int -2) (int 3))",
        "(ff (int 2) (int -3))", "(ff (rat 1 2) (int 2))",
        "(ff (rat 1 2) (int -2))", "(ff (int -2) (rat 1 2))",
        "(ff (sym x) (sym x))", "(ff (int 2) (sym x))",
        "(ff (add (sym x) (int 1)) (int 3))",
        # binomial
        "(binomial (int 5) (int 0))", "(binomial (int 5) (int 1))",
        "(binomial (int 5) (int 2))", "(binomial (int 5) (int 5))",
        "(binomial (int 5) (int 6))", "(binomial (int 5) (int -1))",
        "(binomial (int -3) (int 2))", "(binomial (int -3) (int -2))",
        "(binomial (int -3) (int 5))", "(binomial (int -3) (int 4))",
        "(binomial (int 0) (int 0))", "(binomial (int 0) (int 1))",
        "(binomial (int 0) (int 2))", "(binomial (int 15) (int 8))",
        "(binomial (int 2) (int 3))", "(binomial (rat 1 2) (int 2))",
        "(binomial (rat 1 2) (int 3))", "(binomial (rat 5 4) (int 3))",
        "(binomial (rat -5 4) (int 3))",
        "(binomial (rat 5 4) (rat 1 4))",
        "(binomial (rat 1 2) (rat 1 2))",
        "(binomial (sym x) (int 3))", "(binomial (sym x) (int 2))",
        "(binomial (sym x) (int 0))", "(binomial (sym x) (int 1))",
        "(binomial (sym x) (int -1))", "(binomial (sym x) (sym y))",
        "(binomial (int 3) (sym x))", "(binomial (int -2) (sym x))",
        "(binomial (int -2) (int 3))", "(binomial (int -2) (rat 1 2))",
        "(binomial (int -2) (sym y))", "(binomial (int 0) (sym x))",
        "(binomial (pi) (int 3))", "(binomial (E) (int 2))",
        "(binomial (I) (int 3))", "(binomial (add (int 1) (I)) (int 2))",
        "(binomial (add (int 1) (I)) (int 3))",
        "(binomial (add (pi) (I)) (int 2))",
        # zoo and combinations
        "(zoo)", "(add (zoo) (int 1))", "(mul (zoo) (int 2))",
        "(add (sym x) (zoo))", "(mul (zoo) (sym x))",
        "(add (factorial (int 3)) (sym x))",
        "(mul (factorial (int 3)) (sym x))",
        "(add (binomial (sym x) (int 2)) (int 1))",
        "(add (binomial (pi) (int 3)) (sym x))",
    ]


def random_recipe(rng: random.Random, depth: int) -> str:
    def leaf():
        r = rng.random()
        if r < 0.35:
            return "(sym %s)" % rng.choice(["x", "y", "z"])
        if r < 0.65:
            return "(int %d)" % rng.randint(-3, 5)
        if r < 0.82:
            return "(rat %d %d)" % (rng.choice([-3, -1, 1, 3]), rng.choice([1, 2, 4]))
        if r < 0.90:
            return "(I)"
        if r < 0.95:
            return "(pi)"
        return "(E)"

    if depth <= 0 or rng.random() < 0.3:
        return leaf()
    kind = rng.choice([
        "add", "mul", "pow", "factorial", "subfactorial", "factorial2",
        "rf", "ff", "binomial",
    ])
    if kind in ("add", "mul"):
        n = rng.randint(2, 3)
        return "(%s %s)" % (kind, " ".join(random_recipe(rng, depth - 1) for _ in range(n)))
    if kind == "pow":
        b = random_recipe(rng, depth - 1)
        e = "(int %d)" % rng.choice([-2, -1, 0, 1, 2, 3])
        return "(pow %s %s)" % (b, e)
    if kind == "factorial":
        r = rng.random()
        if r < 0.45:
            arg = "(int %d)" % rng.randint(0, 8)
        elif r < 0.75:
            arg = "(sym %s)" % rng.choice(["x", "y"])
        else:
            arg = random_recipe(rng, max(depth - 2, 0))
        return "(factorial %s)" % arg
    if kind == "subfactorial":
        r = rng.random()
        if r < 0.6:
            arg = "(int %d)" % rng.randint(0, 7)
        elif r < 0.9:
            arg = "(sym %s)" % rng.choice(["x", "y"])
        else:
            arg = "(rat 1 2)"
        return "(subfactorial %s)" % arg
    if kind == "factorial2":
        r = rng.random()
        if r < 0.65:
            arg = "(int %d)" % rng.randint(-5, 9)
        elif r < 0.9:
            arg = "(sym %s)" % rng.choice(["x", "y"])
        else:
            arg = "(add (sym x) (int 1))"
        return "(factorial2 %s)" % arg
    if kind in ("rf", "ff"):
        r = rng.random()
        if r < 0.4:
            x = "(sym %s)" % rng.choice(["x", "y"])
        elif r < 0.6:
            x = "(add (sym x) (int %d))" % rng.randint(-2, 2)
        elif r < 0.8:
            x = "(int %d)" % rng.randint(-3, 4)
        else:
            x = "(rat %d %d)" % (rng.choice([-3, -1, 1, 3]), rng.choice([1, 2]))
        r2 = rng.random()
        if r2 < 0.7:
            k = "(int %d)" % rng.randint(-3, 4)
        elif r2 < 0.9:
            k = "(sym %s)" % rng.choice(["x", "y"])
        else:
            k = "(rat 1 2)"
        return "(%s %s %s)" % (kind, x, k)
    # binomial: k only int or symbol to stay in the non-gamma slice
    r = rng.random()
    if r < 0.35:
        n = "(sym %s)" % rng.choice(["x", "y"])
    elif r < 0.6:
        n = "(int %d)" % rng.randint(-4, 8)
    elif r < 0.8:
        n = "(rat %d %d)" % (rng.choice([-5, -1, 1, 5]), rng.choice([1, 2, 4]))
    elif r < 0.9:
        n = "(pi)"
    else:
        n = "(add (int 1) (I))"
    r2 = rng.random()
    if r2 < 0.75:
        k = "(int %d)" % rng.randint(-2, 5)
    else:
        k = "(sym %s)" % rng.choice(["x", "y"])
    return "(binomial %s %s)" % (n, k)


def has_bad_inf(expr, sp) -> bool:
    return bool(expr.has(sp.oo, -sp.oo, sp.nan))


def contains_nonfinite(expr, sp) -> bool:
    return bool(expr.has(sp.zoo, sp.oo, -sp.oo, sp.nan))


def evalf_supported(expr, sp) -> bool:
    if expr.has(sp.Float):
        return False
    for f in expr.atoms(sp.factorial):
        arg = f.args[0]
        if arg.is_Integer:
            if arg.is_negative:
                return False
            continue
        if arg.is_Rational and not arg.is_Integer and arg.q == 2:
            continue
        return False
    for f in expr.atoms(sp.RisingFactorial, sp.FallingFactorial):
        return False
    for f in expr.atoms(sp.binomial):
        # Unevaluated numeric binomials would dispatch to gamma upstream.
        if expr.is_number:
            return False
    return True


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--random", type=int, default=260)
    ap.add_argument("--seed", type=int, default=20261227)
    args = ap.parse_args()

    stub = ensure_version_stub()
    sp = import_sympy(stub)

    recipes = list(curated_recipes())
    rng = random.Random(args.seed)
    seen = set(recipes)
    attempts = 0
    while len(recipes) - len(curated_recipes()) < args.random and attempts < args.random * 30:
        attempts += 1
        rec = random_recipe(rng, 2)
        if rec in seen:
            continue
        try:
            node = parse_sexpr(rec)
            expr = build_sympy(node, sp)
        except Exception:
            continue
        if has_bad_inf(expr, sp) or expr.has(sp.zoo):
            continue
        if contains_nonfinite(expr, sp):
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
        if has_bad_inf(expr, sp):
            continue
        lines.append("%s\t%s\t%s\n" % (rec, str(expr), sp.srepr(expr)))
        for fact in FACTS:
            val = getattr(expr, "is_" + fact)
            sval = "True" if val is True else ("False" if val is False else "None")
            assump_lines.append("%s\t%s\t%s\n" % (rec, fact, sval))
        if (expr.is_number and not contains_nonfinite(expr, sp)
                and evalf_supported(expr, sp)):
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
    print("wrote %d combinatorial, %d assumption, %d evalf rows" %
          (len(lines), len(assump_lines), len(eval_lines)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())