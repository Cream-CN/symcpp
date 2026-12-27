#!/usr/bin/env python3
"""Regenerate tests/golden/golden_ntheory.tsv from the frozen SymPy checkout.

Columns (tab separated):
    op    input    want

`input` is a simple whitespace/comma encoding of integer arguments; see
tests/golden/ntheory_runner.cpp for the exact decoder.  This generator computes
`want` directly from the unmodified frozen SymPy functions.

Usage:
    python tests/golden/gen_ntheory.py [--random N] [--seed S]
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
OUT = GOLDEN_DIR / "golden_ntheory.tsv"

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from _sympyenv import ensure_version_stub, import_sympy  # noqa: E402

stub = ensure_version_stub()
try:
    sp = import_sympy(stub)
finally:
    if stub is not None and stub.exists():
        stub.unlink()

warnings.filterwarnings("ignore")

from sympy.ntheory import (  # noqa: E402
    abundance,
    composite,
    compositepi,
    count_digits,
    digits,
    divisor_count,
    divisor_sigma,
    divisors,
    dra,
    drm,
    factorint,
    is_abundant,
    is_amicable,
    is_carmichael,
    is_deficient,
    is_perfect,
    is_primitive_root,
    is_quad_residue,
    is_palindromic,
    isprime,
    jacobi_symbol,
    legendre_symbol,
    multiplicity,
    multiplicity_in_factorial,
    n_order,
    nextprime,
    mobius,
    prime,
    primefactors,
    primeomega,
    primepi,
    primenu,
    primerange,
    primorial,
    primitive_root,
    proper_divisor_count,
    proper_divisors,
    quadratic_residues,
    reduced_totient,
    sqrt_mod,
    sqrt_mod_iter,
    totient,
    prevprime,
)
from sympy.ntheory.factor_ import core as core_impl  # noqa: E402
from sympy.ntheory.modular import crt as sympy_crt  # noqa: E402
from sympy.ntheory.modular import solve_congruence as sympy_solve  # noqa: E402
from sympy.ntheory.modular import symmetric_residue  # noqa: E402
from sympy.ntheory.primetest import is_mersenne_prime, is_square, mr  # noqa: E402


def fmt_list(values):
    return ",".join(str(v) for v in values)


def fmt_map(mapping):
    return ",".join(f"{k}:{v}" for k, v in sorted(mapping.items()))


def fmt_bool(value):
    return "true" if bool(value) else "false"


def fmt_optional(value):
    return "None" if value is None else str(value)


def parse_ints(text):
    return [int(x) for x in text.split()]


def parse_csv(text):
    if text == "":
        return []
    return [int(x) for x in text.split(",")]


def eval_op(op, inp):
    if op == "mr":
        p = inp.split()
        return fmt_bool(mr(int(p[0]), parse_csv(p[1])))
    if op == "crt":
        parts = inp.split("|")
        moduli = parse_csv(parts[0])
        residues = parse_csv(parts[1])
        symmetric = bool(int(parts[2]))
        check = bool(int(parts[3]))
        result = sympy_crt(moduli, residues, symmetric=symmetric, check=check)
        if result is None:
            return "None"
        return f"{result[0]},{result[1]}"
    if op == "solve_congruence":
        parts = inp.split("|")
        pairs = []
        for item in parts[0].split(";"):
            a, m = item.split(",")
            pairs.append((int(a), int(m)))
        symmetric = bool(int(parts[1]))
        result = sympy_solve(*pairs, symmetric=symmetric)
        if result is None:
            return "None"
        return f"{result[0]},{result[1]}"
    toks = parse_ints(inp) if inp else []
    if op == "isprime":
        return fmt_bool(isprime(toks[0]))
    if op == "is_square":
        return fmt_bool(is_square(toks[0]))
    if op == "is_mersenne_prime":
        return fmt_bool(is_mersenne_prime(toks[0]))
    if op == "prime":
        return str(prime(toks[0]))
    if op == "primepi":
        return str(primepi(toks[0]))
    if op == "nextprime":
        return str(nextprime(toks[0], *toks[1:]))
    if op == "prevprime":
        return str(prevprime(toks[0]))
    if op == "primerange":
        return fmt_list(list(primerange(toks[0], toks[1])))
    if op == "primorial":
        nth = bool(toks[1]) if len(toks) > 1 else True
        return str(primorial(toks[0], nth=nth))
    if op == "composite":
        return str(composite(toks[0]))
    if op == "compositepi":
        return str(compositepi(toks[0]))
    if op == "factorint":
        return fmt_map(factorint(toks[0]))
    if op == "primefactors":
        return fmt_list(primefactors(toks[0]))
    if op == "divisors":
        return fmt_list(divisors(toks[0]))
    if op == "proper_divisors":
        return fmt_list(proper_divisors(toks[0]))
    if op == "divisor_count":
        modulus = toks[1] if len(toks) > 1 else 1
        proper = bool(toks[2]) if len(toks) > 2 else False
        return str(divisor_count(toks[0], modulus=modulus, proper=proper))
    if op == "proper_divisor_count":
        modulus = toks[1] if len(toks) > 1 else 1
        return str(proper_divisor_count(toks[0], modulus=modulus))
    if op == "divisor_sigma":
        k = toks[1] if len(toks) > 1 else 1
        return str(divisor_sigma(toks[0], k=k))
    if op == "multiplicity":
        return str(multiplicity(toks[0], toks[1]))
    if op == "multiplicity_in_factorial":
        return str(multiplicity_in_factorial(toks[0], toks[1]))
    if op == "totient":
        return str(totient(toks[0]))
    if op == "reduced_totient":
        return str(reduced_totient(toks[0]))
    if op == "primenu":
        return str(primenu(toks[0]))
    if op == "primeomega":
        return str(primeomega(toks[0]))
    if op == "mobius":
        return str(mobius(toks[0]))
    if op == "core":
        t = toks[1] if len(toks) > 1 else 2
        return str(core_impl(toks[0], t))
    if op == "is_perfect":
        return fmt_bool(is_perfect(toks[0]))
    if op == "is_abundant":
        return fmt_bool(is_abundant(toks[0]))
    if op == "is_deficient":
        return fmt_bool(is_deficient(toks[0]))
    if op == "is_amicable":
        return fmt_bool(is_amicable(toks[0], toks[1]))
    if op == "is_carmichael":
        return fmt_bool(is_carmichael(toks[0]))
    if op == "abundance":
        return str(abundance(toks[0]))
    if op == "dra":
        return str(dra(toks[0], toks[1]))
    if op == "drm":
        return str(drm(toks[0], toks[1]))
    if op == "symmetric_residue":
        return str(symmetric_residue(toks[0], toks[1]))
    if op == "n_order":
        return str(n_order(toks[0], toks[1]))
    if op == "primitive_root":
        return fmt_optional(primitive_root(toks[0]))
    if op == "is_primitive_root":
        return fmt_bool(is_primitive_root(toks[0], toks[1]))
    if op == "legendre_symbol":
        return str(legendre_symbol(toks[0], toks[1]))
    if op == "jacobi_symbol":
        return str(jacobi_symbol(toks[0], toks[1]))
    if op == "quadratic_residues":
        return fmt_list(quadratic_residues(toks[0]))
    if op == "is_quad_residue":
        return fmt_bool(is_quad_residue(toks[0], toks[1]))
    if op == "sqrt_mod":
        return fmt_optional(sqrt_mod(toks[0], toks[1]))
    if op == "sqrt_mod_iter":
        return fmt_list(sorted(sqrt_mod_iter(toks[0], toks[1])))
    if op == "digits":
        if len(toks) == 2:
            return fmt_list(digits(toks[0], toks[1]))
        return fmt_list(digits(toks[0], toks[1], toks[2]))
    if op == "count_digits":
        return ",".join(f"{k}:{v}" for k, v in count_digits(toks[0], toks[1]).items())
    if op == "is_palindromic":
        return fmt_bool(is_palindromic(toks[0], toks[1]))
    raise ValueError(f"unknown op {op}")


CURATED = [
    ("isprime", "-10 -1 0 1 2 3 4 5 9 25 49 95 97 561 1105 1000003 1000036000099 2147483647 2305843009213693951 4294967297", []),
    ("isprime", "9223372036854775807", []),
    ("is_square", "-1 0 1 2 3 4 16 17 1000000000000 999999999999 4611686018427387904 4611686018427387903", []),
    ("mr", "7 2", []),
    ("mr", "9 2", []),
    ("mr", "561 2", []),
    ("mr", "561 2,3", []),
    ("mr", "1105 2,3", []),
    ("mr", "2047 2", []),
    ("mr", "25 7", []),
    ("mr", "5 2,3", []),
    ("mr", "7 0", []),
    ("mr", "7 1", []),
    ("mr", "7 7", []),
    ("mr", "7 14", []),
    ("mr", "7 8", []),
    ("is_mersenne_prime", "1 2 3 4 7 31 127 2047 8191 524287 2147483647 2305843009213693951", []),
    ("prime", "1 2 3 4 5 10 100 1000 10000", []),
    ("primepi", "-10 -1 0 1 2 3 4 10 25 100 1000 10000 100000", []),
    ("nextprime", "-10", []),
    ("nextprime", "0", []),
    ("nextprime", "1", []),
    ("nextprime", "2", []),
    ("nextprime", "3", []),
    ("nextprime", "7", []),
    ("nextprime", "10", []),
    ("nextprime", "1000003", []),
    ("nextprime", "2 2", []),
    ("nextprime", "10 3", []),
    ("nextprime", "100 5", []),
    ("prevprime", "3 4 5 6 7 8 10 100 1000003", []),
    ("primerange", "2 10", []),
    ("primerange", "2 2", []),
    ("primerange", "10 2", []),
    ("primerange", "0 10", []),
    ("primerange", "2 20", []),
    ("primerange", "100 120", []),
    ("primerange", "97 98", []),
    ("primerange", "1000000 1000100", []),
    ("primorial", "1 2 3 5 10 15", []),
    ("primorial", "1 0", []),
    ("primorial", "2 0", []),
    ("primorial", "5 0", []),
    ("primorial", "7 0", []),
    ("primorial", "10 0", []),
    ("primorial", "47 0", []),
    ("composite", "1 2 3 4 5 10 100", []),
    ("compositepi", "-5 0 1 2 3 4 5 10 100 1000", []),
    ("factorint", "0", []),
    ("factorint", "1", []),
    ("factorint", "2", []),
    ("factorint", "3", []),
    ("factorint", "4", []),
    ("factorint", "5", []),
    ("factorint", "6", []),
    ("factorint", "7", []),
    ("factorint", "8", []),
    ("factorint", "9", []),
    ("factorint", "12", []),
    ("factorint", "24", []),
    ("factorint", "100", []),
    ("factorint", "420", []),
    ("factorint", "-12", []),
    ("factorint", "-28", []),
    ("factorint", "-1", []),
    ("factorint", "1000003", []),
    ("factorint", "1000036000099", []),
    ("factorint", "123456789", []),
    ("factorint", "1999966", []),
    ("factorint", "600851475143", []),
    ("primefactors", "0 1 12 -12 97 1000036000099 360360", []),
    ("divisors", "0 1 2 12 -12 36 100", []),
    ("proper_divisors", "0 1 2 12 -12 36 100", []),
    ("divisor_count", "12", []),
    ("divisor_count", "12 3", []),
    ("divisor_count", "12 5", []),
    ("divisor_count", "0", []),
    ("divisor_count", "0 1", []),
    ("divisor_count", "12 0", []),
    ("divisor_count", "12 3 1", []),
    ("divisor_count", "-12 3", []),
    ("divisor_count", "12 -3", []),
    ("proper_divisor_count", "12", []),
    ("proper_divisor_count", "12 3", []),
    ("divisor_sigma", "1", []),
    ("divisor_sigma", "6", []),
    ("divisor_sigma", "12", []),
    ("divisor_sigma", "12 0", []),
    ("divisor_sigma", "12 2", []),
    ("divisor_sigma", "12 3", []),
    ("divisor_sigma", "100 1", []),
    ("divisor_sigma", "100 0", []),
    ("multiplicity", "2 12", []),
    ("multiplicity", "2 1", []),
    ("multiplicity", "2 -12", []),
    ("multiplicity", "2 1000", []),
    ("multiplicity", "3 81", []),
    ("multiplicity", "4 64", []),
    ("multiplicity", "6 216", []),
    ("multiplicity_in_factorial", "2 10", []),
    ("multiplicity_in_factorial", "5 25", []),
    ("multiplicity_in_factorial", "2 0", []),
    ("multiplicity_in_factorial", "3 10", []),
    ("multiplicity_in_factorial", "2 1", []),
    ("multiplicity_in_factorial", "6 10", []),
    ("multiplicity_in_factorial", "4 10", []),
    ("multiplicity_in_factorial", "10 100", []),
    ("totient", "1 2 6 12 100 1000003 360360", []),
    ("reduced_totient", "1 2 3 4 6 7 8 12 16 32 60 100 360", []),
    ("primenu", "1 2 12 100 360360", []),
    ("primeomega", "1 2 12 100 360360", []),
    ("mobius", "1 2 3 4 6 12 30 105 210 1001", []),
    ("core", "1", []),
    ("core", "12", []),
    ("core", "12 2", []),
    ("core", "12 3", []),
    ("core", "12 4", []),
    ("core", "72 2", []),
    ("core", "72 3", []),
    ("core", "100 2", []),
    ("core", "360 3", []),
    ("is_perfect", "1 6 28 496 8128 12 0 -6 33550336 8589869056 137438691328 2305843008139952128", []),
    ("is_abundant", "0 1 6 12 28 15 -6 -1", []),
    ("is_deficient", "0 1 6 12 28 15 -6 -1", []),
    ("is_amicable", "220 284", []),
    ("is_amicable", "284 220", []),
    ("is_amicable", "220 220", []),
    ("is_amicable", "1 2", []),
    ("is_amicable", "1184 1210", []),
    ("is_amicable", "66928 66992", []),
    ("is_carmichael", "561 562 1105 1729 2465 2821 6601 1 2 4 341", []),
    ("abundance", "-6 -1 0 1 6 12 28 15", []),
    ("dra", "123 10", []),
    ("dra", "0 10", []),
    ("dra", "-5 10", []),
    ("dra", "5 2", []),
    ("dra", "15 16", []),
    ("drm", "123 10", []),
    ("drm", "0 10", []),
    ("drm", "123 2", []),
    ("drm", "99 3", []),
    ("drm", "10 10", []),
    ("drm", "5 2", []),
    ("drm", "255 16", []),
    ("drm", "-12 10", []),
    ("symmetric_residue", "1 6", []),
    ("symmetric_residue", "4 6", []),
    ("symmetric_residue", "7 6", []),
    ("symmetric_residue", "-2 6", []),
    ("symmetric_residue", "1 1", []),
    ("symmetric_residue", "0 1", []),
    ("symmetric_residue", "2 4", []),
    ("symmetric_residue", "3 4", []),
    ("symmetric_residue", "5 6", []),
    ("symmetric_residue", "1 -5", []),
    ("symmetric_residue", "3 -5", []),
    ("symmetric_residue", "4 -6", []),
    ("symmetric_residue", "0 -5", []),
    ("crt", "99,97,95|49,76,65|0|1", []),
    ("crt", "12,6,17|3,4,2|0|1", []),
    ("crt", "3,6|2,5|0|1", []),
    ("crt", "5,7|2,3|0|0", []),
    ("crt", "5,7|2,3|1|1", []),
    ("crt", "6,10|4,6|1|1", []),
    ("crt", "-5,7|2,3|0|1", []),
    ("crt", "-5,7|2,3|1|1", []),
    ("crt", "-5,-7|2,3|0|1", []),
    ("crt", "5|2|0|1", []),
    ("solve_congruence", "2,3;3,5;2,7|0", []),
    ("solve_congruence", "2,3;4,6|0", []),
    ("solve_congruence", "2,3;5,6|0", []),
    ("solve_congruence", "2,3;3,5;4,7|1", []),
    ("solve_congruence", "2,3;3,5;4,7|0", []),
    ("solve_congruence", "2,-3;3,5;4,7|0", []),
    ("solve_congruence", "2,-3;3,5;4,7|1", []),
    ("solve_congruence", "4,6;4,10|0", []),
    ("n_order", "2 7", []),
    ("n_order", "3 7", []),
    ("n_order", "1 7", []),
    ("n_order", "10 7", []),
    ("n_order", "3 10", []),
    ("n_order", "2 9", []),
    ("n_order", "5 18", []),
    ("n_order", "4 15", []),
    ("primitive_root", "2 3 4 5 6 7 8 9 10 11 12 13 14 16 17 18 25 27 49 125 343 1000", []),
    ("is_primitive_root", "3 7", []),
    ("is_primitive_root", "2 7", []),
    ("is_primitive_root", "1 2", []),
    ("is_primitive_root", "1 4", []),
    ("is_primitive_root", "2 3", []),
    ("is_primitive_root", "5 6", []),
    ("is_primitive_root", "3 10", []),
    ("is_primitive_root", "2 9", []),
    ("is_primitive_root", "4 9", []),
    ("is_primitive_root", "5 18", []),
    ("is_primitive_root", "2 27", []),
    ("is_primitive_root", "4 27", []),
    ("legendre_symbol", "2 7", []),
    ("legendre_symbol", "3 7", []),
    ("legendre_symbol", "4 7", []),
    ("legendre_symbol", "0 7", []),
    ("legendre_symbol", "-1 7", []),
    ("legendre_symbol", "2 11", []),
    ("legendre_symbol", "5 11", []),
    ("legendre_symbol", "10 13", []),
    ("legendre_symbol", "6 17", []),
    ("jacobi_symbol", "2 7", []),
    ("jacobi_symbol", "2 9", []),
    ("jacobi_symbol", "2 15", []),
    ("jacobi_symbol", "5 21", []),
    ("jacobi_symbol", "0 9", []),
    ("jacobi_symbol", "0 1", []),
    ("jacobi_symbol", "2 1", []),
    ("jacobi_symbol", "0 3", []),
    ("jacobi_symbol", "-1 3", []),
    ("jacobi_symbol", "-1 5", []),
    ("jacobi_symbol", "2 5", []),
    ("jacobi_symbol", "7 15", []),
    ("jacobi_symbol", "11 21", []),
    ("jacobi_symbol", "0 27", []),
    ("quadratic_residues", "1 2 3 4 5 7 8 10 11 13 16 20 25 100 -5", []),
    ("is_quad_residue", "2 7", []),
    ("is_quad_residue", "3 7", []),
    ("is_quad_residue", "4 8", []),
    ("is_quad_residue", "0 8", []),
    ("is_quad_residue", "5 8", []),
    ("is_quad_residue", "4 12", []),
    ("is_quad_residue", "9 12", []),
    ("is_quad_residue", "-1 7", []),
    ("is_quad_residue", "0 1", []),
    ("is_quad_residue", "2 1", []),
    ("is_quad_residue", "1 2", []),
    ("is_quad_residue", "0 2", []),
    ("is_quad_residue", "2 2", []),
    ("is_quad_residue", "6 8", []),
    ("is_quad_residue", "0 12", []),
    ("is_quad_residue", "16 20", []),
    ("sqrt_mod", "2 7", []),
    ("sqrt_mod", "4 7", []),
    ("sqrt_mod", "3 7", []),
    ("sqrt_mod", "4 8", []),
    ("sqrt_mod", "0 8", []),
    ("sqrt_mod", "1 8", []),
    ("sqrt_mod", "4 12", []),
    ("sqrt_mod", "9 12", []),
    ("sqrt_mod", "2 11", []),
    ("sqrt_mod", "9 16", []),
    ("sqrt_mod", "16 32", []),
    ("sqrt_mod", "0 1", []),
    ("sqrt_mod", "0 9", []),
    ("sqrt_mod", "49 144", []),
    ("sqrt_mod", "5 13", []),
    ("sqrt_mod", "10 13", []),
    ("sqrt_mod_iter", "4 8", []),
    ("sqrt_mod_iter", "0 8", []),
    ("sqrt_mod_iter", "1 8", []),
    ("sqrt_mod_iter", "4 12", []),
    ("sqrt_mod_iter", "9 12", []),
    ("sqrt_mod_iter", "0 12", []),
    ("sqrt_mod_iter", "1 9", []),
    ("sqrt_mod_iter", "0 9", []),
    ("sqrt_mod_iter", "2 7", []),
    ("sqrt_mod_iter", "0 1", []),
    ("sqrt_mod_iter", "1 2", []),
    ("sqrt_mod_iter", "0 2", []),
    ("digits", "123 10", []),
    ("digits", "123 2", []),
    ("digits", "0 10", []),
    ("digits", "10 16", []),
    ("digits", "5 2 4", []),
    ("digits", "-123 10", []),
    ("digits", "123 10 3", []),
    ("digits", "255 16", []),
    ("digits", "12345 7", []),
    ("count_digits", "123 10", []),
    ("count_digits", "123 2", []),
    ("count_digits", "0 10", []),
    ("count_digits", "-123 10", []),
    ("count_digits", "1000 10", []),
    ("count_digits", "255 16", []),
    ("count_digits", "987654321 10", []),
    ("is_palindromic", "12321 10", []),
    ("is_palindromic", "123 10", []),
    ("is_palindromic", "0 10", []),
    ("is_palindromic", "5 2", []),
    ("is_palindromic", "-121 10", []),
    ("is_palindromic", "10 2", []),
    ("is_palindromic", "1221 10", []),
]

# `isprime`, `prime`, etc. take a single argument; some curated rows above pack
# multiple single-argument values into one string, so expand those here.
SINGLE_ARG_OPS = {
    "isprime", "is_square", "is_mersenne_prime", "prime", "primepi",
    "prevprime", "composite", "compositepi", "factorint", "primefactors",
    "divisors", "proper_divisors", "totient", "reduced_totient", "primenu",
    "primeomega", "mobius", "is_perfect", "is_abundant", "is_deficient",
    "is_carmichael", "abundance", "primitive_root", "quadratic_residues",
}


def expand_rows(rows):
    expanded = []
    for op, inp, _ in rows:
        if op in SINGLE_ARG_OPS:
            for tok in inp.split():
                expanded.append((op, tok))
        else:
            expanded.append((op, inp))
    return expanded


def random_rows(seed, count):
    rng = random.Random(seed)
    rows = []
    for _ in range(count):
        n = rng.randint(0, 10 ** 7)
        rows.append(("factorint", str(n)))
        rows.append(("divisors", str(n)))
        rows.append(("totient", str(n)))
        rows.append(("primepi", str(n)))
    for _ in range(max(1, count // 4)):
        p = rng.choice([3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47,
                        53, 59, 61, 67, 71, 73, 79, 83, 89, 97, 101, 103, 107,
                        109, 113])
        a = rng.randint(-100, 100)
        rows.append(("sqrt_mod", f"{a} {p}"))
        rows.append(("sqrt_mod_iter", f"{a} {p}"))
        rows.append(("jacobi_symbol", f"{a} {p}"))
        rows.append(("legendre_symbol", f"{a} {p}"))
        rows.append(("is_quad_residue", f"{a} {p}"))
    return rows


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--random", type=int, default=30)
    parser.add_argument("--seed", type=int, default=20261227)
    args = parser.parse_args()

    rows = expand_rows(CURATED)
    if args.random > 0:
        rows.extend(random_rows(args.seed, args.random))

    lines = []
    for op, inp in rows:
        want = eval_op(op, inp)
        lines.append(f"{op}\t{inp}\t{want}")
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"wrote {len(lines)} rows to {OUT}")


if __name__ == "__main__":
    main()