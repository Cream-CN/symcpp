#!/usr/bin/env python3
"""Generate golden TSV for the matrices basic slice.

Run from the symcpp directory with PYTHONDONTWRITEBYTECODE=1 and the frozen
SymPy checkout on PYTHONPATH.
"""
import os

from sympy import I, Matrix, exp, latex, srepr, sstr, sqrt, symbols

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_matrices_basic.tsv")

x, y = symbols("x y")


def M(rows):
    return Matrix(rows)


def enc(matrix):
    return ";".join("|".join(str(element) for element in row)
                    for row in matrix.tolist())


def enc_flat(matrix):
    return "|".join(str(element) for element in matrix.flat())


def esc(text):
    return text.replace("\n", "\\n")


def expected(value):
    return esc(sstr(value)), esc(srepr(value)), esc(latex(value))


def row(op, a="", b="", param="", value=None):
    if value is not None:
        s, r, l = expected(value)
    else:
        s = r = l = ""
    return "\t".join([op, a, b, param, s, r, l])


rows = []

# Constructors and zero-dimension shapes.
m22 = M([[1, 2], [3, 4]])
m23 = M([[1, 2, 3], [4, 5, 6]])
m32 = M([[1, 2], [3, 4], [5, 6]])
m13 = M([[x, -1, 2]])
m31 = M([[x], [-1], [2]])
m11 = M([[x]])
sym22 = M([[x, y], [y + 1, 2 * x]])
from sympy import Rational
rat22 = M([[Rational(1, 2), -Rational(3, 2)],
           [Rational(5, 3), 0]])
rad22 = M([[sqrt(2), 1 + I], [0, -exp(x)]])
empty = M([])
z03 = Matrix.zeros(0, 3)
z20 = Matrix.zeros(2, 0)
one11 = M([[1]])

for name, matrix in [
    ("rows_m22", m22), ("rows_m23", m23), ("rows_m32", m32),
    ("rows_m13", m13), ("rows_m31", m31), ("rows_m11", m11),
    ("rows_sym", sym22), ("rows_rat", rat22), ("rows_rad", rad22),
    ("rows_empty", empty), ("rows_z03", z03), ("rows_z20", z20),
]:
    if name.startswith("rows_empty") or name in ("rows_z03", "rows_z20"):
        rows.append(row("empty_matrix", "", "", name[len("rows_"):], matrix))
    else:
        rows.append(row("rows_matrix", enc(matrix), "", "", matrix))

rows.append(row("flat_col", enc_flat(M([1, 2, 3])), "", "", M([1, 2, 3])))
rows.append(row("flat_col", enc_flat(M([x, y])), "", "", M([x, y])))
rows.append(row("flat_empty", "", "", "", M([])))
rows.append(row("rcf", enc_flat(m23), "", "2,3", m23))
rows.append(row("rcf", enc_flat(rat22), "", "2,2", rat22))
rows.append(row("rcf", "", "", "0,3", z03))
rows.append(row("rcf", "", "", "2,0", z20))
rows.append(row("zeros", "", "", "2,3", Matrix.zeros(2, 3)))
rows.append(row("zeros", "", "", "0,0", Matrix.zeros(0, 0)))
rows.append(row("zeros", "", "", "2,0", Matrix.zeros(2, 0)))
rows.append(row("ones", "", "", "2,3", Matrix.ones(2, 3)))
rows.append(row("ones", "", "", "0,2", Matrix.ones(0, 2)))
rows.append(row("eye", "", "", "3", Matrix.eye(3)))
rows.append(row("eye", "", "", "2,3", Matrix.eye(2, 3)))
rows.append(row("eye", "", "", "3,2", Matrix.eye(3, 2)))
rows.append(row("eye", "", "", "0", Matrix.eye(0)))
rows.append(row("diag", enc_flat(M([1, 2, x])), "", "", Matrix.diag(1, 2, x)))
rows.append(row("diag", "", "", "", Matrix.diag()))

