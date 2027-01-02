"""Expression API for the SymC++ Python binding."""

from __future__ import annotations

import ctypes
from typing import Iterable, Optional, Union

from . import _ffi
from ._ffi import ExpandOptions, SymCppError, encode, expr_array, get_lib, take_string

ExprLike = Union["Expr", int, str]


def _ptr(expr: "Expr") -> int:
    if not isinstance(expr, Expr):
        raise TypeError("expected a symcpp.Expr")
    if expr._handle is None:
        raise ValueError("expression handle has already been released")
    return expr._handle


def _coerce(value: ExprLike) -> "Expr":
    if isinstance(value, Expr):
        return value
    if isinstance(value, bool):
        return Integer(int(value))
    if isinstance(value, int):
        return Integer(value)
    if isinstance(value, str):
        return sympify(value)
    if isinstance(value, float):
        return sympify(repr(value))
    raise TypeError(f"cannot coerce {type(value).__name__} to symcpp.Expr")


def _from_ptr(ptr) -> "Expr":
    if not ptr:
        _ffi.raise_last_error()
    return Expr(ptr)


class Expr:
    """Immutable symbolic expression backed by a symcpp::Basic handle.

    Copying an :class:`Expr` shares the same immutable C handle; a small
    shared reference count ensures the handle is freed exactly once when the
    last wrapper is collected.
    """

    __slots__ = ("_handle", "_refcount")

    def __init__(self, handle):
        if isinstance(handle, Expr):
            self._handle = handle._handle
            self._refcount = handle._refcount
            self._refcount[0] += 1
        else:
            self._handle = handle
            self._refcount = [1]

    @classmethod
    def _adopt(cls, handle) -> "Expr":
        return _from_ptr(handle)

    def __del__(self):
        handle = getattr(self, "_handle", None)
        refcount = getattr(self, "_refcount", None)
        if not handle or refcount is None:
            return
        refcount[0] -= 1
        if refcount[0] != 0:
            return
        self._handle = None
        try:
            get_lib().sym_expr_free(handle)
        except Exception:
            pass

    def _unary_call(self, name: str) -> "Expr":
        return _from_ptr(getattr(get_lib(), name)(_ptr(self)))

    def _binary_call(self, name: str, other: ExprLike) -> "Expr":
        right = _coerce(other)
        return _from_ptr(getattr(get_lib(), name)(_ptr(self), _ptr(right)))

    def __add__(self, other):
        return Add(self, _coerce(other))

    def __radd__(self, other):
        return Add(_coerce(other), self)

    def __sub__(self, other):
        return Add(self, Mul(Integer(-1), _coerce(other)))

    def __rsub__(self, other):
        return Add(_coerce(other), Mul(Integer(-1), self))

    def __mul__(self, other):
        return Mul(self, _coerce(other))

    def __rmul__(self, other):
        return Mul(_coerce(other), self)

    def __truediv__(self, other):
        return Mul(self, Pow(_coerce(other), Integer(-1)))

    def __rtruediv__(self, other):
        return Mul(_coerce(other), Pow(self, Integer(-1)))

    def __pow__(self, other):
        return Pow(self, _coerce(other))

    def __rpow__(self, other):
        return Pow(_coerce(other), self)

    def __neg__(self):
        return Mul(Integer(-1), self)

    def __pos__(self):
        return self

    def __str__(self):
        return take_string(get_lib().sym_str(_ptr(self)))

    def srepr(self) -> str:
        return take_string(get_lib().sym_srepr(_ptr(self)))

    def latex(self) -> str:
        return take_string(get_lib().sym_latex(_ptr(self)))

    def __repr__(self):
        return self.srepr()

    def evalf(self, n: int = 15) -> "Expr":
        if not isinstance(n, int) or n < 1:
            raise ValueError("n must be a positive integer")
        return _from_ptr(get_lib().sym_evalf(_ptr(self), n))

    def expand(self, **options) -> "Expr":
        return expand(self, **options)

    def assumption(self, fact: str) -> Optional[bool]:
        """Return True/False, or None when the fact is unknown."""
        if not isinstance(fact, str):
            raise TypeError("fact must be a string")
        lib = get_lib()
        value = int(lib.sym_assumption(_ptr(self), encode(fact)))
        if lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        if value == 1:
            return True
        if value == 0:
            return False
        return None

    def is_true(self, fact: str) -> bool:
        return self.assumption(fact) is True


def symbol(name: str) -> Expr:
    if not isinstance(name, str):
        raise TypeError("symbol name must be a string")
    return _from_ptr(get_lib().sym_symbol(encode(name)))


def integer(value: int) -> Expr:
    if not isinstance(value, int):
        raise TypeError("integer value must be an int")
    if not -(2**63) <= value < 2**63:
        raise OverflowError("integer value does not fit in signed 64-bit")
    return _from_ptr(get_lib().sym_integer(value))


def rational(p: int, q: int) -> Expr:
    if not isinstance(p, int) or not isinstance(q, int):
        raise TypeError("rational numerator and denominator must be ints")
    return _from_ptr(get_lib().sym_rational(p, q))


def imaginary_unit() -> Expr:
    return _from_ptr(get_lib().sym_imaginary_unit())


def exp1() -> Expr:
    return _from_ptr(get_lib().sym_exp1())


