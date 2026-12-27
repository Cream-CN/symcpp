#!/usr/bin/env python3
"""Regenerate tests/golden/golden.tsv from the frozen SymPy checkout.

The golden file is produced by the unmodified upstream SymPy at the commit
this fork tracks (0e98924aa6e5aee612cbe94dcce0f2af10583a86). The C++ library
never calls Python at runtime; this script only freezes expectations.

Usage:
    python tests/golden/gen_golden.py [--random N] [--seed S]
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
CASES_FILE = GOLDEN_DIR / "cases.txt"
GOLDEN_FILE = GOLDEN_DIR / "golden.tsv"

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
    if op == "add":
        return sp.Add(*[build_sympy(a, sp) for a in args])
    if op == "mul":
        return sp.Mul(*[build_sympy(a, sp) for a in args])
    if op == "pow":
        return sp.Pow(build_sympy(args[0], sp), build_sympy(args[1], sp))
    if op == "sub":
        return build_sympy(args[0], sp) - build_sympy(args[1], sp)
    raise ValueError("unknown op: " + op)


UNSUPPORTED_TOKENS = ("zoo", "nan", "oo", "ImaginaryUnit", "Float", "E**", "pi")


def random_recipe(rng: random.Random, depth: int) -> str:
    if depth <= 0 or rng.random() < 0.35:
        r = rng.random()
        if r < 0.45:
            return "(sym %s)" % rng.choice(["x", "y", "z"])
        if r < 0.75:
            return "(int %d)" % rng.randint(-4, 4)
        return "(rat %d %d)" % (rng.choice([-3, -2, -1, 1, 2, 3]), rng.randint(1, 5))
    kind = rng.choice(["add", "add", "mul", "mul", "pow"])
    if kind in ("add", "mul"):
        n = rng.randint(2, 3)
        return "(%s %s)" % (kind, " ".join(random_recipe(rng, depth - 1) for _ in range(n)))
    base = random_recipe(rng, depth - 1)
    if rng.random() < 0.65:
        exp = "(int %d)" % rng.choice([-2, -1, 0, 1, 2, 3])
    else:
        exp = "(rat %d %d)" % (rng.choice([1, -1]), rng.choice([2, 3]))
    return "(pow %s %s)" % (base, exp)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--random", type=int, default=0, help="append N generated recipes to cases.txt")
    ap.add_argument("--seed", type=int, default=20261227)
    opts = ap.parse_args()

    stub = ensure_version_stub()
    try:
        import sympy as sp

        existing = CASES_FILE.read_text(encoding="utf-8").splitlines()
        if opts.random > 0:
            rng = random.Random(opts.seed)
            seen = set(line.strip() for line in existing if line.strip() and not line.startswith("#"))
            added = 0
            attempts = 0
            while added < opts.random and attempts < opts.random * 20:
                attempts += 1
                recipe = random_recipe(rng, depth=rng.randint(1, 4))
                if recipe in seen:
                    continue
                try:
                    e = build_sympy(parse_sexpr(recipe), sp)
                except Exception:
                    continue
                s = str(e)
                r = sp.srepr(e)
                if any(tok in r for tok in UNSUPPORTED_TOKENS) or "\t" in s or "\t" in r:
                    continue
                seen.add(recipe)
                existing.append(recipe)
                added += 1
            CASES_FILE.write_text("\n".join(existing) + "\n", encoding="utf-8")

        lines = CASES_FILE.read_text(encoding="utf-8").splitlines()
        out = [
            "# Generated by tests/golden/gen_golden.py from frozen SymPy",
            "# columns: recipe<TAB>str<TAB>srepr",
        ]
        count = 0
        for raw in lines:
            recipe = raw.strip()
            if not recipe or recipe.startswith("#"):
                continue
            e = build_sympy(parse_sexpr(recipe), sp)
            s = str(e)
            r = sp.srepr(e)
            if "\t" in s or "\t" in r or "\n" in s or "\n" in r:
                raise SystemExit("unsupported output characters in recipe: " + recipe)
            out.append("\t".join([recipe, s, r]))
            count += 1
        GOLDEN_FILE.write_text("\n".join(out) + "\n", encoding="utf-8")
        print("golden: wrote %d cases from sympy %s (%s)" % (count, sp.__version__, sp.__file__))
        return 0
    finally:
        if stub is not None and stub.exists():
            stub.unlink()


if __name__ == "__main__":
    raise SystemExit(main())