#!/usr/bin/env python3
"""Regenerate tests/golden/golden_latex*.tsv from the frozen SymPy checkout.

Usage:
    python tests/golden/gen_latex.py [--random N] [--bool-random N] [--seed S]
"""
from __future__ import annotations

import argparse
import random
import re
import sys
import warnings
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parents[2]
GOLDEN_DIR = Path(__file__).resolve().parent
LATEX_FILE = GOLDEN_DIR / "golden_latex.tsv"
SETTINGS_FILE = GOLDEN_DIR / "golden_latex_settings.tsv"

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from _sympyenv import import_sympy, ensure_version_stub  # noqa: E402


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
    if op == "float":
        return sp.Float(args[0])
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
    if op == "true":
        return sp.true
    if op == "false":
        return sp.false
    if op == "not":
        return sp.Not(ev(args[0]))
    if op == "and":
        return sp.And(*[ev(a) for a in args])
    if op == "or":
        return sp.Or(*[ev(a) for a in args])
    if op == "xor":
        return sp.Xor(*[ev(a) for a in args])
    if op == "equiv":
        return sp.Equivalent(*[ev(a) for a in args])
    if op == "implies":
        return sp.Implies(ev(args[0]), ev(args[1]))
    if op == "ite":
        return sp.ITE(ev(args[0]), ev(args[1]), ev(args[2]))
    raise ValueError("unknown op: " + op)


