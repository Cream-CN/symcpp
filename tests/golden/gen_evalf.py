#!/usr/bin/env python3
"""Regenerate tests/golden/golden_evalf.tsv from the frozen SymPy checkout.

Every recipe is an expression that *contains* an evalf / evalf-chop /
evalf-strict call, so the result of evaluating the recipe is what
``Expr.evalf`` returns.  Columns are recipe<TAB>str<TAB>srepr, the same
format as golden.tsv, and the C++ side is replayed by the same runner.

Usage:
    python tests/golden/gen_evalf.py [--random N] [--seed S]
"""
from __future__ import annotations

import argparse
import random
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # keep __pycache__ out of the checkout

ROOT = Path(__file__).resolve().parents[2]
GOLDEN_DIR = Path(__file__).resolve().parent
GOLDEN_FILE = GOLDEN_DIR / "golden_evalf.tsv"

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))


def ensure_version_stub():
    """Make a shallow checkout importable; returns the file to remove later."""
    version_file = ROOT / "sympy" / "_version.py"
    if version_file.exists():
        return None
    version_file.write_text(
        "__commit_id__ = None\n"
        "__version__ = '1.15.dev0+g0e98924aa6.uninstalled'\n",
        encoding="utf-8",
    )
    return version_file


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
    if op == "sym":
        return sp.Symbol(args[0])
    if op == "int":
        return sp.Integer(int(args[0]))
    if op == "rat":
        return sp.Rational(int(args[0]), int(args[1]))
    if op == "float":
        if len(args) == 1:
            return sp.Float(args[0])
        return sp.Float(args[0], int(args[1]))
    if op == "floatp":
        return sp.Float(args[0], precision=int(args[1]))
    if op == "I":
        return sp.I
    if op == "add":
        return sp.Add(*[build_sympy(a, sp) for a in args])
    if op == "mul":
        return sp.Mul(*[build_sympy(a, sp) for a in args])
    if op == "pow":
        return sp.Pow(build_sympy(args[0], sp), build_sympy(args[1], sp))
    if op == "sub":
        return build_sympy(args[0], sp) - build_sympy(args[1], sp)
    if op in ("evalf", "evalf-chop", "evalf-strict"):
        e = build_sympy(args[0], sp)
        n = int(args[1]) if len(args) >= 2 else 15
        maxn = int(args[2]) if len(args) >= 3 else 100
        return e.evalf(n, maxn=maxn, chop=(op == "evalf-chop"),
                       strict=(op == "evalf-strict"))
    raise ValueError("unknown op: " + op)


