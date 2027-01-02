"""Propositional logic wrappers (sympy.logic.boolalg slice)."""

from __future__ import annotations

import ctypes
from typing import Iterable, List, Optional, Sequence, Tuple, Union

from . import _ffi
from ._ffi import encode, expr_array, get_lib, take_string
from .expr import Expr, ExprLike, _coerce, _from_ptr, _ptr


def _values(args: Iterable[ExprLike]):
    vals = [_coerce(a) for a in args]
    handles = [_ptr(v) for v in vals]
    return vals, handles


def _nary(name: str, args: Iterable[ExprLike]) -> Expr:
    vals, handles = _values(args)
    return _from_ptr(getattr(get_lib(), name)(expr_array(handles), len(handles)))


def _unary(name: str, arg: ExprLike) -> Expr:
    value = _coerce(arg)
    return _from_ptr(getattr(get_lib(), name)(_ptr(value)))


def _binary(name: str, a: ExprLike, b: ExprLike) -> Expr:
    left = _coerce(a)
    right = _coerce(b)
    return _from_ptr(
        getattr(get_lib(), name)(_ptr(left), _ptr(right))
    )


def BooleanTrue() -> Expr:
    return _from_ptr(get_lib().sym_boolean_true())


def BooleanFalse() -> Expr:
    return _from_ptr(get_lib().sym_boolean_false())


def as_boolean(expr: ExprLike) -> Expr:
    return _unary("sym_as_boolean", expr)


def Not(expr: ExprLike) -> Expr:
    return _unary("sym_not", expr)


def And(*args: ExprLike) -> Expr:
    return _nary("sym_and", args)


def Or(*args: ExprLike) -> Expr:
    return _nary("sym_or", args)


def Xor(*args: ExprLike) -> Expr:
    return _nary("sym_xor", args)


def Nand(*args: ExprLike) -> Expr:
    return _nary("sym_nand", args)


def Nor(*args: ExprLike) -> Expr:
    return _nary("sym_nor", args)


def Xnor(*args: ExprLike) -> Expr:
    return _nary("sym_xnor", args)


def Exclusive(*args: ExprLike) -> Expr:
    return _nary("sym_exclusive", args)


def Implies(a: ExprLike, b: ExprLike) -> Expr:
    return _binary("sym_implies", a, b)


def Equivalent(*args: ExprLike) -> Expr:
    return _nary("sym_equivalent", args)


def ITE(condition: ExprLike, true_branch: ExprLike, false_branch: ExprLike) -> Expr:
    cond = _coerce(condition)
    yes = _coerce(true_branch)
    no = _coerce(false_branch)
    return _from_ptr(
        get_lib().sym_ite(_ptr(cond), _ptr(yes), _ptr(no))
    )


def _pred(name: str, expr: ExprLike, *extra) -> bool:
    lib = get_lib()
    value = _coerce(expr)
    result = int(getattr(lib, name)(_ptr(value), *extra))
    if result == -1 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return bool(result)


def is_literal(expr: ExprLike) -> bool:
    return _pred("sym_is_literal", expr)


def is_nnf(expr: ExprLike, simplify: bool = True) -> bool:
    return _pred("sym_is_nnf", expr, int(simplify))


def is_cnf(expr: ExprLike) -> bool:
    return _pred("sym_is_cnf", expr)


def is_dnf(expr: ExprLike) -> bool:
    return _pred("sym_is_dnf", expr)


def is_anf(expr: ExprLike) -> bool:
    return _pred("sym_is_anf", expr)


def to_nnf(expr: ExprLike, simplify: bool = True, form: Optional[str] = None) -> Expr:
    e = _coerce(expr)
    return _from_ptr(
        get_lib().sym_to_nnf(
            _ptr(e), int(simplify), encode(form) if form else None
        )
    )


def to_cnf(expr: ExprLike, simplify: bool = False, force: bool = False) -> Expr:
    e = _coerce(expr)
    return _from_ptr(
        get_lib().sym_to_cnf(_ptr(e), int(simplify), int(force))
    )