def curated_recipes():
    return [
        # numbers and atoms
        "(int 0)", "(int 1)", "(int -1)", "(int 2)", "(int -3)", "(int 42)",
        "(rat 1 2)", "(rat -1 2)", "(rat 3 2)", "(rat -3 2)",
        "(rat 2 3)", "(rat -2 3)", "(rat 5 7)", "(rat -5 7)",
        "(float 0.5)", "(float -2.5)", "(float 3.14159)",
        "(float 1.5e-10)", "(float 1.5e10)", "(float 1e-20)",
        "(float 1.23456789012345)", "(float 123456789012345.0)",
        "(E)", "(pi)", "(I)", "(zoo)",
        # symbols and super/subscript/translation rules
        "(sym x)", "(sym y)", "(sym z)", "(sym a)", "(sym b)", "(sym c)",
        "(sym x1)", "(sym x_1)", "(sym x_12_y2^3)", "(sym x^a)",
        "(sym x__a^b)", "(sym x___y)", "(sym __x)", "(sym x_{a})",
        "(sym a{b})", "(sym sin)", "(sym alpha)", "(sym Alpha)",
        "(sym beta)", "(sym Gamma)", "(sym omega)", "(sym Omega)",
        "(sym epsilon)", "(sym varepsilon)", "(sym varkappa)",
        "(sym varphi)", "(sym varpi)", "(sym varrho)", "(sym varsigma)",
        "(sym vartheta)", "(sym lamda)", "(sym Lamda)", "(sym khi)",
        "(sym Khi)", "(sym omicron)", "(sym Omicron)",
        "(sym aleph)", "(sym hbar)", "(sym hslash)", "(sym wp)", "(sym ell)",
        "(sym alphahatdotprime)", "(sym xbar)", "(sym yvec)", "(sym ztilde)",
        "(sym tcal)", "(sym sbold)", "(sym nbm)", "(sym vnorm)",
        "(sym aavg)", "(sym babs)", "(sym cmag)", "(sym fscr)",
        "(sym alphahat)", "(sym xddot)", "(sym xdot)", "(sym xtilde)",
        "(sym xacute)", "(sym xgrave)", "(sym xbreve)", "(sym xcheck)",
        "(sym xmathring)", "(sym xdddot)", "(sym xddddot)", "(sym xfrak)",
        "(sym xprime)", "(sym xprm)",
        "(sym xcal)", "(sym xscr)", "(sym xbold)", "(sym xbm)",
        "(sym xnorm)", "(sym xavg)", "(sym xabs)", "(sym xmag)",
        "(sym xdot)", "(sym xddot)", "(sym xhat)", "(sym xvec)",
        # constants and arithmetic
        "(add (sym x) (sym y))", "(sub (sym x) (sym y))",
        "(sub (sym a) (sym b))",
        "(add (mul (int -1) (sym x)) (mul (int -1) (sym y)))",
        "(add (sym a) (mul (int -1) (sym b)))",
        "(add (mul (int -1) (sym a)) (sym b))",
        "(add (mul (int -1) (sym a)) (mul (int -1) (sym b)) (sym c))",
        "(sub (sym pi) (sym x))", "(sub (sym x) (pi))",
        "(add (rat 1 2) (mul (rat -1 4) (pi)))",
        "(add (int 1) (mul (int -2) (sym x)))",
        "(add (mul (int -2) (sym x)) (mul (int -3) (sym y)) (int 1))",
        "(mul (sym x) (sym y))", "(mul (int 2) (sym x) (sym y))",
        "(mul (rat 3 2) (sym x))", "(mul (rat -3 2) (sym x))",
        "(mul (rat 1 2) (sym x) (sym y))", "(mul (rat -1 2) (sym x) (sym y))",
        "(mul (pow (sym x) (int 2)) (sym y))",
        "(mul (int 3) (pow (sym x) (int 2)) (sym y))",
        "(mul (pow (sym x) (int 2)) (pow (sym y) (int 3)))",
        "(mul (sym a) (add (sym x) (int 1)))",
        "(mul (sym y) (add (sym x) (int 1)))",
        "(mul (pow (sym x) (int -2)) (sym y))",
        "(mul (pow (sym x) (int 2)) (pow (sym y) (int -3)))",
        "(mul (pow (sym x) (int -1)) (pow (sym y) (int -2)))",
        "(mul (pow (sym x) (rat -1 2)) (sym y))",
        "(mul (pow (sym x) (rat 1 2)) (sym y))",
        "(mul (exp (sym x)) (sym y))",
        "(mul (exp (mul (int -1) (sym x))) (sym y))",
        "(mul (exp (int -1)) (sym x))",
        "(mul (exp (rat -1 2)) (sym x))",
        "(mul (exp (mul (int -1) (pi))) (sym x))",
        "(mul (pow (sym x) (int -2)) (sym y) (sym z))",
        "(add (mul (sym x) (mul (int 2) (sym y))) (sym z))",
        "(sub (mul (sym x) (add (sym y) (int 1))) (sym z))",
        "(mul (sub (sym x) (int 1)) (add (sym y) (int 1)))",
        "(mul (add (sym x) (sym y)) (int 2) (sym z))",
        "(add (rat 1 2) (rat 1 3) (rat 1 7))",
        "(mul (rat 1 2) (rat 1 3) (sym x))",
        # powers, roots, fractions
        "(pow (sym x) (int 2))", "(pow (sym x) (int -2))",
        "(pow (sym x) (int -1))", "(pow (sym x) (int 3))",
        "(pow (sym x) (rat 1 2))", "(pow (sym x) (rat -1 2))",
        "(pow (sym x) (rat 1 3))", "(pow (sym x) (rat -1 3))",
        "(pow (sym x) (rat 2 3))", "(pow (sym x) (rat -2 3))",
        "(pow (sym x) (rat 3 2))", "(pow (sym x) (rat -3 2))",
        "(pow (sym x) (sym y))",
        "(pow (sym x) (mul (int -1) (sym y)))",
        "(pow (sym x) (add (int -1) (mul (int -1) (sym y))))",
        "(pow (add (sym x) (int 1)) (sym y))",
        "(pow (add (sym x) (int 1)) (rat 1 2))",
        "(pow (add (sym x) (int 1)) (rat -1 2))",
        "(pow (add (sym x) (int 1)) (rat -3 2))",
        "(pow (mul (int 2) (sym x)) (rat 1 2))",
        "(pow (mul (int 2) (sym x)) (rat 1 3))",
        "(pow (mul (sym x) (sym y)) (rat -1 2))",
        "(pow (sym x) (rat 2 5))",
        "(pow (pow (sym x) (int 2)) (int 3))",
        "(pow (sym x^a) (sym y))",
        "(pow (sym x_1) (int 2))",
        "(pow (sym alpha) (sym beta))",
        "(pow (pow (sym x) (sym y)) (sym z))",
        "(pow (sym x) (pow (sym y) (sym z)))",
        "(pow (pow (sym x) (sym y)) (int 2))",
        "(pow (float 2.0) (sym x))", "(pow (sym x) (float 2.0))",
        "(pow (float 2.0) (rat 1 2))", "(pow (sym x) (rat -1 2))",
        "(pow (pow (sym x) (int -1)) (sym y))",
        "(pow (rat 1 2) (sym y))", "(pow (rat -1 2) (sym y))",
        "(pow (rat 2 3) (sym y))", "(pow (rat -2 3) (sym y))",
        "(pow (rat 2 3) (int -2))", "(pow (rat -2 3) (int -3))",
        "(pow (rat 1 2) (rat -1 2))", "(pow (rat -1 2) (rat 1 2))",
        "(pow (int 2) (rat 1 2))", "(pow (int 2) (rat -1 2))",
        "(pow (int 8) (rat 2 3))",
        # functions and combinatorial
        "(exp (sym x))", "(exp (add (sym x) (sym y)))",
        "(exp (mul (sym x) (sym y)))", "(exp (int 2))",
        "(exp (int -1))", "(exp (int -2))", "(exp (rat -1 2))",
        "(exp (mul (int -1) (pi)))", "(exp (mul (sym x) (int 2)))",
        "(pow (exp (sym x)) (sym y))", "(pow (exp (sym x)) (int 2))",
        "(log (sym x))", "(log (add (sym x) (int 1)))",
        "(log (mul (int 2) (sym x)))", "(log (pow (sym x) (int 2)))",
        "(log (exp (sym x)))", "(exp (log (sym x)))",
        "(log (int 2))", "(log (pi))", "(log (E))",
        "(pow (log (sym x)) (sym y))", "(pow (log (sym x)) (int 2))",
        "(pow (log (sym x)) (rat 1 2))",
        "(factorial (sym x))", "(factorial (add (sym x) (int 1)))",
        "(factorial (mul (int 2) (sym x)))", "(factorial (exp (sym x)))",
        "(factorial (pow (sym x) (int 2)))", "(factorial (factorial (int 3)))",
        "(factorial (int 5))", "(factorial (rat 1 2))", "(factorial (pi))",
        "(pow (factorial (sym x)) (int 2))", "(pow (factorial (sym x)) (sym y))",
        "(subfactorial (sym x))", "(subfactorial (add (sym x) (int 1)))",
        "(pow (subfactorial (sym x)) (int 2))",
        "(factorial2 (sym x))", "(factorial2 (add (sym x) (int 1)))",
        "(pow (factorial2 (sym x)) (int 2))",
        "(binomial (sym x) (sym y))", "(binomial (pi) (int 3))",
        "(binomial (add (pi) (I)) (int 2))",
        "(binomial (int 5) (int 2))", "(binomial (add (sym x) (int 1)) (add (sym y) (int 1)))",
        "(pow (binomial (sym x) (sym y)) (int 2))",
        "(rf (sym x) (sym y))", "(rf (add (sym x) (int 1)) (add (sym y) (int 1)))",
        "(rf (sym x) (int 3))", "(pow (rf (sym x) (sym y)) (int 2))",
        "(ff (sym x) (sym y))", "(ff (add (sym x) (int 1)) (add (sym y) (int 1)))",
        "(ff (sym x) (int 3))", "(pow (ff (sym x) (sym y)) (int 2))",
        # Boolean logic
        "(true)", "(false)",
        "(and (sym p) (sym q))", "(and (sym p) (sym q) (sym r))",
        "(or (sym p) (sym q))", "(or (sym p) (sym q) (sym r))",
        "(and (sym p) (or (sym q) (sym r)))",
        "(or (and (sym p) (sym q)) (sym r))",
        "(and (sym p) (not (sym q)))",
        "(and (sym p) (not (and (sym q) (sym r))))",
        "(not (sym p))", "(not (and (sym p) (sym q)))",
        "(not (or (sym p) (sym q)))", "(not (not (sym p)))",
        "(not (implies (sym p) (sym q)))",
        "(not (equiv (sym p) (sym q)))",
        "(xor (sym p) (sym q))", "(xor (sym p) (sym q) (sym r))",
        "(implies (sym p) (sym q))",
        "(implies (and (sym p) (sym q)) (sym r))",
        "(equiv (sym p) (sym q))", "(equiv (sym p) (sym q) (sym r))",
        "(equiv (and (sym p) (sym q)) (sym r))",
        "(ite (sym p) (sym q) (sym r))",
        "(ite (and (sym p) (sym q)) (or (sym q) (sym r)) (not (sym r)))",
        "(and (ite (sym p) (sym q) (sym r)) (sym p))",
        # zoo products/adds already covered by combinatorial golden, keep a few
        "(add (zoo) (int 1))", "(mul (zoo) (int 2))",
        "(pow (zoo) (int 2))", "(pow (zoo) (int -1))",
    ]