CURATED = [
    # exact numbers -> floats
    "(evalf (int 2))",
    "(evalf (int -1))",
    "(evalf (int 0))",
    "(evalf (int 7) 30)",
    "(evalf (rat 1 3))",
    "(evalf (rat 1 3) 5)",
    "(evalf (rat 1 3) 30)",
    "(evalf (rat -7 2) 10)",
    "(evalf (rat 1 2) 30)",
    "(evalf (I))",
    "(evalf (I) 30)",
    "(evalf (add (int 2) (mul (int 3) (I))) 30)",
    "(evalf (add (rat 1 3) (mul (rat -2 7) (I))) 20)",
    "(evalf (add (float 2.5) (mul (float -1.25) (I))) 15)",
    # Float inputs
    "(evalf (float 1.5) 30)",
    "(evalf (float 1.234567890123456789) 30)",
    "(evalf (float 1.234567890123456789) 15)",
    "(evalf (float 0.0))",
    "(evalf (float 1e-30))",
    "(evalf-chop (float 1e-30) 15)",
    "(evalf-chop (add (int 1) (mul (float 1e-20) (I))) 15)",
    "(evalf (add (int 1) (mul (float 1e-20) (I))) 15)",
    "(evalf (mul (float 1.5) (float 2.25)) 30)",
    # powers
    "(evalf (pow (int 2) (rat 1 2)) 30)",
    "(evalf (pow (int 2) (rat 1 3)) 15)",
    "(evalf (pow (int 2) (rat 5 2)) 30)",
    "(evalf (pow (int 2) (rat -1 2)) 20)",
    "(evalf (pow (rat 3 2) (rat 1 2)) 30)",
    "(evalf (pow (rat 27 8) (rat 2 5)) 20)",
    "(evalf (pow (int 9) (rat 5 2)) 15)",
    "(evalf (pow (int 2) (int 10)))",
    "(evalf (pow (int 2) (int -3)))",
    "(evalf (pow (float 2.0) (float 0.5)) 30)",
    "(evalf (pow (float 10.0) (float 40.0)) 15)",
    "(evalf (pow (float 10.0) (float 40.0)) 50)",
    "(evalf (pow (float -2.0) (rat 1 2)) 30)",
    "(evalf (pow (float 0.5) (float 2.0)))",
    "(evalf (pow (float 2.0) (float -0.5)) 30)",
    "(evalf (pow (add (int 1) (mul (int 2) (I))) (rat 1 2)) 30)",
    "(evalf (pow (add (int 1) (mul (int 2) (I))) (rat 3 2)) 30)",
    "(evalf (pow (add (int 3) (mul (int 4) (I))) (int 2)))",
    "(evalf (pow (add (int 3) (mul (int 4) (I))) (rat 5 2)) 20)",
    "(evalf (pow (mul (int 2) (I)) (int 4)))",
    "(evalf (pow (mul (int 2) (I)) (int 5)))",
    # sums / products of irrationals and complex values
    "(evalf (add (pow (int 2) (rat 1 2)) (pow (int 3) (rat 1 2)) (pow (int 5) (rat 1 2))) 30)",
    "(evalf (add (pow (int 2) (rat 1 2)) (mul (pow (int 3) (rat 1 2)) (I)) (rat 1 7)) 25)",
    "(evalf (mul (pow (int 2) (rat 1 2)) (pow (int 3) (rat 1 2)) (rat 7 5)) 30)",
    "(evalf (mul (add (int 1) (I)) (add (int 2) (mul (int -3) (I)))) 30)",
    # symbolic expressions keep symbols, numbers become floats
    "(evalf (sym x))",
    "(evalf (add (sym x) (int 1)))",
    "(evalf (add (sym x) (int 1)) 5)",
    "(evalf (add (sym x) (rat 1 3)) 30)",
    "(evalf (mul (add (sym x) (int 1)) (rat 1 3)) 5)",
    "(evalf (mul (float 1.5) (sym x)))",
    "(evalf (mul (rat 3 2) (sym x)) 30)",
    "(evalf (mul (int -2) (sym x)))",
    "(evalf (mul (int -1) (sym x)))",
    "(evalf (add (mul (int -1) (sym x)) (mul (int -1) (sym y))))",
    "(evalf (mul (int -1) (sym x) (sym y)))",
    "(evalf (pow (add (sym x) (int 1)) (int 2)))",
    "(evalf (pow (pow (sym x) (int 2)) (rat 1 2)))",
    "(evalf (mul (int 2) (mul (I) (sym x))) 10)",
    "(evalf (mul (add (int 1) (I)) (sym x)))",
    "(evalf (mul (add (rat 1 3) (I)) (sym x)) 30)",
    "(evalf (mul (pow (sym x) (int 2)) (I)) 10)",
    "(evalf (mul (add (sym x) (sym y)) (int -1)))",
    "(evalf (mul (add (sym x) (float 1.5)) (int 3)) 10)",
    "(evalf (pow (sym x) (float 2.5)) 30)",
    "(evalf-chop (add (sym x) (int 1)) 15)",
    # strict mode on well-conditioned inputs
    "(evalf-strict (int 2))",
    "(evalf-strict (pow (int 2) (rat 1 2)) 30)",
    "(evalf-strict (add (rat 1 3) (mul (rat -2 7) (I))) 20)",
    # maxn argument
    "(evalf (pow (int 2) (rat 1 2)) 15 100)",
    "(evalf (pow (int 2) (rat 1 2)) 25 100)",
    # numeric rv.expand() paths inside Mul._eval_evalf (symbolic fallback):
    # distribution over a numeric Add, Pow expansion and fraction handling.
    "(evalf (mul (mul (I) (int -2)) (add (I) (int -4)) (sym x)) 5)",
    "(evalf (mul (pow (add (int 1) (I)) (int 3)) (mul (int 2) (I)) (sym x)) 10)",
    "(evalf (mul (pow (add (int 1) (I)) (int 2)) (add (int 1) (I)) (mul (float 2.0) (I)) (sym y)) 10)",
    "(evalf (mul (pow (add (int 1) (I)) (rat 5 2)) (mul (int 2) (I)) (sym x)) 10)",
    "(evalf (mul (pow (add (rat 3 4) (mul (rat 2 3) (I))) (int -2)) (sym x)) 10)",
    "(evalf (mul (pow (add (float 1.0) (I)) (int -3)) (sym x)) 10)",
    "(evalf (mul (pow (add (int -4) (I)) (int -2)) (pow (add (int 1) (I)) (rat 5 2)) (sym x)) 10)",
    "(evalf (mul (pow (mul (int 2) (I)) (add (int 1) (I))) (sym x)) 10)",
    # nested Add flatten order (coeff += o over the extended work list)
    "(evalf (mul (add (add (rat -2 6) (sym y)) (mul (float 1.5) (rat 2 2)) (mul (float 0.5) (rat -3 2))) (sym x)) 30)",
]

# Identifiers allowed to appear in srepr of an evalf result (outside quotes).
ALLOWED_TOKENS = {
    "Symbol", "Integer", "Rational", "Float", "Add", "Mul", "Pow",
    "I", "ImaginaryUnit", "precision",
}
_FLOAT_LITERAL = re.compile(r"'[^']*'")


