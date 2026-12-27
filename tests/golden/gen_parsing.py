#!/usr/bin/env python3
"""Regenerate tests/golden/golden_parsing.tsv from the frozen SymPy checkout.

Columns (tab separated):
    mode    input    want_str    want_srepr

Modes:
    sympify / sympify_rational / sympify_noconvert / sympify_locals
    parse / parse_implicit / parse_all
    parse_implicit_application / parse_implicit_multiplication
    parse_function_exponentiation / parse_implicit_application_function_exp
    parse_rationalize / parse_convert_xor

Usage:
    python tests/golden/gen_parsing.py [--random N] [--seed S]
"""
from __future__ import annotations

import argparse
import random
import sys
import warnings
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parents[2]
GOLDEN_DIR = Path(__file__).resolve().parent
OUT = GOLDEN_DIR / "golden_parsing.tsv"

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from _sympyenv import ensure_version_stub, import_sympy  # noqa: E402

stub = ensure_version_stub()
try:
    sp = import_sympy(stub)
finally:
    if stub is not None and stub.exists():
        stub.unlink()

from sympy.parsing.sympy_parser import (  # noqa: E402
    convert_xor,
    function_exponentiation,
    implicit_application,
    implicit_multiplication,
    implicit_multiplication_application,
    parse_expr,
    rationalize,
    standard_transformations,
)

warnings.filterwarnings("ignore")