def settings_curated_recipes():
    return [
        "(int 3)", "(int -3)", "(rat 3 2)", "(rat -3 2)",
        "(float 0.5)", "(float -2.5)", "(float 1.5e-10)",
        "(float 1.5e10)", "(float 1e-20)", "(float 123456789012345.0)",
        "(sym x)", "(sym alpha)", "(sym x_1)", "(sym x_12_y2^3)",
        "(sym x^a)", "(sym a__b^c)", "(sym alphahatdotprime)",
        "(I)", "(E)", "(pi)", "(zoo)",
        "(add (sym x) (sym y))", "(sub (sym x) (sym y))",
        "(add (rat 1 2) (rat 1 3))",
        "(mul (int 2) (sym x))", "(mul (sym x) (sym y))",
        "(mul (rat 3 2) (sym x))", "(mul (rat -3 2) (sym x))",
        "(mul (int 2) (sym x) (sym y))",
        "(mul (pow (sym x) (int 2)) (mul (int 3) (sym y)))",
        "(pow (sym x) (int 2))", "(pow (sym x) (int -2))",
        "(pow (sym x) (rat 1 2))", "(pow (sym x) (rat -1 2))",
        "(pow (sym x) (rat 1 3))", "(pow (sym x) (rat 2 3))",
        "(pow (sym x) (rat -2 3))", "(pow (add (sym x) (int 1)) (sym y))",
        "(pow (sym x^a) (sym y))", "(pow (sym x_1) (sym y))",
        "(pow (rat 2 3) (sym y))", "(pow (rat 1 2) (sym y))",
        "(pow (factorial (sym x)) (rat 1 2))",
        "(log (sym x))", "(log (add (sym x) (int 1)))",
        "(pow (log (sym x)) (rat 1 2))",
        "(exp (sym x))", "(pow (exp (sym x)) (sym y))",
        "(factorial (sym x))", "(factorial (add (sym x) (int 1)))",
        "(factorial (factorial (sym x)))",
        "(subfactorial (sym x))", "(factorial2 (sym x))",
        "(binomial (sym x) (sym y))", "(rf (sym x) (sym y))",
        "(ff (sym x) (sym y))", "(pow (binomial (sym x) (sym y)) (int 2))",
        "(mul (sym x) (sym y) (sym z))", "(mul (sym a) (sym b) (sym c) (sym d))",
        "(mul (add (sym x) (int 1)) (add (sym y) (int 2)) (int 7))",
        "(mul (sym x) (add (sym y) (sym z)) (int 7))",
        "(mul (pow (sym x) (int 2)) (pow (sym y) (int 3)) (int 5))",
        "(mul (sym x) (sym y) (sym z) (sym a) (sym b))",
        "(add (sym p) (sym q))", "(and (sym p) (or (sym q) (sym r)))",
        "(not (and (sym p) (sym q)))", "(implies (sym p) (sym q))",
        "(ite (sym p) (sym q) (sym r))",
        "(mul (exp (mul (int -1) (sym x))) (sym y))",
        "(mul (exp (int -1)) (sym x))",
    ]


