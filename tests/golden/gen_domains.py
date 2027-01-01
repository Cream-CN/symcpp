#!/usr/bin/env python3
"""Generate tests/golden/golden_domains.tsv from the frozen SymPy checkout.

Output is deterministic and covers only the polys.domains slice implemented by
SymC++ (ZZ/QQ and PythonRational).  Error paths live in the C++ API tests.
Run with PYTHONDONTWRITEBYTECODE=1 to avoid __pycache__ artifacts.
"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SYM = HERE.parents[1]
sys.path.insert(0, str(HERE))

from _sympyenv import ensure_version_stub, import_sympy

STUB = ensure_version_stub()
try:
    sp = import_sympy(STUB)
finally:
    if STUB and STUB.exists():
        STUB.unlink()

from sympy import Float, Integer, Rational, sstr
from sympy.polys.domains import QQ, ZZ
from sympy.polys.domains.pythonrational import PythonRational

ROWS = []


def add(op, inp, want):
    ROWS.append((str(op), str(inp), str(want)))


def qq_token(p, q):
    return f"{p}:{q}"


def fmt_bool(v):
    return "True" if bool(v) else "False"


def fmt_qq(v):
    return str(v)


def fmt_tuple(vals):
    return ",".join(str(x) for x in vals)


def add_meta(name, dom):
    add("domain_meta", name,
        f"{dom}|{repr(dom)}|{dom.alias}|{type(dom).__name__}")
    flags = [
        dom.is_Ring, dom.is_Field, dom.is_PID,
        dom.is_IntegerRing, dom.is_ZZ, dom.is_RationalField, dom.is_QQ,
        dom.is_Numerical, dom.is_Simple, dom.is_ConjugateDomain,
        dom.is_Exact, dom.is_Composite,
        dom.has_assoc_Ring, dom.has_assoc_Field, dom.has_CharacteristicZero,
    ]
    flag_text = ",".join("1" if f else "0" for f in flags)
    add("domain_flags", name, flag_text + "," + str(dom.characteristic()))
    add("domain_ring_field", name, f"{dom.get_ring()}|{dom.get_field()}")


add_meta("ZZ", ZZ)
add_meta("QQ", QQ)
for a, b in [("ZZ", "ZZ"), ("ZZ", "QQ"), ("QQ", "ZZ"), ("QQ", "QQ")]:
    add("domain_unify", f"{a} {b}", str({"ZZ": ZZ, "QQ": QQ}[a].unify(
        {"ZZ": ZZ, "QQ": QQ}[b])))

# Domain element construction / conversion.
for n in [0, 1, -1, 5, -42, 9223372036854775807, -9223372036854775808]:
    add("zz_call", n, ZZ(n))
    add("zz_to_sympy", n, sstr(ZZ.to_sympy(ZZ(n))))
for n in [0, 5, -42, 9223372036854775807]:
    add("zz_from_sympy", f"int:{n}", ZZ.from_sympy(Integer(n)))
for p, q in [(4, 2), (-6, 3), (0, 7)]:
    add("zz_from_sympy", f"rat:{p}:{q}", ZZ.from_sympy(Rational(p, q)))
for text in ["2.0", "2.5", "-3.0", "0.0"]:
    try:
        val = ZZ.from_sympy(Float(text))
    except Exception:
        continue
    add("zz_from_sympy", f"float:{text}", val)

for p, q in [(0, 1), (5, 1), (6, 3), (-6, 10), (5, -10), (-5, -10),
             (-9223372036854775808, 1), (9223372036854775807, 1)]:
    add("qq_call", qq_token(p, q), QQ(p, q))
for p, q in [(0, 1), (5, 1), (6, 3), (-6, 10), (5, -10), (-5, -10),
             (-9223372036854775808, 1)]:
    add("qq_to_sympy", qq_token(p, q), sstr(QQ.to_sympy(QQ(p, q))))
for n in [0, 5, -42]:
    add("qq_from_sympy", f"int:{n}", QQ.from_sympy(Integer(n)))
for p, q in [(4, 2), (-6, 10), (0, 7), (-9223372036854775808, 1)]:
    add("qq_from_sympy", f"rat:{p}:{q}", QQ.from_sympy(Rational(p, q)))
for text in ["2.0", "2.5", "0.5", "0.0", "-1.25"]:
    add("qq_from_sympy", f"float:{text}", QQ.from_sympy(Float(text)))

# PythonRational direct surface.
for p, q in [(0, 5), (6, 3), (-6, 10), (5, -10), (-5, -10),
             (-9223372036854775808, 1)]:
    tok = qq_token(p, q)
    add("pr_str", tok, str(PythonRational(p, q)))
    add("pr_repr", tok, repr(PythonRational(p, q)))
for p, q in [(-7, 3), (-1, 2), (0, 1), (7, 3), (9, 4)]:
    tok = qq_token(p, q)
    val = PythonRational(p, q)
    add("pr_int", tok, int(val))
    add("pr_floor", tok, math.floor(val))
    add("pr_ceil", tok, math.ceil(val))
for p, q, e in [(2, 3, 0), (2, 3, 3), (2, 3, -2), (-2, 3, 5),
                (0, 1, 0), (0, 1, 2), (-1, 1, 3), (-1, 1, 2)]:
    add("pr_pow", f"{qq_token(p, q)} {e}", str(PythonRational(p, q) ** e))

# ZZ basic arithmetic/sign/unary ops.
for a, b in [(7, 3), (-7, 3), (7, -3), (-7, -3), (0, 5), (5, 0),
             (100, -25), (-100, 25), (2, 3), (-2, 3)]:
    add("zz_add", f"{a} {b}", ZZ.add(a, b))
    add("zz_sub", f"{a} {b}", ZZ.sub(a, b))
    add("zz_mul", f"{a} {b}", ZZ.mul(a, b))
    try:
        q = ZZ.quo(a, b)
        r = ZZ.rem(a, b)
        d = ZZ.div(a, b)
    except Exception:
        continue
    add("zz_quo", f"{a} {b}", q)
    add("zz_rem", f"{a} {b}", r)
    add("zz_div", f"{a} {b}", fmt_tuple(d))
for a, b in [(6, 3), (-6, 3), (6, -3), (-6, -3), (0, 5), (-5, -5)]:
    add("zz_exquo", f"{a} {b}", ZZ.exquo(a, b))
for a, e in [(-3, 2), (-3, 3), (-2, 10), (-1, 101), (0, 0), (0, 5),
             (1, 123), (2, 10), (2, 62), (3, 3)]:
    add("zz_pow", f"{a} {e}", ZZ.pow(a, e))
for a in [-5, -1, 0, 1, 5]:
    add("zz_neg", a, ZZ.neg(a))
    add("zz_abs", a, ZZ.abs(a))
    add("zz_pos", a, ZZ.pos(a))
    add("zz_canonical_unit", a, ZZ.canonical_unit(a))
    add("zz_conjugate", a, ZZ.conjugate(a))
    add("zz_is_zero", a, fmt_bool(ZZ.is_zero(a)))
    add("zz_is_one", a, fmt_bool(ZZ.is_one(a)))
    add("zz_is_positive", a, fmt_bool(ZZ.is_positive(a)))
    add("zz_is_negative", a, fmt_bool(ZZ.is_negative(a)))
    add("zz_is_nonpositive", a, fmt_bool(ZZ.is_nonpositive(a)))
    add("zz_is_nonnegative", a, fmt_bool(ZZ.is_nonnegative(a)))

# ZZ gcd / lcm / gcdex / ring helpers.
for a, b in [(12, 8), (-12, 8), (12, -8), (-12, -8), (0, 0), (0, 6),
             (6, 0), (-6, 0), (0, -6), (-4, -6), (10, 12), (100, 2004)]:
    add("zz_gcd", f"{a} {b}", ZZ.gcd(a, b))
    add("zz_lcm", f"{a} {b}", ZZ.lcm(a, b))
    add("zz_gcdex", f"{a} {b}", fmt_tuple(ZZ.gcdex(a, b)))
for a, b in [(12, 8), (10, 12), (-12, 8)]:
    add("zz_half_gcdex", f"{a} {b}", fmt_tuple(ZZ.half_gcdex(a, b)))
    add("zz_cofactors", f"{a} {b}", fmt_tuple(ZZ.cofactors(a, b)))
for a, b in [(2, 3), (3, 5), (3, -5), (-2, -3), (-1, 1), (1, -1),
             (5, -2), (7, 3)]:
    try:
        inv = ZZ.invert(a, b)
    except Exception:
        continue
    add("zz_invert", f"{a} {b}", inv)
for a in [0, 1, -1, 2, -2]:
    add("zz_is_unit", a, fmt_bool(ZZ.is_unit(a)))
    try:
        rev = ZZ.revert(a)
    except Exception:
        continue
    add("zz_revert", a, rev)

# ZZ sqrt / factorial.
for a in [0, 1, 2, 3, 4, 5, 8, 9, 15, 16, 42, 1000000000000000000,
          9223372036854775807]:
    add("zz_sqrt", a, ZZ.sqrt(a))
    add("zz_is_square", a, fmt_bool(ZZ.is_square(a)))
    ex = ZZ.exsqrt(a)
    add("zz_exsqrt", a, "None" if ex is None else ex)
for a in [0, 1, 2, 5, 10, 20]:
    add("zz_factorial", a, ZZ.factorial(a))

# ZZ/QQ convert_from.
add("zz_convert_from_zz", 5, ZZ.convert_from(ZZ(5), ZZ))
add("zz_convert_from_qq", "6:3", ZZ.convert_from(QQ(6, 3), QQ))
add("qq_convert_from_zz", -7, QQ.convert_from(ZZ(-7), ZZ))
add("qq_convert_from_qq", "6:3", QQ.convert_from(QQ(6, 3), QQ))

# QQ arithmetic/division/sign.
qq_pairs = [(2, 3), (-2, 3), (2, -3), (0, 1), (5, 1)]
for a, b in [(qq_pairs[0], qq_pairs[1]), (qq_pairs[0], qq_pairs[2]),
             (qq_pairs[1], qq_pairs[2]), (qq_pairs[1], qq_pairs[0]),
             (qq_pairs[3], qq_pairs[0]), (qq_pairs[4], qq_pairs[1])]:
    at, bt = qq_token(*a), qq_token(*b)
    x, y = QQ(*a), QQ(*b)
    inp = f"{at} {bt}"
    add("qq_add", inp, QQ.add(x, y))
    add("qq_sub", inp, QQ.sub(x, y))
    add("qq_mul", inp, QQ.mul(x, y))
    add("qq_rem", inp, QQ.rem(x, y))
    add("qq_div", inp, fmt_tuple(QQ.div(x, y)))
    if not y:
        continue
    add("qq_exquo", inp, QQ.exquo(x, y))
    add("qq_quo", inp, QQ.quo(x, y))
for p, q, e in [(2, 3, 0), (2, 3, 3), (2, 3, -2), (-2, 3, 5),
                (0, 1, 0), (0, 1, 2)]:
    add("qq_pow", f"{qq_token(p, q)} {e}", QQ.pow(QQ(p, q), e))
for p, q in [(-3, 2), (-1, 1), (0, 1), (1, 1), (2, 3)]:
    x = QQ(p, q)
    inp = qq_token(p, q)
    add("qq_neg", inp, QQ.neg(x))
    add("qq_abs", inp, QQ.abs(x))
    add("qq_pos", inp, QQ.pos(x))
    add("qq_canonical_unit", inp, QQ.canonical_unit(x))
    add("qq_conjugate", inp, QQ.conjugate(x))
    add("qq_is_zero", inp, fmt_bool(QQ.is_zero(x)))
    add("qq_is_one", inp, fmt_bool(QQ.is_one(x)))
    add("qq_is_positive", inp, fmt_bool(QQ.is_positive(x)))
    add("qq_is_negative", inp, fmt_bool(QQ.is_negative(x)))
    add("qq_is_nonpositive", inp, fmt_bool(QQ.is_nonpositive(x)))
    add("qq_is_nonnegative", inp, fmt_bool(QQ.is_nonnegative(x)))
    add("qq_numer", inp, QQ.numer(x))
    add("qq_denom", inp, QQ.denom(x))
    add("qq_is_unit", inp, fmt_bool(QQ.is_unit(x)))
    try:
        rev = QQ.revert(x)
    except Exception:
        continue
    add("qq_revert", inp, rev)

# QQ gcd/lcm/gcdex.
for a, b in [((2, 3), (4, 9)), ((0, 1), (3, 2)), ((1, 2), (0, 1)),
             ((0, 1), (0, 1)), ((-6, 5), (4, 15)), ((-2, 3), (-4, 9))]:
    at, bt = qq_token(*a), qq_token(*b)
    x, y = QQ(*a), QQ(*b)
    inp = f"{at} {bt}"
    add("qq_gcd", inp, QQ.gcd(x, y))
    add("qq_lcm", inp, QQ.lcm(x, y))
    add("qq_gcdex", inp, fmt_tuple(QQ.gcdex(x, y)))

# QQ square / square root.
for p, q in [(9, 4), (18, 8), (11, 4), (0, 1), (4, 1), (-16, 9),
             (-9, -4), (2, 3), (16, 9)]:
    x = QQ(p, q)
    inp = qq_token(p, q)
    add("qq_is_square", inp, fmt_bool(QQ.is_square(x)))
    ex = QQ.exsqrt(x)
    add("qq_exsqrt", inp, "None" if ex is None else ex)

out = HERE / "golden_domains.tsv"
with out.open("w", encoding="utf-8", newline="\n") as f:
    for op, inp, want in ROWS:
        f.write(f"{op}\t{inp}\t{want}\n")
print(f"wrote {len(ROWS)} rows to {out}")