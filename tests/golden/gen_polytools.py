#!/usr/bin/env python3
"""Generate tests/golden/golden_polytools.tsv from the frozen SymPy checkout.

Covers the polys.polytools first slice (ZZ/QQ sparse polynomials).  Input
fields are separated by '@'; expression strings use the frozen parser's
standard syntax.  Run with PYTHONDONTWRITEBYTECODE=1 to avoid __pycache__.
"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from _sympyenv import ensure_version_stub, import_sympy

sp = import_sympy(ensure_version_stub())
Poly = sp.Poly
Symbol = sp.Symbol
sstr = sp.sstr

ROWS = []


def add(op, inp, want):
    ROWS.append((op, inp, want))


def poly_of(spec_text):
    parts = spec_text.split("@")
    if len(parts) != 3:
        raise ValueError("bad poly spec: " + spec_text)
    expr_text, gens_text, domain_text = parts
    expr = sp.sympify(expr_text)
    gens = [Symbol(g) for g in gens_text.split(",") if g]
    args = {}
    if domain_text:
        args["domain"] = domain_text
    return Poly(expr, *gens, **args)


def spec(expr_text, gens="", domain=""):
    return expr_text + "@" + gens + "@" + domain


def expr_str(v):
    if v == sp.oo:
        return "oo"
    if v == -sp.oo:
        return "-oo"
    return str(v)


def tuple_str(t):
    if len(t) == 1:
        return "(" + str(t[0]) + ",)"
    return "(" + ", ".join(str(x) for x in t) + ")"


def monoms_list(monoms):
    return "[" + ", ".join(tuple_str(tuple(m)) for m in monoms) + "]"


def terms_list(terms):
    items = []
    for m, c in terms:
        items.append("(" + tuple_str(tuple(m)) + ", " + str(c) + ")")
    return "[" + ", ".join(items) + "]"


def expr_list(items):
    return "[" + ", ".join(str(x) for x in items) + "]"


def degree_value(v):
    if v == -sp.oo:
        return "-oo"
    return str(v)


def bool_str(v):
    return "True" if bool(v) else "False"


def add_poly_ops(expr_text, gens="", domain="", label_prefix=""):
    s = spec(expr_text, gens, domain)
    f = poly_of(s)
    add("poly_str", s, str(f))
    add("as_expr", s, sstr(f.as_expr()))
    add("terms", s, terms_list(f.terms()))
    add("coeffs", s, expr_list(f.coeffs()))
    add("monoms", s, monoms_list(f.monoms()))
    add("as_dict", s, str(f.as_dict()))
    add("length", s, str(f.length()))
    add("degree0", s, degree_value(f.degree()))
    add("total_degree", s, degree_value(f.total_degree()))
    add("degree_list", s, tuple_str(tuple(degree_value(x) for x in f.degree_list())))
    add("LC", s, str(f.LC()))
    add("TC", s, str(f.TC()))
    add("LM", s, tuple_str(tuple(f.LM())))
    add("LT", s, "(" + tuple_str(tuple(f.LT()[0])) + ", " + str(f.LT()[1]) + ")")
    for name, prop in [
        ("is_zero", f.is_zero),
        ("is_one", f.is_one),
        ("is_monic", f.is_monic),
        ("is_primitive", f.is_primitive),
        ("is_ground", f.is_ground),
        ("is_linear", f.is_linear),
        ("is_quadratic", f.is_quadratic),
        ("is_monomial", f.is_monomial),
        ("is_homogeneous", f.is_homogeneous),
        ("is_univariate", f.is_univariate),
        ("is_multivariate", f.is_multivariate),
    ]:
        add(name, s, bool_str(prop))
    ho = f.homogeneous_order()
    add("homogeneous_order", s, "None" if ho is None else degree_value(ho))
    if f.is_univariate:
        add("all_coeffs", s, expr_list(f.all_coeffs()))
        add("all_monoms", s, monoms_list(f.all_monoms()))
        add("all_terms", s, terms_list(f.all_terms()))


# Constructors, str/as_expr, auto generators/domains.
for expr_text, gens, domain in [
    ("x**2 + 2*x + 3", "x", ""),
    ("x**2 + 2*x + 3", "x", "QQ"),
    ("0", "x", ""),
    ("5", "x", ""),
    ("-5", "x", "ZZ"),
    ("x/2 + 1", "x", ""),
    ("2*x**3 - 3/2*x + 5", "x", ""),
    ("(x + 1)*(x - 1)", "x", "ZZ"),
    ("(x + y)**2", "x,y", "ZZ"),
    ("(x - 2)**3", "x", "QQ"),
    ("x*y + y", "y,x", ""),
    ("y + x + y*x", "", ""),
    ("z + b + a + x + y", "", ""),
    ("x**2 + 2*x*y**2 + x*y + 3*y", "x,y", "ZZ"),
    ("x**2 + 2*x*y**2 + x*y + 3*y", "x,y", "QQ"),
]:
    add_poly_ops(expr_text, gens, domain)

# Generator metadata / degree by name / coeff_monomial / exact conversions.
s = spec("x**2 + 2*x*y**2 + x*y + 3*y", "x,y", "ZZ")
f = poly_of(s)
add("gens", s, "(" + ", ".join(str(g) for g in f.gens) + ")")
add("domain", s, str(f.domain))
for gen in ("x", "y"):
    add("degree_name", s + "@" + gen, degree_value(f.degree(Symbol(gen))))
add("coeff_monomial", s + "@1,2", str(f.coeff_monomial((1, 2))))
add("coeff_monomial", s + "@3,0", str(f.coeff_monomial((3, 0))))

# Arithmetic with same and unified generators/domains.
pairs = [
    ("x**2 + 1", "x", "ZZ", "x - 2", "x", "ZZ"),
    ("x**2 + 1", "x", "ZZ", "x/2", "x", "QQ"),
    ("x + 1", "x", "ZZ", "y + 1", "y", "ZZ"),
    ("x*y + x", "x,y", "ZZ", "y**2 - 1", "x,y", "ZZ"),
    ("x + 1", "x", "QQ", "1/2*x - 2", "x", "QQ"),
    ("0", "x,y", "ZZ", "x + y", "x,y", "QQ"),
]
for e1, g1, d1, e2, g2, d2 in pairs:
    s1 = spec(e1, g1, d1)
    s2 = spec(e2, g2, d2)
    a = poly_of(s1)
    b = poly_of(s2)
    inp = s1 + "@" + s2
    add("add", inp, str(a + b))
    add("sub", inp, str(a - b))
    add("mul", inp, str(a * b))
    for opname, fn in [("neg", lambda q: q.neg()), ("abs", lambda q: q.abs()),
                       ("sqr", lambda q: q.sqr())]:
        add(opname, s1, str(fn(a)))

for n in (0, 1, 2, 3):
    s = spec("x - 2", "x", "ZZ")
    add("pow", s + "@" + str(n), str(poly_of(s) ** n))
s = spec("x + y", "x,y", "QQ")
add("pow", s + "@2", str(poly_of(s) ** 2))

for ground in ("2", "1/2", "-3"):
    s = spec("x**2 + 1", "x", "ZZ")
    a = poly_of(s)
    g = sp.sympify(ground)
    add("add_ground", s + "@" + ground, str(a + g))
    add("sub_ground", s + "@" + ground, str(a - g))
    add("mul_ground", s + "@" + ground, str(a * g))

# Division family.
div_cases = [
    ("x**2 + 1", "x", "ZZ", "2*x - 4", "x", "ZZ"),
    ("x**2 + 1", "x", "ZZ", "x - 1", "x", "ZZ"),
    ("x**2 + 1", "x", "ZZ", "2*x - 1", "x", "ZZ"),
    ("x**2 - 1", "x", "ZZ", "x - 1", "x", "ZZ"),
    ("2*x + 2", "x", "ZZ", "2", "x", "ZZ"),
    ("2*x + 2", "x", "ZZ", "2*x", "x", "ZZ"),
    ("x*y + x + y", "x,y", "ZZ", "x + 1", "x,y", "ZZ"),
    ("x**2*y + x*y**2 + y", "x,y", "ZZ", "x*y + 1", "x,y", "ZZ"),
    ("6*x**2 + 8*x + 12", "x", "QQ", "2*x + 1", "x", "QQ"),
]
for e1, g1, d1, e2, g2, d2 in div_cases:
    s1 = spec(e1, g1, d1)
    s2 = spec(e2, g2, d2)
    a = poly_of(s1)
    b = poly_of(s2)
    for auto in (True, False):
        flag = "1" if auto else "0"
        inp = s1 + "@" + s2 + "@" + flag
        try:
            q, r = a.div(b, auto=auto)
            add("div", inp, str(q) + " ; " + str(r))
            add("rem", inp, str(a.rem(b, auto=auto)))
            add("quo", inp, str(a.quo(b, auto=auto)))
        except Exception as exc:
            add("div_error", inp, type(exc).__name__)
        try:
            add("exquo", inp, str(a.exquo(b, auto=auto)))
        except Exception as exc:
            add("exquo_error", inp, type(exc).__name__)

# GCD / LCM / cofactors / content / primitive / monic.
gcd_cases = [
    ("x**2 - 1", "x", "ZZ", "x - 1", "x", "ZZ"),
    ("x**2 - 1", "x", "QQ", "x - 1", "x", "QQ"),
    ("2*x**2 - 2", "x", "QQ", "x - 1", "x", "QQ"),
    ("2*x**2 - 2", "x", "ZZ", "4*x - 4", "x", "ZZ"),
    ("-2*x + 2", "x", "ZZ", "x - 1", "x", "ZZ"),
    ("6*x**2 + 8*x + 12", "x", "ZZ", "4*x + 4", "x", "ZZ"),
    ("0", "x", "ZZ", "x - 1", "x", "ZZ"),
    ("2*x - 2", "x", "ZZ", "0", "x", "ZZ"),
    ("0", "x", "QQ", "2*x - 2", "x", "QQ"),
    ("2*x - 2", "x", "ZZ", "3", "x", "ZZ"),
    ("(x**2 - 1)/2", "x", "QQ", "3*x - 3", "x", "QQ"),
    ("x**2 - 1", "x", "ZZ", "x**2 - 3*x + 2", "x", "ZZ"),
    ("x + 1", "x", "QQ", "x + 1", "x", "QQ"),
]
for e1, g1, d1, e2, g2, d2 in gcd_cases:
    s1 = spec(e1, g1, d1)
    s2 = spec(e2, g2, d2)
    a = poly_of(s1)
    b = poly_of(s2)
    inp = s1 + "@" + s2
    h = a.gcd(b)
    add("gcd", inp, str(h))
    add("lcm", inp, str(a.lcm(b)))
    if not (a.is_zero and b.is_zero):
        try:
            hh, cff, cfg = a.cofactors(b)
            add("cofactors", inp, str(hh) + " ; " + str(cff) + " ; " + str(cfg))
        except Exception as exc:
            add("cofactors_error", inp, type(exc).__name__)

for expr_text, gens, domain in [
    ("6*x**2 + 8*x + 12", "x", "ZZ"),
    ("6*x**2 + 8*x + 12", "x", "QQ"),
    ("-6*x - 8", "x", "ZZ"),
    ("(x + 1)/2", "x", "QQ"),
    ("6/5*x + 4/5", "x", "QQ"),
    ("-2*x - 4", "x", "QQ"),
    ("0", "x", "ZZ"),
    ("0", "x", "QQ"),
    ("2*x*y + 4*x", "x,y", "ZZ"),
    ("2*x*y + 4*x", "x,y", "QQ"),
    ("2*x*y + 6*x + 4*y + 12", "x,y", "ZZ"),
]:
    s = spec(expr_text, gens, domain)
    f = poly_of(s)
    add("content", s, str(f.content()))
    c, p = f.primitive()
    add("primitive", s, str(c) + " ; " + str(p))
    add("monic", s + "@1", str(f.monic()))
    try:
        add("monic", s + "@0", str(f.monic(auto=False)))
    except Exception as exc:
        add("monic_error", s + "@0", type(exc).__name__)
for expr_text, gens, domain in [("3*x**2 + 4*x + 2", "x", "ZZ"),
                                ("3*x**2 + 6*x + 9", "x", "ZZ"),
                                ("0", "x", "ZZ")]:
    s = spec(expr_text, gens, domain)
    f = poly_of(s)
    add("monic", s + "@1", str(f.monic()))

# Diff / eval.
for expr_text, gens, domain in [
    ("x**3 + 2*x*y + 1", "x,y", "ZZ"),
    ("x**2 + 2*x + 3", "x", "ZZ"),
    ("(x + 1)/2", "x", "QQ"),
    ("0", "x", "ZZ"),
]:
    s = spec(expr_text, gens, domain)
    f = poly_of(s)
    add("diff0", s, str(f.diff()))
    for gen in f.gens:
        add("diff", s + "@" + str(gen) + "@1", str(f.diff(gen)))
    if f.gens:
        add("diff", s + "@" + str(f.gens[0].name) + "@2",
            str(f.diff((f.gens[0], 2))))

for expr_text, gens, domain, gen, value in [
    ("x**2 + 2*x + 3", "x", "ZZ", "x", "2"),
    ("x**2 + 2*x + 3", "x", "ZZ", "x", "0"),
    ("x + 1", "x", "ZZ", "x", "1/2"),
    ("x + 1", "x", "QQ", "x", "2"),
    ("x**2 + y", "x,y", "ZZ", "x", "2"),
    ("x**2 + y", "x,y", "ZZ", "x", "2"),
    ("2*x*y + 3*x + y + 2*z", "x,y,z", "ZZ", "y", "5"),
    ("2*x*y + 3*x + y + 2", "x,y", "ZZ", "y", "2"),
]:
    s = spec(expr_text, gens, domain)
    add("eval", s + "@" + gen + "@" + value,
        str(poly_of(s).eval(Symbol(gen), sp.sympify(value))))
# Full evaluation in two steps to check the Poly/Expr dual result.
s = spec("x**2 + y", "x,y", "ZZ")
f = poly_of(s)
p1 = f.eval(Symbol("x"), 2)
add("eval_then", s + "@x@2@y@3", str(p1.eval(Symbol("y"), 3)))

# Homogenize.
for expr_text, gens, domain, sgen in [
    ("x**2 + y", "x,y", "ZZ", "z"),
    ("x**2 + x*y", "x,y", "QQ", "z"),
    ("x**2 + 1", "x", "ZZ", "x"),
    ("0", "x,y", "ZZ", "z"),
]:
    s = spec(expr_text, gens, domain)
    add("homogenize", s + "@" + sgen, str(poly_of(s).homogenize(Symbol(sgen))))

# Square-free helpers.
for expr_text, gens, domain in [
    ("x**2 - 1", "x", "ZZ"),
    ("x**2 - 2*x + 1", "x", "ZZ"),
    ("x**3 - 2*x**2 + x", "x", "ZZ"),
    ("(x**3 - 2*x**2 + x)/2", "x", "QQ"),
    ("-x**3 + 2*x**2 - x", "x", "ZZ"),
    ("0", "x", "ZZ"),
    ("5", "x", "ZZ"),
    ("x**2 - 2*x + 1", "x", "ZZ"),
]:
    s = spec(expr_text, gens, domain)
    f = poly_of(s)
    add("is_sqf", s, bool_str(f.is_sqf))
    add("sqf_part", s, str(f.sqf_part()))

# Resultant / discriminant (univariate).
res_cases = [
    ("x**2 - 1", "x + 2", "ZZ"),
    ("x - 1", "x - 1", "ZZ"),
    ("3", "x - 1", "ZZ"),
    ("3", "5", "ZZ"),
    ("0", "x - 1", "ZZ"),
    ("3", "0", "ZZ"),
    ("2*x**2 + 1", "3*x - 1", "ZZ"),
    ("x**2 + 1", "x/2 - 1", "QQ"),
]
for e1, e2, domain in res_cases:
    s1 = spec(e1, "x", domain)
    s2 = spec(e2, "x", domain)
    inp = s1 + "@" + s2
    a = poly_of(s1)
    b = poly_of(s2)
    add("resultant", inp, str(a.resultant(b)))
    add("discriminant", s1, str(a.discriminant()))

out = HERE / "golden_polytools.tsv"
with out.open("w", encoding="utf-8", newline="\n") as fh:
    for row in ROWS:
        fh.write("\t".join(row) + "\n")
print(f"wrote {len(ROWS)} rows to {out}")