def to_dnf(expr: ExprLike, simplify: bool = False, force: bool = False) -> Expr:
    e = _coerce(expr)
    return _from_ptr(
        get_lib().sym_to_dnf(_ptr(e), int(simplify), int(force))
    )


def to_anf(expr: ExprLike, deep: bool = True) -> Expr:
    e = _coerce(expr)
    return _from_ptr(get_lib().sym_to_anf(_ptr(e), int(deep)))


def eliminate_implications(expr: ExprLike, form: Optional[str] = None) -> Expr:
    e = _coerce(expr)
    return _from_ptr(
        get_lib().sym_eliminate_implications(
            _ptr(e), encode(form) if form else None
        )
    )


def simplify_logic(expr: ExprLike, form: Optional[str] = None, deep: bool = True,
                   force: bool = False, dontcare: Optional[ExprLike] = None) -> Expr:
    e = _coerce(expr)
    dc = _coerce(dontcare) if dontcare is not None else None
    return _from_ptr(
        get_lib().sym_simplify_logic(
            _ptr(e),
            encode(form) if form else None,
            int(deep),
            int(force),
            _ptr(dc) if dc is not None else None,
        )
    )


def _flatten_vector(name: str, expr: ExprLike) -> List[Expr]:
    lib = get_lib()
    e = _coerce(expr)
    count = ctypes.c_size_t(0)
    ptr = getattr(lib, name)(_ptr(e), ctypes.byref(count))
    if not ptr:
        if lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return []
    try:
        texts = []
        for idx in range(count.value):
            elem = ctypes.cast(ptr, ctypes.POINTER(ctypes.c_void_p))[idx]
            texts.append(take_string(lib.sym_str(elem)))
    finally:
        lib.sym_expr_array_free(ptr, count.value)
    return [_from_ptr(lib.sym_parse_expr(t.encode("utf-8"))) for t in texts]


def conjuncts(expr: ExprLike) -> List[Expr]:
    return _flatten_vector("sym_conjuncts", expr)


def disjuncts(expr: ExprLike) -> List[Expr]:
    return _flatten_vector("sym_disjuncts", expr)


def gateinputcount(expr: ExprLike) -> int:
    lib = get_lib()
    e = _coerce(expr)
    result = int(lib.sym_gateinputcount(_ptr(e)))
    if result < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return result


def term_to_integer(bits: str) -> int:
    if not isinstance(bits, str):
        raise TypeError("bits must be a bit string such as '101'")
    lib = get_lib()
    result = int(lib.sym_term_to_integer(encode(bits)))
    if result == -1 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return result


def integer_to_term(value: int, bits: int) -> List[int]:
    if not isinstance(value, int):
        raise TypeError("value must be an integer")
    if not isinstance(bits, int) or bits < 0:
        # A negative bits would wrap to a huge size_t before reaching the C
        # validation; reject it up front with a Python-level error.
        raise ValueError("bits must be a non-negative integer")
    if bits > 2**31 - 1:
        raise ValueError("bits exceeds the supported range")
    lib = get_lib()
    out_len = ctypes.c_size_t(0)
    ptr = lib.sym_integer_to_term(value, bits, ctypes.byref(out_len))
    if not ptr:
        _ffi.raise_last_error()
    try:
        return [int(ptr[i]) for i in range(out_len.value)]
    finally:
        lib.sym_ints_free(ptr)


def _truth_table_value(lib, row) -> Union[bool, Expr, str]:
    """Convert a C truth-table row value.

    Boolean functions yield BooleanTrue/BooleanFalse (printed ``True`` /
    ``False``).  Arithmetic literals yield an Integer and expressions with
    omitted variables stay symbolic; those must not be collapsed to
    ``False`` merely because their printed form is not ``"True"``.
    """
    text = take_string(lib.sym_str(row.value))
    if text == "True":
        return True
    if text == "False":
        return False
    try:
        return _from_ptr(lib.sym_parse_expr(text.encode("utf-8")))
    except _ffi.SymCppError:
        # Defensive fallback: never lose the printed value.
        return text


