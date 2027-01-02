#!/usr/bin/env python3
"""Generate golden TSV for the matrices eigenvalue/eigenvector slice.

Run from the symcpp directory with PYTHONDONTWRITEBYTECODE=1 and the frozen
SymPy checkout on PYTHONPATH.
"""
import os

from sympy import (Matrix, Rational, I, latex, srepr, sstr, symbols,
                   default_sort_key)

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "golden_matrices_eigen.tsv")


def enc(matrix):
    return ";".join("|".join(str(element) for element in row)
                    for row in matrix.tolist())


def esc(text):
    return text.replace("\n", "\\n")


def expected(value):
    return esc(sstr(value)), esc(srepr(value)), esc(latex(value))


def row(op, a="", b="", param="", value=None):
    if value is not None and isinstance(value, tuple):
        s, r, l = value
    elif value is not None:
        s, r, l = expected(value)
    else:
        s = r = l = ""
    return "\t".join([op, a, b, param, s, r, l])


def render_eigenvals(items):
    outs = []
    for renderer in (sstr, srepr, latex):
        parts = [renderer(k) + "##" + str(v) for k, v in items]
        outs.append(esc(" @@ ".join(parts)))
    return tuple(outs)


def render_eigenvects(entries):
    outs = []
    for renderer in (sstr, srepr, latex):
        comps = []
        for val, mult, basis in entries:
            bparts = "%%".join(renderer(vec) for vec in basis)
            comps.append(renderer(val) + "##" + str(mult) + "##" + bparts)
        outs.append(esc(" @@ ".join(comps)))
    return tuple(outs)


rows = []

m_empty = Matrix([])
m11 = Matrix([[5]])
m11_neg = Matrix([[-Rational(3, 2)]])
m11_zero = Matrix([[0]])
m_ident2 = Matrix([[1, 0], [0, 1]])
m_diag2 = Matrix([[1, 2], [0, 3]])
m22 = Matrix([[1, 2], [3, 4]])
m_rot = Matrix([[0, 1], [-1, 0]])
m_fib = Matrix([[1, 1], [1, 0]])
m_nil = Matrix([[0, 1], [0, 0]])
m_zero2 = Matrix.zeros(2, 2)
m_22 = Matrix([[2, 0], [0, 2]])
m_defect = Matrix([[3, 1], [0, 3]])
m_rank1 = Matrix([[1, 1], [1, 1]])
m_half = Matrix([[Rational(1, 2), Rational(1, 2)],
                 [Rational(1, 2), Rational(1, 2)]])
m_complex_shift = Matrix([[1, -1], [1, 1]])
m_quad_irr = Matrix([[1, 2], [1, 3]])
m_sym_probe = Matrix([[2, -1], [1, 0]])
m_rat22 = Matrix([[Rational(1, 2), Rational(3, 2)],
                  [Rational(1, 3), Rational(5, 6)]])

m_diag3 = Matrix([[1, 2, 0], [0, 3, 0], [2, -4, 2]])
m_symdiag = Matrix([[1, 0, 0], [0, 2, 0], [0, 0, 2]])
m_tri3 = Matrix([[2, 1, 0], [0, 2, 1], [0, 0, 2]])
m_tri_rat = Matrix([[1, 2, 3], [0, 2, 4], [0, 0, 3]])
m_ident3 = Matrix.eye(3)
m_zero3 = Matrix.zeros(3, 3)
m_block = Matrix([[0, 1, 0], [-1, 0, 0], [0, 0, 2]])
m_block_rat = Matrix([[Rational(1, 2), 0, 0], [0, 1, 2], [0, 0, 3]])
m_rank1_3 = Matrix([[1, 2, 3], [2, 4, 6], [3, 6, 9]])

m_diag4 = Matrix.diag(1, 2, 3, 4)
m_block4 = Matrix([[1, 1, 0, 0], [1, 0, 0, 0],
                   [0, 0, 2, 0], [0, 0, 0, 3]])
m_tri4 = Matrix([[1, 1, 0, 0], [0, 1, 2, 0], [0, 0, 2, 3], [0, 0, 0, 4]])
m_ident4 = Matrix.eye(4)
m_zero4 = Matrix.zeros(4, 4)

m_diag5 = Matrix.diag(1, 2, 3, 4, 5)
m_tri5 = Matrix([[1, 1, 0, 0, 0], [0, 1, 1, 0, 0],
                 [0, 0, 2, 1, 0], [0, 0, 0, 2, 0], [0, 0, 0, 0, 3]])

matrices = [
    ("empty", m_empty), ("m11", m11), ("m11_neg", m11_neg),
    ("m11_zero", m11_zero), ("ident2", m_ident2), ("diag2", m_diag2),
    ("m22", m22), ("rot", m_rot), ("fib", m_fib), ("nil", m_nil),
    ("zero2", m_zero2), ("eig2_repeated", m_22), ("defect2", m_defect),
    ("rank1", m_rank1), ("half", m_half),
    ("complex_shift", m_complex_shift), ("quad_irr", m_quad_irr),
    ("sym_probe", m_sym_probe), ("rat22", m_rat22),
    ("diag3", m_diag3), ("symdiag", m_symdiag), ("tri3", m_tri3),
    ("tri_rat", m_tri_rat), ("ident3", m_ident3), ("zero3", m_zero3),
    ("block", m_block), ("block_rat", m_block_rat),
    ("rank1_3", m_rank1_3),
    ("diag4", m_diag4), ("block4", m_block4), ("tri4", m_tri4),
    ("ident4", m_ident4), ("zero4", m_zero4),
    ("diag5", m_diag5), ("tri5", m_tri5),
]

for name, matrix in matrices:
    rows.append(row("charpoly", enc(matrix), "", "", matrix.charpoly(symbols("lambda")).as_expr()))
    items = sorted(matrix.eigenvals().items(),
                   key=lambda kv: default_sort_key(kv[0]))
    rows.append(row("eigenvals", enc(matrix), "", "", render_eigenvals(items)))
    entries = sorted(matrix.eigenvects(), key=lambda t: default_sort_key(t[0]))
    rows.append(row("eigenvects", enc(matrix), "", "",
                    render_eigenvects(entries)))
    flag = "True" if matrix.is_diagonalizable() else "False"
    rows.append(row("is_diagonalizable", enc(matrix), "", "", (flag, flag, flag)))
    if matrix.is_diagonalizable():
        P, D = matrix.diagonalize()
        for op, pair in [("diagonalize", (P, D))]:
            outs = []
            for renderer in (sstr, srepr, latex):
                outs.append(esc(renderer(pair[0]) + " @@ " + renderer(pair[1])))
            rows.append(row(op, enc(matrix), "", "", tuple(outs)))

# Symbolic characteristic polynomials (including generator-name conflict).
x, y = symbols("x y")
for name, matrix in [
    ("sym_1x1", Matrix([[x]])),
    ("sym_2x2", Matrix([[x, 1], [2, 3]])),
    ("sym_2x2_y", Matrix([[x, y], [y + 1, 2 * x]])),
]:
    rows.append(row("charpoly", enc(matrix), "", "",
                    matrix.charpoly(symbols("lambda")).as_expr()))
rows.append(row("charpoly_conflict", enc(Matrix([[1, 2], [x, 0]])), "", "x",
                Matrix([[1, 2], [x, 0]]).charpoly(x).as_expr()))

with open(OUT, "w", encoding="utf-8") as f:
    f.write("# op\ta\tb\tparam\tsstr\tsrepr\tlatex\n")
    f.write("\n".join(rows) + "\n")
print("wrote %s: %d cases" % (OUT, len(rows)))