CURATED = {
    "sympify": [
        "x+y", "2*x+1", "1/2", "4/2+7", "2**2 / 3 + 5", "x^y", "x^2 + 2*x + 1",
        "1^3", "-x + 2*y", "x - y", "(x + 1)*(x - 1)", "x**2**3", "2**-3",
        "2**3**2", "-x**2", "x**-2", "0.1", "0.1 + 0.2", ".5", "1.", "2e-3",
        "1e-3", ".5e2", "1.5e-2", "1_000", "1_0.2_5", "0x10", "0x1f", "0b101",
        "0o17", "0o10", "2j", "1j+2", "1.5j", "0j", "1J+2j", "1.2[3]", "0.[3]",
        "1.2[34]", "1.2[3]+1", "0", "00", "x # comment", "alpha", "theta",
        "e", "i", "Z", "q", "E", "I", "pi", "zoo", "exp(x)", "log(x)",
        "log(x, 2)", "exp(log(x))", "sqrt(4)", "sqrt(x)", "sqrt(-1)", "sqrt(-4)",
        "sqrt(1/4)", "factorial(5)", "factorial(x)", "factorial(-1)",
        "factorial2(5)", "subfactorial(4)", "binomial(5,2)", "binomial(5,-1)",
        "binomial(x,2)", "rf(x,3)", "ff(x,3)", "rf(x,0)", "ff(x,0)", "rf(x,-1)",
        "Integer('5')", "Integer(-5)", "Integer(2+3)", "Rational(1,0)",
        "Rational('0.1')", "Rational('1/2')", "Rational('2e-3')", "Float('0.1')",
        "Float('.5')", "Float('1.')", "Float(2, 30)", "Float('1.5', 30)",
        "Symbol('x1')", "Symbol('x y')", "true", "false", "~x", "~2", "~0",
        "2 & 3", "1 | 2", "1 ^ 3", "x & true", "true & x", "true | x",
        "x & y", "x | y", "x ^ y", "~(~x)", "And()", "Or()", "Xor()",
        "Not(True)", "And(true, false)", "Xor(x, y)", "Equivalent(x,y)",
        "Implies(x,y)", "ITE(x,y,z)", "x and y", "x or y", "x!", "x!!", "x!!!",
        "(x+1)!", "exp(x)!", "factorial(5)!", "(x + 1)**2", "1/(x + 1)",
        "1/0", "x/0", "0**0", "0**-1", "(-1)**(1/2)", "(-8)**(1/3)",
        "Integer(1)/3 + Integer(1)/6", "Rational(2,4)", "Float(1)/3",
    ],
    "sympify_rational": [
        "0.1", "0.1 + 0.2", ".5", "1.", "2e-3", "1.2[3]", "1/2", "2**-3",
        "x + 0.5", "0.1*x", "0.25 + 0.75", "1.5e2",
    ],
    "sympify_noconvert": [
        "x^y", "1^3", "x^2 + 1", "x^y^z", "2 ^ 3",
    ],
    "sympify_locals": [
        "x + y", "pi + x", "y*pi", "x**2 + y", "x/2", "sqrt(x) + y",
    ],
    "parse": [
        "x+y", "2*x+1", "1/2", "x**2", "x^y", "1 ^ 3", "x!", "x!!",
        "(x+1)!", "factorial(5)", "sqrt(-4)", "exp(log(x))", "log(x, 2)",
        "1.2[3]", "2j", "true", "Xor(x, y)", "And(x, y)", "Not(x)",
        "x and y", "x or y", "2**3**2", "-x**2", "2**-3", "x**-2",
        "0.1", ".5", "1.", "1_0.2_5", "Rational('0.1')", "Float('0.1')",
        "binomial(5,2)", "rf(x,3)", "ff(x,3)", "~2", "2 & 3", "1 | 2",
    ],
    "parse_implicit": [
        "2x+1", "sqrt2", "xy", "xE", "xI", "2pi", "alpha2", "x2y",
        "2(x+1)", "exp x", "2exp(x)", "x y", ".3x", "10x**2 + 3xyz",
        "theta", "alpha", "x_1", "2x", "(x+1)(x-1)", "x (y + 1)",
        "2 x y", "exp(x)y", "x exp(y)", "exp**2(x)", "exp**2 x",
        "2exp**2(x)", "3xyz + 2xy", "a2", "x y z", "2E", "3pi",
    ],
    "parse_all": [
        ".3x", "2x^2 + 1", "x^y", "1.2[3]x", "0.1x + 1", "2x**2 + 3xy",
        "exp**2(x)", "x^2y", "1^3", "sqrt2 + 1.5x", "x!!", "0.5x",
    ],
    "parse_implicit_application": [
        "exp x", "log x", "sqrt x", "exp x + 1", "exp (x + 1)",
        "exp x**2", "exp exp x",
    ],
    "parse_implicit_multiplication": [
        "3 x y", "2(x+1)", "(x+1)(x-1)", "x y", "2 pi", "2 E",
        "x exp(x)", "exp(x)y", "x (y+1)", "x y z", "2x",
    ],
    "parse_function_exponentiation": [
        "exp**2(x)", "exp**3(x)+1", "sqrt**2(x)", "log**2(x)",
    ],
    "parse_implicit_application_function_exp": [
        "exp**2 x", "exp**2(x)", "exp**2 (x+1)", "log**2 x + 1",
    ],
    "parse_rationalize": [
        "0.1", "0.1 + 0.2", "x + 0.5", "2e-3", "1.2[3]",
    ],
    "parse_convert_xor": [
        "x^y", "1^3", "x^2 + 1", "2^3^2",
    ],
}


def mode_call(mode, text, local_dict=None):
    if mode == "sympify":
        return sp.sympify(text)
    if mode == "sympify_rational":
        return sp.sympify(text, rational=True)
    if mode == "sympify_noconvert":
        return sp.sympify(text, convert_xor=False)
    if mode == "sympify_locals":
        return sp.sympify(text, locals=local_dict)
    if mode == "parse":
        return parse_expr(text)
    if mode == "parse_implicit":
        return parse_expr(text, transformations="implicit")
    if mode == "parse_all":
        return parse_expr(text, transformations="all")
    if mode == "parse_implicit_application":
        return parse_expr(text, transformations=standard_transformations + (implicit_application,))
    if mode == "parse_implicit_multiplication":
        return parse_expr(text, transformations=standard_transformations + (implicit_multiplication,))
    if mode == "parse_function_exponentiation":
        return parse_expr(text, transformations=standard_transformations + (function_exponentiation,))
    if mode == "parse_implicit_application_function_exp":
        return parse_expr(text, transformations=standard_transformations +
                          (implicit_application, function_exponentiation))
    if mode == "parse_rationalize":
        return parse_expr(text, transformations=standard_transformations + (rationalize,))
    if mode == "parse_convert_xor":
        return parse_expr(text, transformations=standard_transformations + (convert_xor,))
    raise ValueError("unknown mode " + mode)