# Addition, subtraction, negation, Hadamard product.
rows.append(row("add", enc(m22), enc(m22), "", m22 + m22))
rows.append(row("add", enc(m23), enc(m23), "", m23 + m23))
rows.append(row("add", enc(sym22), enc(m22), "", sym22 + m22))
rows.append(row("add", enc(rad22), enc(sym22), "", rad22 + sym22))
rows.append(row("sub", enc(m22), enc(m23), "", None))  # placeholder removed below
rows.pop()
rows.append(row("sub", enc(m23), enc(m23), "", m23 - m23))
rows.append(row("sub", enc(sym22), enc(m22), "", sym22 - m22))
rows.append(row("sub", enc(m22), enc(m22), "", m22 - m22))
rows.append(row("neg", enc(sym22), "", "", -sym22))
rows.append(row("neg", enc(rat22), "", "", -rat22))
rows.append(row("hadamard", enc(m22), enc(m32), "", None))
rows.pop()
rows.append(row("hadamard", enc(m23), enc(M([[10, 20, 30], [40, 50, 60]])),
                "", m23.multiply_elementwise(M([[10, 20, 30], [40, 50, 60]]))))
rows.append(row("hadamard", enc(sym22), enc(m22), "",
                sym22.multiply_elementwise(m22)))

# Matrix multiplication and scalar operations.
rows.append(row("mul", enc(m23), enc(m32), "", m23 * m32))
rows.append(row("mul", enc(m32), enc(m23), "", m32 * m23))
rows.append(row("mul", enc(m13), enc(m31), "", m13 * m31))
rows.append(row("mul", enc(m31), enc(m13), "", m31 * m13))
rows.append(row("mul", enc(sym22), enc(m22), "", sym22 * m22))
rows.append(row("mul", enc(m22), enc(sym22), "", m22 * sym22))
rows.append(row("mul", enc(m22), enc(Matrix.eye(2)), "", m22 * Matrix.eye(2)))
rows.append(row("mul", enc(Matrix.eye(2)), enc(m22), "", Matrix.eye(2) * m22))
for scalar in ["2", "-1", "1/2", "x", "sqrt(2)"]:
    sc = __import__("sympy").sympify(scalar, locals={"x": x})
    rows.append(row("scalar_left", enc(sym22), "", scalar, sc * sym22))
    rows.append(row("scalar_right", enc(rat22), "", scalar, rat22 * sc))
    rows.append(row("scalar_div", enc(sym22), "", scalar, sym22 / sc))
rows.append(row("scalar_div", enc(one11), "", "0", one11 / 0))
rows.append(row("neg", enc(m11), "", "", -m11))

# Integer nonnegative powers.
for expn in [0, 1, 2, 3, 5]:
    rows.append(row("pow", enc(m22), "", str(expn), m22 ** expn))
    rows.append(row("pow", enc(sym22), "", str(expn), sym22 ** expn))
rows.append(row("pow", enc(m11), "", "0", m11 ** 0))

# Shaping, transpose, trace and applyfunc.
rows.append(row("transpose", enc(m23), "", "", m23.T))
rows.append(row("transpose", enc(m32), "", "", m32.transpose()))
rows.append(row("transpose", enc(sym22), "", "", sym22.T))
rows.append(row("trace", enc(m22), "", "", m22.trace()))
rows.append(row("trace", enc(sym22), "", "", sym22.trace()))
rows.append(row("trace", enc(empty), "", "", empty.trace()))
for idx in [0, 1, -1, -2]:
    rows.append(row("row", enc(m23), "", str(idx), m23.row(idx)))
    rows.append(row("col", enc(m23), "", str(idx), m23.col(idx)))
rows.append(row("extract", enc(m23), "", "1,0;2,0", m23.extract([1, 0], [2, 0])))
rows.append(row("extract", enc(sym22), "", "-1,0;-1,0",
                sym22.extract([-1, 0], [-1, 0])))
rows.append(row("extract", enc(m23), "", "0;0,1", m23.extract([0], [0, 1])))
rows.append(row("reshape", enc(m23), "", "3,2", m23.reshape(3, 2)))
rows.append(row("reshape", enc(m23), "", "1,6", m23.reshape(1, 6)))
rows.append(row("reshape", enc(m23), "", "6,1", m23.reshape(6, 1)))
rows.append(row("reshape", enc(z03), "", "3,0", z03.reshape(3, 0)))
rows.append(row("applyfunc_square", enc(sym22), "", "", sym22.applyfunc(lambda e: e**2)))
rows.append(row("applyfunc_square", enc(rat22), "", "", rat22.applyfunc(lambda e: e**2)))
rows.append(row("applyfunc_square", enc(m23), "", "", m23.applyfunc(lambda e: e**2)))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    for line in rows:
        f.write(line + "\n")
print(f"wrote {OUT}: {len(rows)} cases")
