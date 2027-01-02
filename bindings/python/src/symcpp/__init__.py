"""SymC++ native Python binding (ctypes over the C ABI)."""

from __future__ import annotations

from ._ffi import SymCppError, get_lib
from . import expr as _expr
from .expr import (
    Add,
    E,
    Expr,
    I,
    Integer,
    Mul,
    Pow,
    Rational,
    S,
    Symbol,
    binomial,
    exp,
    exp1,
    expand,
    expand_func,
    expand_log,
    expand_mul,
    expand_multinomial,
    expand_power_base,
    expand_power_exp,
    factorial,
    factorial2,
    falling_factorial,
    imaginary_unit,
    integer,
    log,
    parse_expr,
    pi,
    pow,
    rational,
    rising_factorial,
    subfactorial,
    symbol,
    sympify,
    zoo,
)
from . import logic, ntheory, polys
from .logic import (
    And,
    BooleanFalse,
    BooleanTrue,
    Equivalent,
    Exclusive,
    ITE,
    Implies,
    Nand,
    Nor,
    Not,
    Or,
    Xnor,
    Xor,
)
from .polys import Poly

__all__ = [
    "Add", "And", "BooleanFalse", "BooleanTrue", "E", "Equivalent", "Exclusive",
    "Expr", "I", "ITE", "Implies", "Integer", "Mul", "Nand", "Nor", "Not",
    "Or", "Poly", "Pow", "Rational", "S", "Symbol", "SymCppError", "Xnor",
    "Xor", "binomial", "exp", "exp1", "expand", "expand_func", "expand_log",
    "expand_mul", "expand_multinomial", "expand_power_base", "expand_power_exp",
    "factorial", "factorial2", "falling_factorial", "get_lib",
    "imaginary_unit", "integer", "log", "logic", "ntheory", "parse_expr", "pi",
    "polys", "pow", "rational", "rising_factorial", "subfactorial", "symbol",
    "sympify", "zoo",
]


def status_message(status: int) -> str:
    """Return the C ABI status message for a numeric status code."""
    raw = get_lib().sym_status_message(int(status))
    return raw.decode("utf-8", "replace") if raw else ""