def curated_settings():
    return [
        {"mode": "inline"},
        {"mode": "equation"},
        {"mode": "equation*"},
        {"itex": True},
        {"mode": "equation", "itex": True},
        {"mode": "inline", "itex": True},
        {"mode": "inline", "fold_short_frac": False},
        {"fold_short_frac": True},
        {"fold_short_frac": False},
        {"fold_frac_powers": True},
        {"root_notation": False},
        {"fold_frac_powers": True, "root_notation": False},
        {"ln_notation": True},
        {"fold_func_brackets": True},
        {"mul_symbol": "dot"},
        {"mul_symbol": "times"},
        {"mul_symbol": "ldot"},
        {"mul_symbol": "\\,"},
        {"mul_symbol": " "},
        {"mul_symbol": ""},
        {"imaginary_unit": "j"},
        {"imaginary_unit": "ri"},
        {"imaginary_unit": "ti"},
        {"imaginary_unit": "rj"},
        {"imaginary_unit": "tj"},
        {"imaginary_unit": "i"},
        {"decimal_separator": "comma"},
        {"full_prec": True},
        {"parenthesize_super": False},
        {"disable_split_super_sub": True},
        {"long_frac_ratio": 1},
        {"long_frac_ratio": 2},
        {"min": 0},
        {"max": 0},
        {"min": -20, "max": 20},
        {"order": "none"},
        {"order": "old"},
        {"inv_trig_style": "full"},
        {"diff_operator": "rd"},
        {"mode": "inline", "mul_symbol": "times", "ln_notation": True},
        {"mode": "inline", "fold_frac_powers": True, "root_notation": False},
        {"mode": "equation", "fold_short_frac": True, "mul_symbol": "ldot"},
        {"fold_short_frac": True, "long_frac_ratio": 1},
        {"parenthesize_super": False, "fold_frac_powers": True},
        {"root_notation": False, "fold_short_frac": True},
        {"itex": True, "fold_frac_powers": True, "root_notation": False},
        {"full_prec": True, "decimal_separator": "comma"},
    ]


