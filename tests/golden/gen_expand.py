#!/usr/bin/env python3
"""Generate tests/golden/golden_expand.tsv from the frozen SymPy checkout.

Columns (tab separated):
    op    input    want

`op` is either a wrapper name (`expand`, `expand_mul`, `expand_multinomial`,
`expand_log`, `expand_power_base`, `expand_power_exp`, `expand_func`) or the
same name followed by `|key=value,key=value` option tokens.  The runner decodes
the same grammar; `input` is parsed with the frozen SymPy parser.
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from _sympyenv import ensure_version_stub, import_sympy  # noqa: E402

stub = ensure_version_stub()
try:
    sp = import_sympy(stub)
finally:
    if stub is not None and stub.exists():
        stub.unlink()

ROWS = []


def spec(op, **kw):
    if not kw:
        return op
    parts = []
    for key in sorted(kw):
        val = kw[key]
        if isinstance(val, bool):
            val = "true" if val else "false"
        parts.append("%s=%s" % (key, val))
    return op + "|" + ",".join(parts)


def add(spec_text, expr_text):
    expr = sp.sympify(expr_text)
    fn_name, _, opts_text = spec_text.partition("|")
    kwargs = {}
    if opts_text:
        for item in opts_text.split(","):
            key, _, raw = item.partition("=")
            if raw in ("true", "false"):
                kwargs[key] = raw == "true"
            else:
                kwargs[key] = int(raw)
    if fn_name == "expand":
        val = sp.expand(expr, **kwargs)
    elif fn_name == "expand_mul":
        val = sp.expand_mul(expr, **kwargs)
    elif fn_name == "expand_multinomial":
        val = sp.expand_multinomial(expr, **kwargs)
    elif fn_name == "expand_log":
        val = sp.expand_log(expr, **kwargs)
    elif fn_name == "expand_power_base":
        val = sp.expand_power_base(expr, **kwargs)
    elif fn_name == "expand_power_exp":
        val = sp.expand_power_exp(expr, **kwargs)
    elif fn_name == "expand_func":
        val = sp.expand_func(expr, **kwargs)
    else:
        raise ValueError("unknown op " + fn_name)
    want = str(val)
    if "\t" in expr_text or "\t" in want or "\n" in expr_text or "\n" in want:
        raise ValueError("unsupported character in row: " + expr_text)
    ROWS.append((spec_text, expr_text, want))


DEFAULT_EXPRS = [
    "x",
    "x + y",
    "(x + y)**2",
    "(x + y)**3",
    "(x + y)**(1/2)",
    "(x + y)**(3/2)",
    "(x + y)**(-2)",
    "(x/2 + 1)**2",
    "(x/3 + y/2)**3",
    "(x + y)*(x - z)",
    "x*(x + 1)**2",
    "1/(x + 1)**2",
    "(x + y)/z",
    "(x + y)*(z + 1)/w",
    "(x + y)**2/(z + 1)",
    "exp(x)",
    "exp(x + y)",
    "exp(x + y)*(x + y)",
    "exp(x + 2)",
    "exp(2*x + y)",
    "exp(x*y)",
    "2**(x + y)",
    "2**x*2**y",
    "2**x*3**x",
    "3**(x + 2*y)",
    "(1 + I)**3",
    "(1 + I)**5",
    "(1/2 + I/3)**5",
    "(x + I)**2",
    "(x + I)*(x - I)",
    "log(8)",
    "log(1/8)",
    "log(12)",
    "log(2/3)",
    "log(8*x)",
    "log(x*y**2)",
    "log(exp(x + y))",
    "log(2**x)",
    "log((x + 1)**2)",
    "log(x)/log(2)",
    "binomial(x, 3)",
    "binomial(x, 4)",
    "binomial(x + y, 3)",
    "(x + exp(x + 1))**2",
    "(x + y + 1)**4",
    "(x + 2*y + 3*z)**3",
    "x*(x + y)*(x - y)",
    "(a + b)*(c + d)*(e + f)",
    "(x + y)**2*(x - y)**2",
    "((x + 1)**2)**3",
    "(x**2*y)**3",
    "(2*x)**3",
    "(2*x)**y",
    "(x**2*y)**z",
    "(x*y)**z",
    "exp(x)**2",
    "log(exp(x)*exp(y))",
    "(x + y)**0",
    "(x + y)**1",
    "(x + 1)**(-1)",
]

for e in DEFAULT_EXPRS:
    add("expand", e)

# Boolean/option matrix on representative expressions.
for e in [
    "(x + y)**2",
    "exp(x + y)",
    "log(x*y**2)",
]:
    add(spec("expand", mul=False), e)
    add(spec("expand", multinomial=False), e)
    add(spec("expand", power_exp=False), e)
    add(spec("expand", power_base=False), e)
    add(spec("expand", log=False), e)
    add(spec("expand", basic=False), e)
    add(spec("expand", deep=False), e)

for e in [
    "2**(x + y)",
    "exp(x + y)",
    "(x + y)**2",
]:
    add(spec("expand", force=True), e)

for e in [
    "log(8)",
    "log(12)",
    "log(36)",
    "log(2/3)",
    "log(x*y**2)",
    "log(exp(x + y))",
    "log(2**x)",
    "(x + y)*log(12)",
]:
    add("expand_log", e)
    add(spec("expand_log", force=True), e)
    add(spec("expand_log", factor=True), e)
    add(spec("expand_log", force=True, factor=True), e)
    add(spec("expand_log", deep=False, force=True), e)

for e in [
    "(2*x)**y",
    "2**(x + y)",
    "exp(x + y)",
    "(x + y)**2",
    "log(x*y**2)",
]:
    add("expand_mul", e)
    add("expand_multinomial", e)
    add("expand_power_exp", e)

for e in [
    "(x*y)**z",
    "(2*x)**y",
    "(x**2*y)**z",
    "(x*y)**(1/2)",
    "((x + 1)*y)**2",
]:
    add("expand_power_base", e)
    add(spec("expand_power_base", force=True), e)
    add(spec("expand_power_base", deep=False, force=True), e)

for e in [
    "binomial(x, 3)",
    "binomial(x, 4)",
    "binomial(x + y, 3)",
    "(x + 1)*binomial(x, 3)",
]:
    add("expand_func", e)
    add(spec("expand_func", deep=False), e)
    add(spec("expand", func=True), e)

# modulus, frac/numer/denom and exact options.
for e in [
    "(3*x + 1)**2",
    "(x + y)**3",
    "x*(x + 1)**2 + 7",
    "4*x**2 + 3*x + 1",
]:
    add(spec("expand", modulus=5), e)
    add(spec("expand", modulus=7, multinomial=True), e)

for e in [
    "(x + y)*y/x/(x + 1)",
    "(x + 1)/(x + 2)",
    "exp(x + y)/(x + y)",
]:
    add(spec("expand", frac=True), e)
    add(spec("expand", numer=True), e)
    add(spec("expand", denom=True), e)
    add(spec("expand", frac=True, exact=True), e)

for e in [
    "(x + y)**2 + (x - y)**2",
    "x*(x + 1)*(x + 2)",
]:
    add(spec("expand", deep=False, multinomial=True), e)
    add(spec("expand", deep=True, multinomial=True), e)

# Deterministic pseudo-random small products/powers/exp/log compositions.
import random

rng = random.Random(20261229)
atoms = ["x", "y", "z", "1", "2", "3"]
for _ in range(36):
    kind = rng.randrange(6)
    if kind == 0:
        a = rng.choice(atoms)
        b = rng.choice(atoms)
        c = rng.choice(atoms)
        e = "(%s + %s)*(%s - %s)" % (a, b, c, a)
    elif kind == 1:
        a = rng.choice(atoms)
        b = rng.choice(atoms)
        n = rng.choice([2, 3, 4])
        e = "(%s + %s)**%d" % (a, b, n)
    elif kind == 2:
        a = rng.choice(atoms)
        b = rng.choice(atoms)
        e = "exp(%s + %s)*(%s + %s)" % (a, b, a, b)
    elif kind == 3:
        a = rng.choice(["2", "3", "4", "8", "12"])
        b = rng.choice(["x", "y", "x + y", "2*x"])
        e = "log(%s*%s)" % (a, b)
    elif kind == 4:
        a = rng.choice(["x", "y", "2*x"])
        b = rng.choice(["x", "y", "z"])
        e = "(%s)**%s" % (a, b)
    else:
        a = rng.choice(["x", "y"])
        e = "binomial(%s + 1, %d)" % (a, rng.choice([2, 3]))
    add("expand", e)
    add(spec("expand_log", force=True), e)
    add("expand_mul", e)
    add("expand_multinomial", e)
    add("expand_power_base", e)
    add("expand_power_exp", e)
    add("expand_func", e)

OUT = HERE / "golden_expand.tsv"
with OUT.open("w", encoding="utf-8") as fh:
    for op, inp, want in ROWS:
        fh.write("%s\t%s\t%s\n" % (op, inp, want))
print("wrote %d rows to %s" % (len(ROWS), OUT))
