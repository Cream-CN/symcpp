#!/usr/bin/env python3
"""Regenerate tests/golden/golden_boolalg.tsv from the frozen SymPy checkout.

Usage:
    python tests/golden/gen_boolalg.py [--random N] [--seed S]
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
GOLDEN_FILE = GOLDEN_DIR / "golden_boolalg.tsv"

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))


def ensure_version_stub():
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


def build_sympy(node, sp, ba):
    if isinstance(node, str):
        raise ValueError("atom outside operator: " + node)
    op = node[0]
    args = node[1:]

    def ev(a):
        return build_sympy(a, sp, ba)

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
        return sp.Add(*[ev(a) for a in args])
    if op == "mul":
        return sp.Mul(*[ev(a) for a in args])
    if op == "pow":
        return sp.Pow(ev(args[0]), ev(args[1]))
    if op == "sub":
        return ev(args[0]) - ev(args[1])
    if op == "true":
        return sp.true
    if op == "false":
        return sp.false
    if op == "not":
        return ba.Not(ev(args[0]))
    if op == "and":
        return ba.And(*[ev(a) for a in args])
    if op == "or":
        return ba.Or(*[ev(a) for a in args])
    if op == "xor":
        return ba.Xor(*[ev(a) for a in args])
    if op == "xor-keep":
        return ba.Xor(*[ev(a) for a in args], remove_true=False)
    if op == "equiv":
        return ba.Equivalent(*[ev(a) for a in args])
    if op == "nand":
        return ba.Nand(*[ev(a) for a in args])
    if op == "nor":
        return ba.Nor(*[ev(a) for a in args])
    if op == "xnor":
        return ba.Xnor(*[ev(a) for a in args])
    if op == "exclusive":
        return ba.Exclusive(*[ev(a) for a in args])
    if op == "implies":
        return ba.Implies(ev(args[0]), ev(args[1]))
    if op == "ite":
        return ba.ITE(ev(args[0]), ev(args[1]), ev(args[2]))
    if op == "to-nnf":
        return ba.to_nnf(ev(args[0]))
    if op == "to-nnf-nosimp":
        return ba.to_nnf(ev(args[0]), simplify=False)
    if op == "to-nnf-dnf":
        return ba.to_nnf(ev(args[0]), form="dnf")
    if op == "to-nnf-cnf":
        return ba.to_nnf(ev(args[0]), form="cnf")
    if op == "to-nnf-nosimp-dnf":
        return ba.to_nnf(ev(args[0]), simplify=False, form="dnf")
    if op == "to-nnf-nosimp-cnf":
        return ba.to_nnf(ev(args[0]), simplify=False, form="cnf")
    if op == "to-cnf":
        return ba.to_cnf(ev(args[0]))
    if op == "to-cnf-simp":
        return ba.to_cnf(ev(args[0]), simplify=True)
    if op == "to-dnf":
        return ba.to_dnf(ev(args[0]))
    if op == "to-dnf-simp":
        return ba.to_dnf(ev(args[0]), simplify=True)
    if op == "to-anf":
        return ba.to_anf(ev(args[0]))
    if op == "to-anf-shallow":
        return ba.to_anf(ev(args[0]), deep=False)
    if op == "elim-impl":
        return ba.eliminate_implications(ev(args[0]))
    if op == "elim-impl-dnf":
        return ba.eliminate_implications(ev(args[0]), "dnf")
    if op == "elim-impl-cnf":
        return ba.eliminate_implications(ev(args[0]), "cnf")
    if op == "distribute-and-over-or":
        return ba.distribute_and_over_or(ev(args[0]))
    if op == "distribute-or-over-and":
        return ba.distribute_or_over_and(ev(args[0]))
    if op == "distribute-xor-over-and":
        return ba.distribute_xor_over_and(ev(args[0]))
    if op == "simplify-logic":
        return ba.simplify_logic(ev(args[0]))
    if op == "simplify-logic-cnf":
        return ba.simplify_logic(ev(args[0]), "cnf")
    if op == "simplify-logic-dnf":
        return ba.simplify_logic(ev(args[0]), "dnf")
    if op == "simplify-logic-dc":
        return ba.simplify_logic(ev(args[0]), dontcare=ev(args[1]))
    if op == "simplify-logic-dc-cnf":
        return ba.simplify_logic(ev(args[0]), "cnf", dontcare=ev(args[1]))
    if op == "simplify-logic-dc-dnf":
        return ba.simplify_logic(ev(args[0]), "dnf", dontcare=ev(args[1]))
    raise ValueError("unknown op: " + op)


X = "(sym x)"
Y = "(sym y)"
Z = "(sym z)"
W = "(sym w)"
T = "(true)"
F = "(false)"

CURATED = [
    T, F,
    "(and)", "(and x)", "(and x x)", "(and x y)", "(and y x)",
    "(and x (not x))", "(and x (true))", "(and x (false))",
    "(and (and x y) z)", "(and z (and x y))",
    "(and (int 1) x)", "(and (int 0) x)",
    "(or)", "(or x)", "(or x x)", "(or x y)", "(or x (not x))",
    "(or x (true))", "(or x (false))", "(or (or x y) z)",
    "(not (true))", "(not (false))", "(not x)", "(not (not x))",
    "(not (int 0))", "(not (int 1))", "(not (int 2))", "(not (rat 1 2))",
    "(not (float 0.0))", "(not (float 1.5))",
    "(not (and x y))", "(not (or x y))", "(not (implies x y))",
    "(not (equiv x y))", "(not (ite x y z))",
    "(xor)", "(xor x)", "(xor x x)", "(xor x y)", "(xor x (true))",
    "(xor x (false))", "(xor (true) x)", "(xor x y z)",
    "(xor x (xor y z))", "(xor x y (not x))", "(xor (not x) x y)",
    "(xor-keep (true))", "(xor-keep x (true))", "(xor-keep x y (true))",
    "(xor (int 0) x)", "(xor (int 1) x)", "(xor (int 2) x)",
    "(nand x y)", "(nand x (true))", "(nand x (false))", "(nand x)",
    "(nor x y)", "(nor x (true))", "(nor x (false))", "(nor x)",
    "(xnor x y)", "(xnor x (true))", "(xnor x (false))", "(xnor x)",
    "(exclusive x y)", "(exclusive x y z)", "(exclusive (false) (true) (true))",
    "(exclusive (true) (true))", "(exclusive x)",
    "(implies x y)", "(implies x x)", "(implies x z)",
    "(implies (true) x)", "(implies (false) x)", "(implies x (true))",
    "(implies x (false))", "(implies (true) (false))", "(implies (false) (false))",
    "(implies (int 0) x)", "(implies (int 1) x)", "(implies x (int 0))",
    "(implies x (int 2))", "(implies (rat 1 2) x)", "(implies (float 0.0) x)",
    "(equiv x y)", "(equiv x y z)", "(equiv x (true))", "(equiv x (false))",
    "(equiv x x)", "(equiv x)", "(equiv)", "(equiv (true) (false))",
    "(equiv x y (true))", "(equiv x y (false))", "(equiv x y (true) (false))",
    "(equiv (int 0) x)", "(equiv (int 1) x)", "(equiv (int 2) x)",
    "(ite x y z)", "(ite (true) x y)", "(ite (false) x y)",
    "(ite x y y)", "(ite x (true) (false))", "(ite x (false) (true))",
    "(ite x (true) y)", "(ite x (false) y)", "(ite x y (true))",
    # printing / precedence pairs
    "(and z (or x y))", "(or z (and x y))", "(and z (xor x y))",
    "(or z (xor x y))", "(xor z (or x y))", "(xor z (and x y))",
    "(and (implies x y) z)", "(or (equiv x y) z)",
    "(and (ite x y z) w)", "(not (implies x y))", "(not (ite x y z))",
    "(implies (and x y) z)", "(equiv (or x y) (and z w))",
    "(ite (and x y) (or z w) (not x))",
    "(not I)", "(xor I x)", "(equiv I x)", "(implies x I)", "(implies I x)",
    # conversions
    "(to-nnf (not (and (and (true) x) (or x (false)))))",
    "(to-nnf (not (or x y)))",
    "(to-nnf (implies x y))", "(to-nnf (equiv x y))",
    "(to-nnf (xor x y))", "(to-nnf (xor x y z))",
    "(to-nnf (ite x y z))",
    "(to-nnf (xor x (not x)))",
    "(to-nnf-dnf (xor x y))", "(to-nnf-dnf (xor x y z))",
    "(to-nnf-dnf (xor x (not x)))", "(to-nnf-dnf (not (equiv x y)))",
    "(to-nnf-cnf (xor x y))", "(to-nnf-cnf (xor x y z))",
    "(to-nnf-nosimp (not (or x y)))",
    "(to-nnf-nosimp-dnf (xor x y z))",
    "(to-nnf-nosimp-cnf (xor x y z))",
    "(to-cnf (implies x y))", "(to-dnf (implies x y))",
    "(to-cnf (equiv x y))", "(to-dnf (equiv x y))",
    "(to-cnf (ite x y z))", "(to-dnf (ite x y z))",
    "(to-cnf (xor x y))", "(to-dnf (xor x y))",
    "(to-cnf (or x (and y z)))", "(to-dnf (and x (or y z)))",
    "(to-cnf-simp (or x (and y z)))", "(to-dnf-simp (and x (or y z)))",
    "(to-anf (not x))", "(to-anf (not (or x y)))",
    "(to-anf (and x (or y z)))", "(to-anf (or x (and y z)))",
    "(to-anf (implies x y))", "(to-anf (equiv x y))",
    "(to-anf (xor x y))", "(to-anf (xor x y z))",
    "(to-anf (ite x y z))", "(to-anf-shallow (and x (or y z)))",
    "(to-anf-shallow (not (and x y)))",
    "(elim-impl (implies x y))", "(elim-impl-dnf (implies x y))",
    "(elim-impl-cnf (equiv x y))",
    "(distribute-and-over-or (or x (and y z)))",
    "(distribute-or-over-and (and x (or y z)))",
    "(distribute-xor-over-and (and x (xor y z)))",
    "(distribute-and-over-or (and (or x (and y z)) w))",
    "(distribute-or-over-and (or (and x (or y z)) w))",
    "(distribute-xor-over-and (xor (and x (xor y z)) w))",
    # simplify_logic
    "(simplify-logic (or (and (not x) (not y)) (and (and (not x) (not y)) z)))",
    "(simplify-logic (and (and x y) (and x (not y))))",
    "(simplify-logic (and (or x y) (or x (not y))))",
    "(simplify-logic-cnf (and (or x y) (or x (not y))))",
    "(simplify-logic-cnf (or x y))",
    "(simplify-logic (and x (not x)))",
    "(simplify-logic (or x (not x)))",
    "(simplify-logic (xor x y))",
    "(simplify-logic (equiv x y))",
    "(simplify-logic (implies x y))",
    "(simplify-logic (ite x y z))",
    "(simplify-logic-cnf (equiv x y))",
    "(simplify-logic-dnf (equiv x y))",
    "(simplify-logic-cnf (xor x y))",
    "(simplify-logic-dnf (xor x y))",
    "(simplify-logic (or (and x y) (and (not x) y) (and x (not y))))",
    "(simplify-logic (or (and x y) (and (not x) (not y))))",
    "(simplify-logic-cnf (or (and x y) (and (not x) (not y))))",
    "(simplify-logic-dnf (and (or x y) (or (not x) (not y))))",
    "(simplify-logic-dc (or x y) y)",
    "(simplify-logic-dc-cnf (or x y) y)",
    "(simplify-logic-dc-dnf (or x y) y)",
    "(simplify-logic-dc (or (and x (not y)) (and x y)) (or (and x (not y)) (and x y)))",
    "(simplify-logic (and x (or y (and (not y) z))))",
    "(simplify-logic (or (and x y) (and (not x) z) (and y z)))",
    "(simplify-logic (or (and (not x) (not y) (not z)) (and (not x) (not y) z)))",
    "(simplify-logic (xor x y z))",
    "(simplify-logic (or (implies x y) (equiv x z)))",
    "(simplify-logic-cnf (or (implies x y) (equiv x z)))",
    "(simplify-logic-dnf (or (implies x y) (equiv x z)))",
    "(simplify-logic-cnf (and x y))",
    "(simplify-logic-dnf (or x y))",
    "(simplify-logic-cnf (and (or x y) z))",
    "(simplify-logic (ite x (true) y))",
    "(simplify-logic-cnf (ite x (true) y))",
    "(simplify-logic-dnf (ite x (true) y))",
    "(simplify-logic (ite x y (false)))",
    "(simplify-logic-cnf (ite x y (false)))",
    "(simplify-logic-dnf (ite x y (false)))",
    "(simplify-logic (ite (true) x y))",
    "(simplify-logic (ite (false) x y))",
    "(simplify-logic (ite x (true) (false)))",
    "(simplify-logic (ite x (false) (true)))",
    "(simplify-logic (ite x y y))",
]


def rand_expr(rng, vars_, depth):
    if depth <= 0 or rng.random() < 0.28:
        r = rng.random()
        if r < 0.12:
            return rng.choice([["true"], ["false"], ["int", "0"], ["int", "1"]])
        return ["sym", rng.choice(vars_)]
    kind = rng.choice(["and", "or", "not", "xor", "implies", "equiv", "ite", "nand", "nor", "xnor"])
    if kind == "not":
        return ["not", rand_expr(rng, vars_, depth - 1)]
    if kind in ("and", "or", "xor", "equiv"):
        k = rng.choice([0, 1, 1, 2, 2, 2, 3])
        return [kind] + [rand_expr(rng, vars_, depth - 1) for _ in range(k)]
    if kind == "ite":
        return ["ite", rand_expr(rng, vars_, depth - 1),
                rand_expr(rng, vars_, depth - 1), rand_expr(rng, vars_, depth - 1)]
    if kind == "implies":
        return ["implies", rand_expr(rng, vars_, depth - 1),
                rand_expr(rng, vars_, depth - 1)]
    k = rng.choice([1, 2, 2, 3])
    return [kind] + [rand_expr(rng, vars_, depth - 1) for _ in range(k)]


def render(node):
    if isinstance(node, str):
        if node == "T":
            return "(true)"
        if node == "F":
            return "(false)"
        if node == "0":
            return "(int 0)"
        if node == "1":
            return "(int 1)"
        if node.startswith("var:"):
            return "(sym %s)" % node[4:]
        raise ValueError(node)
    parts = [node[0]]
    for x in node[1:]:
        if isinstance(x, list):
            parts.append(render(x))
        else:
            parts.append(x)
    return "(" + " ".join(parts) + ")"


def normalize_recipe(node):
    """Allow CURATED shorthand x/y/z/w in place of (sym x) etc."""
    if isinstance(node, str):
        return node
    if node[0] == "sym":
        return node
    return [node[0]] + [
        ["sym", a] if isinstance(a, str) and a in ("x", "y", "z", "w")
        else (["I"] if a == "I" else normalize_recipe(a))
        for a in node[1:]
    ]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--random", type=int, default=0)
    parser.add_argument("--seed", type=int, default=20261227)
    args = parser.parse_args()

    stub = ensure_version_stub()
    try:
        sp = import_sympy_direct(stub)
        from sympy.logic import boolalg as ba
        recipes = list(CURATED)
        rng = random.Random(args.seed)
        for i in range(args.random):
            vars_ = ["x", "y", "z", "w"][:rng.choice([2, 3, 3, 4])]
            e = rand_expr(rng, vars_, rng.choice([1, 2, 2, 3]))
            base = render(e)
            recipes.append(base)
            mode = i % 9
            if mode == 1:
                recipes.append("(to-nnf %s)" % base)
            elif mode == 2:
                recipes.append("(to-nnf-dnf %s)" % base)
            elif mode == 3:
                recipes.append("(to-nnf-cnf %s)" % base)
            elif mode == 4:
                recipes.append("(to-cnf %s)" % base)
            elif mode == 5:
                recipes.append("(to-dnf %s)" % base)
            elif mode == 6 and len(vars_) <= 3:
                recipes.append("(to-anf %s)" % base)
            elif mode == 7 and len(vars_) <= 3:
                recipes.append("(simplify-logic %s)" % base)
            elif mode == 8 and len(vars_) <= 3:
                recipes.append("(simplify-logic-cnf %s)" % base)

        lines = []
        for rec in recipes:
            node = normalize_recipe(parse_sexpr(rec))
            rec = render(node)
            expr = build_sympy(node, sp, ba)
            s = str(expr)
            r = sp.srepr(expr)
            if "\t" in s or "\t" in r or "\n" in s or "\n" in r:
                raise ValueError("control character in golden output for " + rec)
            lines.append("%s\t%s\t%s" % (rec, s, r))
        GOLDEN_FILE.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print("wrote %d cases to %s" % (len(lines), GOLDEN_FILE))
    finally:
        if stub is not None and stub.exists():
            stub.unlink()


def import_sympy_direct(stub):
    from _sympyenv import import_sympy
    return import_sympy(stub)


if __name__ == "__main__":
    main()