LEAF_ARITH = [
    "(sym x)", "(sym y)", "(sym z)", "(sym a)", "(sym b)",
    "(int 0)", "(int 1)", "(int -1)", "(int 2)", "(int -2)", "(int 3)", "(int 5)",
    "(rat 1 2)", "(rat -1 2)", "(rat 3 2)", "(rat 2 3)", "(rat -2 3)",
    "(float 0.5)", "(float -2.5)", "(float 1.5e-10)",
    "(I)", "(E)", "(pi)",
    "(sym alpha)", "(sym x_1)", "(sym x^a)", "(sym alpha_1^2)",
]

EXP_LEAVES = [
    "(int 2)", "(int -1)", "(int 3)", "(int -2)",
    "(rat 1 2)", "(rat -1 2)", "(rat 2 3)", "(rat -2 3)",
    "(sym x)", "(sym y)", "(sym alpha)", "(pi)",
    "(add (sym x) (int 1))", "(mul (int -1) (sym y))",
]


def rand_arith(depth: int, rng: random.Random) -> str:
    if depth <= 0 or rng.random() < 0.30:
        return rng.choice(LEAF_ARITH)
    choice = rng.random()
    if choice < 0.20:
        n = rng.choice([2, 2, 3])
        return "(add " + " ".join(rand_arith(depth - 1, rng) for _ in range(n)) + ")"
    if choice < 0.40:
        n = rng.choice([2, 2, 3])
        return "(mul " + " ".join(rand_arith(depth - 1, rng) for _ in range(n)) + ")"
    if choice < 0.48:
        return "(sub " + rand_arith(depth - 1, rng) + " " + rand_arith(depth - 1, rng) + ")"
    if choice < 0.65:
        base = rand_arith(depth - 1, rng)
        exp = rng.choice(EXP_LEAVES)
        return "(pow " + base + " " + exp + ")"
    if choice < 0.71:
        return "(exp " + rand_arith(depth - 1, rng) + ")"
    if choice < 0.77:
        return "(log " + rand_arith(depth - 1, rng) + ")"
    if choice < 0.82:
        arg = rand_arith(max(0, depth - 2), rng)
        return "(factorial " + arg + ")"
    if choice < 0.86:
        arg = rand_arith(max(0, depth - 2), rng)
        return "(subfactorial " + arg + ")"
    if choice < 0.90:
        arg = rand_arith(max(0, depth - 2), rng)
        return "(factorial2 " + arg + ")"
    if choice < 0.94:
        return "(rf " + rand_arith(max(0, depth - 2), rng) + " " + rand_arith(0, rng) + ")"
    if choice < 0.97:
        return "(ff " + rand_arith(max(0, depth - 2), rng) + " " + rand_arith(0, rng) + ")"
    return "(binomial " + rand_arith(max(0, depth - 2), rng) + " " + rand_arith(0, rng) + ")"


BOOL_LEAVES = ["(sym p)", "(sym q)", "(sym r)", "(sym s)"]


def rand_bool(depth: int, rng: random.Random) -> str:
    if depth <= 0 or rng.random() < 0.35:
        return rng.choice(BOOL_LEAVES)
    choice = rng.random()
    if choice < 0.16:
        return "(not " + rand_bool(depth - 1, rng) + ")"
    if choice < 0.38:
        n = rng.choice([2, 2, 3])
        return "(and " + " ".join(rand_bool(depth - 1, rng) for _ in range(n)) + ")"
    if choice < 0.60:
        n = rng.choice([2, 2, 3])
        return "(or " + " ".join(rand_bool(depth - 1, rng) for _ in range(n)) + ")"
    if choice < 0.72:
        return "(xor " + rand_bool(depth - 1, rng) + " " + rand_bool(depth - 1, rng) + ")"
    if choice < 0.84:
        return "(implies " + rand_bool(depth - 1, rng) + " " + rand_bool(depth - 1, rng) + ")"
    if choice < 0.92:
        return "(equiv " + rand_bool(depth - 1, rng) + " " + rand_bool(depth - 1, rng) + ")"
    return ("(ite " + rand_bool(depth - 1, rng) + " " + rand_bool(depth - 1, rng) +
            " " + rand_bool(depth - 1, rng) + ")")