def pi() -> Expr:
    return _from_ptr(get_lib().sym_pi())


def zoo() -> Expr:
    return _from_ptr(get_lib().sym_zoo())


def _unary(name: str):
    def call(arg: ExprLike) -> Expr:
        value = _coerce(arg)
        return _from_ptr(getattr(get_lib(), name)(_ptr(value)))

    call.__name__ = name.replace("sym_", "")
    return call


def _binary(name: str):
    def call(a: ExprLike, b: ExprLike) -> Expr:
        left = _coerce(a)
        right = _coerce(b)
        return _from_ptr(
            getattr(get_lib(), name)(_ptr(left), _ptr(right))
        )

    call.__name__ = name.replace("sym_", "")
    return call


exp = _unary("sym_exp")
log = _unary("sym_log")
factorial = _unary("sym_factorial")
subfactorial = _unary("sym_subfactorial")
factorial2 = _unary("sym_factorial2")
rising_factorial = _binary("sym_rising_factorial")
falling_factorial = _binary("sym_falling_factorial")
binomial = _binary("sym_binomial")
pow = _binary("sym_pow")


def _nary(name: str, args: Iterable[ExprLike]) -> Expr:
    values = [_coerce(a) for a in args]
    handles = [_ptr(a) for a in values]
    arr = expr_array(handles)
    return _from_ptr(getattr(get_lib(), name)(arr, len(handles)))


def Add(*args: ExprLike) -> Expr:
    if len(args) == 1:
        return _coerce(args[0])
    return _nary("sym_add", args)


def Mul(*args: ExprLike) -> Expr:
    if len(args) == 1:
        return _coerce(args[0])
    return _nary("sym_mul", args)


def Pow(base: ExprLike, exponent: ExprLike) -> Expr:
    return pow(base, exponent)


def sympify(value) -> Expr:
    if isinstance(value, Expr):
        return value
    if isinstance(value, int):
        return Integer(value)
    if isinstance(value, float):
        return sympify(repr(value))
    if isinstance(value, str):
        return _from_ptr(get_lib().sym_sympify(encode(value)))
    raise TypeError(f"cannot sympify {type(value).__name__}")


def parse_expr(text: str, *, implicit_multiplication: bool = False,
               convert_xor: bool = False, rationalize: bool = False) -> Expr:
    if not isinstance(text, str):
        raise TypeError("parse_expr text must be a string")
    flags = 0
    if implicit_multiplication:
        flags |= 1
    if convert_xor:
        flags |= 2
    if rationalize:
        flags |= 4
    if flags:
        return _from_ptr(get_lib().sym_parse_expr_ex(encode(text), flags))
    return _from_ptr(get_lib().sym_parse_expr(encode(text)))


def expand(expr: ExprLike, **options) -> Expr:
    e = _coerce(expr)
    if not options:
        return _from_ptr(get_lib().sym_expand(_ptr(e)))
    known = {
        "deep", "power_base", "power_exp", "mul", "log", "multinomial", "basic",
        "func", "force", "factor", "exact", "frac", "numer", "denom", "modulus",
    }
    unknown = set(options) - known
    if unknown:
        raise TypeError(f"unknown expand option(s): {', '.join(sorted(unknown))}")
    o = ExpandOptions()
    for name in ("deep", "power_base", "power_exp", "mul", "log", "multinomial", "basic"):
        setattr(o, name, 1 if options.get(name, True) else 0)
    for name in ("func", "force", "factor", "exact", "frac", "numer", "denom"):
        setattr(o, name, 1 if options.get(name, False) else 0)
    if "modulus" in options:
        o.has_modulus = 1
        o.modulus = int(options["modulus"])
    return _from_ptr(get_lib().sym_expand_with_options(_ptr(e), ctypes.byref(o)))


def expand_mul(expr: ExprLike, deep: bool = True) -> Expr:
    e = _coerce(expr)
    return _from_ptr(get_lib().sym_expand_mul(_ptr(e), int(deep)))


def expand_multinomial(expr: ExprLike, deep: bool = True) -> Expr:
    e = _coerce(expr)
    return _from_ptr(get_lib().sym_expand_multinomial(_ptr(e), int(deep)))


def expand_log(expr: ExprLike, deep: bool = True, force: bool = False,
               factor: bool = False) -> Expr:
    e = _coerce(expr)
    return _from_ptr(
        get_lib().sym_expand_log(_ptr(e), int(deep), int(force), int(factor))
    )


def expand_power_base(expr: ExprLike, deep: bool = True, force: bool = False) -> Expr:
    e = _coerce(expr)
    return _from_ptr(
        get_lib().sym_expand_power_base(_ptr(e), int(deep), int(force))
    )


def expand_power_exp(expr: ExprLike, deep: bool = True) -> Expr:
    e = _coerce(expr)
    return _from_ptr(get_lib().sym_expand_power_exp(_ptr(e), int(deep)))


def expand_func(expr: ExprLike, deep: bool = True) -> Expr:
    e = _coerce(expr)
    return _from_ptr(get_lib().sym_expand_func(_ptr(e), int(deep)))


Symbol = symbol
Integer = integer
Rational = rational
I = imaginary_unit()
E = exp1()
S = type("S", (), {"I": I, "E": E, "pi": pi(), "zoo": zoo()})()