def make_local_dict():
    return {
        "x": sp.Integer(2),
        "y": sp.Symbol("z"),
        "pi": sp.Symbol("pi"),
    }


def add_case(rows, seen, mode, text, local_dict=None):
    key = (mode, text)
    if key in seen:
        return False
    try:
        if local_dict is None and mode == "sympify_locals":
            local_dict = make_local_dict()
        value = mode_call(mode, text, local_dict)
        if not isinstance(value, sp.Basic):
            return False
        want_str = str(value)
        want_srepr = sp.srepr(value)
        if "\t" in text or "\n" in text or "\r" in text:
            return False
        if "\t" in want_str or "\t" in want_srepr or "\n" in want_srepr:
            return False
    except Exception:
        return False
    rows.append((mode, text, want_str, want_srepr))
    seen.add(key)
    return True


def gen_random_expr(rng, depth):
    symbols = ["x", "y", "z", "a", "b"]
    if depth <= 0 or rng.random() < 0.28:
        r = rng.random()
        if r < 0.62:
            return rng.choice(symbols)
        if r < 0.9:
            return str(rng.choice([-3, -2, -1, 1, 2, 3, 4, 5]))
        return rng.choice(["Rational(1, 2)", "Rational(3, 4)"])
    r = rng.random()
    if r < 0.16:
        # Keep monomial function arguments: numeric exp/log/sqrt calls are
        # owned by the functions.elementary slice's evaluated-numeric boundary,
        # not by parsing.
        fn = rng.choice(["exp", "log", "sqrt"])
        return "%s(%s)" % (fn, rng.choice(symbols))
    if r < 0.24:
        return "binomial(%d, %d)" % (rng.randint(-2, 6), rng.randint(-2, 6))
    if r < 0.31:
        fn = rng.choice(["rf", "ff"])
        return "%s(%s, %d)" % (fn, rng.choice(symbols), rng.randint(-2, 4))
    left = gen_random_expr(rng, depth - 1)
    op = rng.choice(["+", "-", "*", "/", "**"])
    if op == "**":
        right = rng.choice(["-2", "-1", "1", "2", "3", "y", "(1/2)"])
    else:
        right = gen_random_expr(rng, depth - 1)
        if op == "/" and right.startswith(("exp(", "log(", "sqrt(")):
            # Avoid forcing elementary-slice simplifications (exp(x)/exp(x))
            # in the parsing differential corpus.
            op = "*"
    return "(%s %s %s)" % (left, op, right)


def main(argv):
    parser = argparse.ArgumentParser()
    parser.add_argument("--random", type=int, default=320)
    parser.add_argument("--seed", type=int, default=20261227)
    args = parser.parse_args(argv[1:])

    rows = []
    seen = set()
    skipped = 0
    for mode, cases in CURATED.items():
        for text in cases:
            local_dict = make_local_dict() if mode == "sympify_locals" else None
            if not add_case(rows, seen, mode, text, local_dict):
                skipped += 1

    rng = random.Random(args.seed)
    random_modes = ["sympify", "parse", "parse_implicit", "parse", "sympify"]
    generated = 0
    attempts = 0
    while generated < args.random and attempts < args.random * 12:
        attempts += 1
        mode = rng.choice(random_modes)
        text = gen_random_expr(rng, 3)
        if add_case(rows, seen, mode, text):
            generated += 1

    with OUT.open("w", encoding="utf-8", newline="\n") as f:
        f.write("# mode\tinput\twant_str\twant_srepr\n")
        for mode, text, want_str, want_srepr in rows:
            f.write("%s\t%s\t%s\t%s\n" % (mode, text, want_str, want_srepr))
    print("wrote %s: %d cases (%d curated skipped, %d random added in %d attempts)" %
          (OUT.relative_to(ROOT).as_posix(), len(rows), skipped, generated, attempts))


if __name__ == "__main__":
    main(sys.argv)