#!/usr/bin/env python3
"""Generate golden TSV for the matrices determinant/inverse slice.

Run from the symcpp directory with PYTHONDONTWRITEBYTECODE=1 and the frozen
SymPy checkout on PYTHONPATH.
"""
import os

from sympy import I, Matrix, Rational, latex, srepr, sqrt, sstr, symbols

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_matrices_det.tsv")

x, y, z = symbols("x y z")


def enc(matrix):
    return ";".join("|".join(str(element) for element in row)
                    for row in matrix.tolist())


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

empty = Matrix([])
m11 = Matrix([[x]])
one11 = Matrix([[5]])
half11 = Matrix([[Rational(1, 2)]])
m22 = Matrix([[1, 2], [3, 4]])
zero_pivot22 = Matrix([[0, 1], [2, 3]])
sym22 = Matrix([[x, 1], [2, 3]])
sym_pair22 = Matrix([[x, y], [y + 1, 2 * x]])
rat22 = Matrix([[Rational(1, 2), -Rational(3, 2)],
                [Rational(5, 3), 0]])
sqrt22 = Matrix([[sqrt(2), 1], [1, sqrt(2)]])
complex22 = Matrix([[I, 1], [0, 2]])
float22 = Matrix([[1.0, 2.0], [3.0, 4.0]])
m33 = Matrix([[1, 2, 3], [4, 5, 6], [7, 8, 10]])
zero_pivot33 = Matrix([[0, 1, 2], [3, 4, 5], [6, 7, 9]])
sym33 = Matrix([[x, 1, 0], [2, y, 1], [0, 3, z]])
rat33 = Matrix([[Rational(1, 2), 2, -1],
                [3, Rational(1, 3), 0],
                [0, 2, 4]])
tri33 = Matrix([[x, 1, 2], [0, y, 3], [0, 0, z]])
m44 = Matrix([[1, 2, 3, 4], [5, 6, 7, 8], [9, 10, 12, 12], [13, 14, 15, 17]])
zero_pivot44 = Matrix([[0, 1, 0, 0], [1, 0, 0, 0],
                       [0, 0, 0, 1], [0, 0, 1, 0]])
tri44 = Matrix([[x, 1, 0, 2], [0, y, 3, 0], [0, 0, z, 1], [0, 0, 0, 2]])
sym44 = Matrix([[x, 1, 0, 0], [2, y, 1, 0], [0, 3, z, 1], [0, 0, 2, 1]])
singular33 = Matrix([[1, 2, 3], [4, 5, 6], [7, 8, 9]])
singular44 = Matrix([[1, 2, 3, 4], [2, 4, 6, 8], [0, 1, 0, 1],
                     [1, 0, 1, 0]])
hilbert4 = Matrix([[Rational(1, i + j + 1) for j in range(4)]
                   for i in range(4)])
m55 = Matrix([[i * 5 + j + 1 for j in range(5)] for i in range(5)])
m55[3, 3] = 31

# Determinants: 0x0, 1x1, 2x2, 3x3 hard-coded formulas.
for name, matrix in [
    ("empty", empty), ("m11", m11), ("one11", one11), ("half11", half11),
    ("m22", m22), ("zero_pivot22", zero_pivot22), ("sym22", sym22),
    ("sym_pair22", sym_pair22), ("rat22", rat22), ("sqrt22", sqrt22),
    ("complex22", complex22), ("float22", float22),
    ("m33", m33), ("zero_pivot33", zero_pivot33), ("sym33", sym33),
    ("rat33", rat33), ("tri33", tri33), ("singular33", singular33),
]:
    rows.append(row("det", enc(matrix), "", "", matrix.det()))

# Bareiss path for n >= 4.
for name, matrix in [
    ("m44", m44), ("zero_pivot44", zero_pivot44), ("tri44", tri44),
    ("sym44", sym44), ("singular44", singular44), ("hilbert4", hilbert4),
    ("m55", m55),
]:
    rows.append(row("det", enc(matrix), "", "", matrix.det()))

# Method-name spelling and aliases (all route through the same slice path).
for method in ["bareiss", "bareis", "berkowitz", "lu", "det_lu",
               "domain-ge", "bird", "laplace"]:
    rows.append(row("det_method", enc(m33), "", method, m33.det(method=method)))
for method in ["bareiss", "lu"]:
    rows.append(row("det_method", enc(m44), "", method, m44.det(method=method)))

# Adjugate, cofactor matrix, minors and cofactors.
for matrix in [empty, m11, m22, sym22, sym_pair22, rat22, sqrt22,
               complex22, m33, sym33, tri33, singular33]:
    rows.append(row("cofactor_matrix", enc(matrix), "", "",
                    matrix.cofactor_matrix()))
    rows.append(row("adjugate", enc(matrix), "", "", matrix.adjugate()))
for matrix in [m33, sym33, singular33]:
    for i, j in [(0, 0), (0, 2), (1, 1), (2, 0), (-1, -1), (-2, 0)]:
        rows.append(row("cofactor", enc(matrix), "", "%d,%d" % (i, j),
                        matrix.cofactor(i, j)))
        rows.append(row("minor", enc(matrix), "", "%d,%d" % (i, j),
                        matrix.minor(i, j)))
for i, j in [(0, 0), (0, 2), (1, 1), (-1, -1), (-2, 0)]:
    rows.append(row("minor_submatrix", enc(m33), "", "%d,%d" % (i, j),
                    m33.minor_submatrix(i, j)))
rows.append(row("minor_submatrix", enc(Matrix([[1, 2, 3], [4, 5, 6]])),
                "", "1,2",
                Matrix([[1, 2, 3], [4, 5, 6]]).minor_submatrix(1, 2)))

# Inverse: default dense result and inverse_ADJ, plus negative integer powers.
for matrix in [empty, m11, one11, half11, m22, zero_pivot22, sym22,
               sym_pair22, rat22, sqrt22, complex22, m33,
               zero_pivot33, sym33, rat33, tri33,
               Matrix([[2, -1, 0], [-1, 2, -1], [0, 0, 2]]),
               Matrix([[x, 1], [2, 3]])]:
    rows.append(row("inv", enc(matrix), "", "", matrix.inv()))
for matrix in [m22, sym22, sym33, rat22, float22]:
    rows.append(row("inverse_adj", enc(matrix), "", "",
                    matrix.inverse_ADJ()))
for matrix, exponent in [(m22, -1), (m22, -2), (m22, -3),
                         (sym22, -1), (rat22, -1), (m33, -1),
                         (m33, -2), (Matrix([[x, 1], [2, 3]]), -1)]:
    rows.append(row("pow", enc(matrix), "", str(exponent),
                    matrix.pow(exponent)))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    f.write("\n".join(rows) + "\n")
print("wrote %s: %d cases" % (OUT, len(rows)))