def encode_settings(kw: dict) -> str:
    parts = []
    for key in sorted(kw.keys()):
        value = kw[key]
        if isinstance(value, bool):
            text = "1" if value else "0"
        else:
            text = str(value)
        parts.append(f"{key}={text}")
    return ";".join(parts)


def has_bad_atom(sp, expr) -> bool:
    bad = (sp.oo, -sp.oo, sp.zoo, sp.nan, sp.AccumBounds)
    for atom in expr.atoms():
        for b in bad:
            if atom == b:
                return True
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--random", type=int, default=260)
    ap.add_argument("--bool-random", type=int, default=100)
    ap.add_argument("--seed", type=int, default=20261227)
    args = ap.parse_args()

    stub = ensure_version_stub()
    try:
        sp = import_sympy(stub)
    finally:
        if stub is not None and stub.exists():
            stub.unlink()

    rng = random.Random(args.seed)
    rows = []
    seen = set()

    def add_row(recipe: str):
        if recipe in seen:
            return
        seen.add(recipe)
        if "(float " in recipe and any(
                ("(" + fn + " ") in recipe
                for fn in ("exp", "log", "factorial", "subfactorial",
                           "factorial2", "binomial", "rf", "ff")):
            return
        try:
            node = parse_sexpr(recipe)
            expr = build_sympy(node, sp)
            if has_bad_atom(sp, expr):
                return
            if expr.has(sp.gamma):
                return
            # Keep random rows inside the canonicalization slice implemented
            # by SymC++: exp/log/factorial/rf/binomial of Floats are evaluated
            # numerically by SymPy, which belongs to later function slices.
            if expr.has(sp.Float) and expr.has(
                    sp.exp, sp.log, sp.factorial, sp.subfactorial,
                    sp.factorial2, sp.binomial, sp.rf, sp.ff):
                return
            with warnings.catch_warnings():
                warnings.simplefilter("ignore")
                text = sp.latex(expr)
        except Exception:
            return
        if "\t" in text or "\n" in text or "\r" in text:
            return
        rows.append((recipe, text))

    for recipe in curated_recipes():
        add_row(recipe)

    random_added = 0
    attempts = 0
    while random_added < args.random and attempts < args.random * 30:
        attempts += 1
        recipe = rand_arith(rng.choice([1, 2, 2, 3]), rng)
        before = len(rows)
        add_row(recipe)
        if len(rows) > before:
            random_added += 1

    bool_added = 0
    attempts = 0
    while bool_added < args.bool_random and attempts < args.bool_random * 30:
        attempts += 1
        recipe = rand_bool(rng.choice([1, 2, 2, 3]), rng)
        before = len(rows)
        add_row(recipe)
        if len(rows) > before:
            bool_added += 1

    with open(LATEX_FILE, "w", encoding="utf-8", newline="\n") as fh:
        for recipe, text in rows:
            fh.write(recipe + "\t" + text + "\n")

    settings_rows = []
    seen_settings = set()
    for recipe in settings_curated_recipes():
        try:
            node = parse_sexpr(recipe)
            expr = build_sympy(node, sp)
            if has_bad_atom(sp, expr):
                continue
        except Exception:
            continue
        for kw in curated_settings():
            encoded = encode_settings(kw)
            key = recipe + "\t" + encoded
            if key in seen_settings:
                continue
            seen_settings.add(key)
            try:
                with warnings.catch_warnings():
                    warnings.simplefilter("ignore")
                    text = sp.latex(expr, **kw)
            except Exception:
                continue
            if "\t" in text or "\n" in text or "\r" in text:
                continue
            settings_rows.append((recipe, encoded, text))
    with open(SETTINGS_FILE, "w", encoding="utf-8", newline="\n") as fh:
        for recipe, encoded, text in settings_rows:
            fh.write(recipe + "\t" + encoded + "\t" + text + "\n")

    print(f"wrote {len(rows)} rows to {LATEX_FILE.name} "
          f"({random_added} random arithmetic, {bool_added} random boolean)")
    print(f"wrote {len(settings_rows)} rows to {SETTINGS_FILE.name}")

    if stub is not None and stub.exists():
        stub.unlink()
    pycache = ROOT / "sympy" / "__pycache__"
    if pycache.exists():
        raise SystemExit("unexpected sympy/__pycache__ created")


if __name__ == "__main__":
    main()