def truth_table(expr: ExprLike, variables: Iterable[ExprLike] = (),
                with_inputs: bool = True
                ) -> List[Tuple[Optional[Tuple[int, ...]], Union[bool, Expr, str]]]:
    """Return ``(input_bits, value)`` rows in lexicographic input order.

    ``value`` is a Python ``bool`` for Boolean results, an :class:`Expr` for
    arithmetic/symbolic results, or the printed string if it cannot be
    parsed.  ``input_bits`` is ``None`` when the C layer reports no input
    vector (``with_inputs=False`` or zero variables).
    """
    lib = get_lib()
    e = _coerce(expr)
    vals = [_coerce(v) for v in variables]
    handles = [_ptr(v) for v in vals]
    nrows = ctypes.c_size_t(0)
    rows = lib.sym_truth_table(
        _ptr(e), expr_array(handles), len(handles), int(with_inputs),
        ctypes.byref(nrows),
    )
    if not rows:
        if lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return []
    result = []
    try:
        for idx in range(nrows.value):
            row = rows[idx]
            inputs = None
            if row.inputs:
                inputs = tuple(int(row.inputs[j]) for j in range(row.ninputs))
            value = _truth_table_value(lib, row)
            result.append((inputs, value))
    finally:
        lib.sym_truth_table_free(rows, nrows.value)
    return result


def _expr_vector(variables):
    vals = [_coerce(v) for v in variables]
    handles = [_ptr(v) for v in vals]
    return vals, handles


def _int_array(values):
    items = [int(v) for v in values]
    if not items:
        return None, 0
    return (ctypes.c_int * len(items))(*items), len(items)


def sop_form(variables: Sequence[ExprLike], minterms: Sequence[int],
             dontcares: Sequence[int] = ()) -> Expr:
    vals, handles = _expr_vector(variables)
    mins, nmins = _int_array(minterms)
    dcs, ndcs = _int_array(dontcares)
    return _from_ptr(
        get_lib().sym_sop_form(
            expr_array(handles), len(handles), mins, nmins, dcs, ndcs
        )
    )


def pos_form(variables: Sequence[ExprLike], minterms: Sequence[int],
             dontcares: Sequence[int] = ()) -> Expr:
    vals, handles = _expr_vector(variables)
    mins, nmins = _int_array(minterms)
    dcs, ndcs = _int_array(dontcares)
    return _from_ptr(
        get_lib().sym_pos_form(
            expr_array(handles), len(handles), mins, nmins, dcs, ndcs
        )
    )


def anf_form(variables: Sequence[ExprLike], truthvalues: Sequence[int]) -> Expr:
    vals, handles = _expr_vector(variables)
    tv, ntv = _int_array(truthvalues)
    return _from_ptr(
        get_lib().sym_anf_form(expr_array(handles), len(handles), tv, ntv)
    )


def anf_coeffs(truthvalues: Sequence[int]) -> List[int]:
    tv, ntv = _int_array(truthvalues)
    out_len = ctypes.c_size_t(0)
    lib = get_lib()
    ptr = lib.sym_anf_coeffs(tv, ntv, ctypes.byref(out_len))
    if not ptr:
        if lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return []
    try:
        return [int(ptr[i]) for i in range(out_len.value)]
    finally:
        lib.sym_ints_free(ptr)


def bool_minterm(value: int, variables: Sequence[ExprLike]) -> Expr:
    vals, handles = _expr_vector(variables)
    return _from_ptr(lib_minterm("sym_bool_minterm", value, handles))


def bool_maxterm(value: int, variables: Sequence[ExprLike]) -> Expr:
    vals, handles = _expr_vector(variables)
    return _from_ptr(lib_minterm("sym_bool_maxterm", value, handles))


def bool_monomial(value: int, variables: Sequence[ExprLike]) -> Expr:
    vals, handles = _expr_vector(variables)
    return _from_ptr(lib_minterm("sym_bool_monomial", value, handles))


def lib_minterm(name: str, value: int, handles):
    return getattr(get_lib(), name)(value, expr_array(handles), len(handles))