def repr_is_supported(srepr_text: str) -> bool:
    stripped = _FLOAT_LITERAL.sub("''", srepr_text)
    for tok in re.findall(r"[A-Za-z_][A-Za-z0-9_]*", stripped):
        if tok not in ALLOWED_TOKENS:
            return False
    return True


def has_unsupported_node(node, sp) -> bool:
    """True if any subexpression is non-finite (nan/oo/-oo/zoo).

    This slice has no non-finite nodes: SymPy can collapse e.g.
    Pow(0, Rational(-3, 4)) -> zoo -> 0 while the C++ constructor raises on
    the intermediate 0**negative, so such recipes must not be generated.
    """
    if isinstance(node, str):
        return False
    op = node[0]
    args = node[1:]
    if op in ("evalf", "evalf-chop", "evalf-strict"):
        return has_unsupported_node(args[0], sp)
    for a in args:
        if isinstance(a, list) and has_unsupported_node(a, sp):
            return True
    try:
        e = build_sympy(node, sp)
    except Exception:
        return True
    try:
        if e.has(sp.nan, sp.oo, -sp.oo, sp.zoo):
            return True
    except Exception:
        return True
    return False


def random_expr_recipe(rng: random.Random, depth: int) -> str:
    if depth <= 0 or rng.random() < 0.35:
        r = rng.random()
        if r < 0.25:
            return "(sym %s)" % rng.choice(["x", "y"])
        if r < 0.55:
            return "(int %d)" % rng.randint(-5, 5)
        if r < 0.8:
            return "(rat %d %d)" % (rng.choice([-5, -3, -2, -1, 1, 2, 3, 5]),
                                    rng.randint(1, 6))
        if r < 0.9:
            return "(I)"
        return "(float %s)" % rng.choice(
            ["0.5", "1.5", "2.25", "1e-3", "-0.75", "3.0", "0.125", "2.5e2"])
    kind = rng.choice(["add", "add", "mul", "mul", "pow", "pow"])
    if kind in ("add", "mul"):
        n = rng.randint(2, 3)
        return "(%s %s)" % (kind, " ".join(random_expr_recipe(rng, depth - 1)
                                          for _ in range(n)))
    base = random_expr_recipe(rng, depth - 1)
    if rng.random() < 0.5:
        exp = "(int %d)" % rng.choice([-3, -2, -1, 0, 1, 2, 3])
    else:
        exp = "(rat %d %d)" % (rng.choice([-3, -2, -1, 1, 2, 3]),
                               rng.choice([2, 3, 4]))
    return "(pow %s %s)" % (base, exp)


def random_evalf_recipe(rng: random.Random) -> str:
    inner = random_expr_recipe(rng, rng.randint(1, 3))
    n = rng.choice([5, 8, 10, 15, 20, 30])
    op = rng.choice(["evalf", "evalf", "evalf", "evalf-chop"])
    return "(%s %s %d)" % (op, inner, n)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--random", type=int, default=0,
                    help="append N generated evalf recipes")
    ap.add_argument("--seed", type=int, default=20261227)
    opts = ap.parse_args()

    stub = ensure_version_stub()
    try:
        import sympy as sp

        recipes = list(CURATED)
        if opts.random > 0:
            rng = random.Random(opts.seed)
            seen = set(recipes)
            added = 0
            attempts = 0
            while added < opts.random and attempts < opts.random * 40:
                attempts += 1
                recipe = random_evalf_recipe(rng)
                if recipe in seen:
                    continue
                try:
                    pnode = parse_sexpr(recipe)
                    if has_unsupported_node(pnode, sp):
                        continue
                    e = build_sympy(pnode, sp)
                    s = str(e)
                    r = sp.srepr(e)
                except Exception:
                    continue
                if not repr_is_supported(r) or "\t" in s or "\n" in s or "\t" in r:
                    continue
                seen.add(recipe)
                recipes.append(recipe)
                added += 1
            if added < opts.random:
                print("warning: only generated %d/%d random evalf cases"
                      % (added, opts.random), file=sys.stderr)

        out = [
            "# Generated by tests/golden/gen_evalf.py from frozen SymPy",
            "# columns: recipe<TAB>str<TAB>srepr",
        ]
        count = 0
        for recipe in recipes:
            e = build_sympy(parse_sexpr(recipe), sp)
            s = str(e)
            r = sp.srepr(e)
            if not repr_is_supported(r):
                raise SystemExit("unsupported result in curated recipe: %s -> %s"
                                 % (recipe, r))
            if "\t" in s or "\n" in s or "\t" in r or "\n" in r:
                raise SystemExit("unsupported output characters in recipe: " + recipe)
            out.append("\t".join([recipe, s, r]))
            count += 1
        GOLDEN_FILE.write_text("\n".join(out) + "\n", encoding="utf-8")
        print("golden_evalf: wrote %d cases from sympy %s (%s)"
              % (count, sp.__version__, sp.__file__))
        return 0
    finally:
        if stub is not None and stub.exists():
            stub.unlink()


if __name__ == "__main__":
    raise SystemExit(main())