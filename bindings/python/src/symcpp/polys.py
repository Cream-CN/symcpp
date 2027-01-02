"""Polynomial wrappers (sympy.polys.polytools slice)."""

from __future__ import annotations

import ctypes
from typing import Iterable, Optional, Sequence, Tuple, Union

from . import _ffi
from ._ffi import char_p_array, encode, get_lib, take_string
from .expr import Expr, ExprLike, _coerce, _from_ptr, _ptr


def _domain_bytes(domain):
    if domain is None or domain == "":
        return None
    return encode(domain)


def _gens_array(gens):
    if gens is None:
        return None, 0
    values = list(gens)
    return char_p_array(values), len(values)


class Poly:
    """Opaque polynomial handle (sparse multivariate over ZZ/QQ)."""

    __slots__ = ("_handle", "_refcount")

    def __init__(self, handle):
        if isinstance(handle, Poly):
            # Share the immutable C handle; the last wrapper frees it.
            self._handle = handle._handle
            self._refcount = handle._refcount
            self._refcount[0] += 1
        else:
            self._handle = handle
            self._refcount = [1]

    @classmethod
    def _adopt(cls, handle) -> "Poly":
        if not handle:
            _ffi.raise_last_error()
        return cls(handle)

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
            get_lib().sym_poly_free(handle)
        except Exception:
            pass

    def _h(self):
        if self._handle is None:
            raise ValueError("polynomial handle has already been released")
        return self._handle

    @classmethod
    def from_expr(cls, expr: ExprLike, gens: Optional[Sequence[str]] = None,
                  domain: Optional[str] = None) -> "Poly":
        e = _coerce(expr)
        arr, n = _gens_array(gens)
        return cls._adopt(
            get_lib().sym_poly_from_expr(_ptr(e), arr, n, _domain_bytes(domain))
        )

    @classmethod
    def from_dict(cls, gens: Sequence[str], terms: Iterable[Tuple[Sequence[int], int, int]],
                  domain: Optional[str] = None) -> "Poly":
        items = list(terms)
        ngens = len(gens)
        nterms = len(items)
        arr, count = _gens_array(gens)
        exponents = []
        numerators = []
        denominators = []
        for exp, num, den in items:
            if len(exp) != ngens:
                raise ValueError("each exponent tuple must have len(gens) entries")
            exponents.extend(int(x) for x in exp)
            numerators.append(int(num))
            denominators.append(int(den))
        exp_arr = (ctypes.c_int * len(exponents))(*exponents) if exponents else None
        num_arr = (ctypes.c_longlong * nterms)(*numerators) if nterms else None
        den_arr = (ctypes.c_longlong * nterms)(*denominators) if nterms else None
        return cls._adopt(
            get_lib().sym_poly_from_dict(
                arr, count, exp_arr, num_arr, den_arr, nterms, _domain_bytes(domain)
            )
        )

    @classmethod
    def zero(cls, gens: Sequence[str], domain: Optional[str] = None) -> "Poly":
        arr, n = _gens_array(gens)
        return cls._adopt(get_lib().sym_poly_zero(arr, n, _domain_bytes(domain)))

    @classmethod
    def one(cls, gens: Sequence[str], domain: Optional[str] = None) -> "Poly":
        arr, n = _gens_array(gens)
        return cls._adopt(get_lib().sym_poly_one(arr, n, _domain_bytes(domain)))

    def __str__(self):
        return take_string(get_lib().sym_poly_str(self._h()))

    def __repr__(self):
        return self.__str__()

    def as_expr(self) -> Expr:
        return _from_ptr(get_lib().sym_poly_as_expr(self._h()))

    @property
    def domain_name(self) -> str:
        return take_string(get_lib().sym_poly_domain_name(self._h()))

    def lc(self) -> Expr:
        return _from_ptr(get_lib().sym_poly_lc(self._h()))

    def tc(self) -> Expr:
        return _from_ptr(get_lib().sym_poly_tc(self._h()))

    def content_expr(self) -> Expr:
        return _from_ptr(get_lib().sym_poly_content(self._h()))

    def __len__(self):
        lib = get_lib()
        result = int(lib.sym_poly_length(self._h()))
        if lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return result

    def degree(self, gen: int = 0) -> int:
        lib = get_lib()
        result = int(lib.sym_poly_degree(self._h(), gen))
        # The zero polynomial legitimately has degree -1 with SYM_OK; only
        # the thread-local status signals a real error (e.g. bad generator).
        if lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return result

    def total_degree(self) -> int:
        lib = get_lib()
        result = int(lib.sym_poly_total_degree(self._h()))
        if lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return result

    def homogeneous_order(self) -> Optional[int]:
        lib = get_lib()
        out = ctypes.c_longlong(0)
        status = int(lib.sym_poly_homogeneous_order(self._h(), ctypes.byref(out)))
        if status == -1 or lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        if status == 0:
            return None
        return int(out.value)

    def eq(self, other: "Poly", strict: bool = False) -> bool:
        lib = get_lib()
        result = int(lib.sym_poly_eq(self._h(), other._h(), int(strict)))
        if result == -1 or lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return bool(result)

    def __eq__(self, other):
        if not isinstance(other, Poly):
            return NotImplemented
        return self.eq(other)

    def _pred(self, name: str) -> bool:
        lib = get_lib()
        result = int(getattr(lib, name)(self._h()))
        if result == -1 or lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return bool(result)

    is_zero = property(lambda self: self._pred("sym_poly_is_zero"))
    is_one = property(lambda self: self._pred("sym_poly_is_one"))
    is_monic = property(lambda self: self._pred("sym_poly_is_monic"))
    is_primitive = property(lambda self: self._pred("sym_poly_is_primitive"))
    is_ground = property(lambda self: self._pred("sym_poly_is_ground"))
    is_linear = property(lambda self: self._pred("sym_poly_is_linear"))
    is_quadratic = property(lambda self: self._pred("sym_poly_is_quadratic"))
    is_monomial = property(lambda self: self._pred("sym_poly_is_monomial"))
    is_homogeneous = property(lambda self: self._pred("sym_poly_is_homogeneous"))
    is_univariate = property(lambda self: self._pred("sym_poly_is_univariate"))
    is_multivariate = property(lambda self: self._pred("sym_poly_is_multivariate"))
    is_sqf = property(lambda self: self._pred("sym_poly_is_sqf"))

    def _binary(self, name: str, other: "Poly") -> "Poly":
        return Poly._adopt(getattr(get_lib(), name)(self._h(), other._h()))

    def _ground(self, name: str, ground: ExprLike) -> "Poly":
        g = _coerce(ground)
        return Poly._adopt(
            getattr(get_lib(), name)(self._h(), _ptr(g))
        )

    def __add__(self, other):
        if isinstance(other, Poly):
            return self._binary("sym_poly_add", other)
        return self._ground("sym_poly_add_ground", other)

    def __radd__(self, other):
        return self.__add__(other)

    def __sub__(self, other):
        if isinstance(other, Poly):
            return self._binary("sym_poly_sub", other)
        return self._ground("sym_poly_sub_ground", other)

    def __rsub__(self, other):
        result = self._ground("sym_poly_sub_ground", other)
        return -result

    def __mul__(self, other):
        if isinstance(other, Poly):
            return self._binary("sym_poly_mul", other)
        return self._ground("sym_poly_mul_ground", other)

    def __rmul__(self, other):
        return self.__mul__(other)

    def __neg__(self):
        return Poly._adopt(get_lib().sym_poly_neg(self._h()))

    def __abs__(self):
        return Poly._adopt(get_lib().sym_poly_abs(self._h()))

    def sqr(self) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_sqr(self._h()))

    def __pow__(self, exponent: int):
        if not isinstance(exponent, int):
            raise TypeError("polynomial exponent must be an int")
        return Poly._adopt(get_lib().sym_poly_pow(self._h(), exponent))

    def div(self, other: "Poly", auto: bool = True) -> Tuple["Poly", "Poly"]:
        lib = get_lib()
        q = ctypes.c_void_p()
        r = ctypes.c_void_p()
        status = int(lib.sym_poly_div(
            self._h(), other._h(), int(auto), ctypes.byref(q), ctypes.byref(r)
        ))
        if status == -1 or lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return Poly._adopt(q.value), Poly._adopt(r.value)

    def rem(self, other: "Poly", auto: bool = True) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_rem(self._h(), other._h(), int(auto)))

    def quo(self, other: "Poly", auto: bool = True) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_quo(self._h(), other._h(), int(auto)))

    def exquo(self, other: "Poly", auto: bool = True) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_exquo(self._h(), other._h(), int(auto)))

    def gcd(self, other: "Poly") -> "Poly":
        return self._binary("sym_poly_gcd", other)

    def lcm(self, other: "Poly") -> "Poly":
        return self._binary("sym_poly_lcm", other)

    def cofactors(self, other: "Poly") -> Tuple["Poly", "Poly"]:
        lib = get_lib()
        a = ctypes.c_void_p()
        b = ctypes.c_void_p()
        status = int(lib.sym_poly_cofactors(
            self._h(), other._h(), ctypes.byref(a), ctypes.byref(b)
        ))
        if status != 1 or lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return Poly._adopt(a.value), Poly._adopt(b.value)

    def primitive(self) -> Tuple[Expr, "Poly"]:
        lib = get_lib()
        content = ctypes.c_void_p()
        primitive = ctypes.c_void_p()
        status = int(lib.sym_poly_primitive(
            self._h(), ctypes.byref(content), ctypes.byref(primitive)
        ))
        if status != 1 or lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        return _from_ptr(content.value), Poly._adopt(primitive.value)

    def monic(self, auto: bool = True) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_monic(self._h(), int(auto)))

    def diff(self, gen: int = 0, times: int = 1) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_diff(self._h(), gen, times))

    def eval(self, gen: str, value: ExprLike, auto: bool = True) -> Union["Poly", Expr]:
        lib = get_lib()
        v = _coerce(value)
        out_poly = ctypes.c_void_p()
        out_expr = ctypes.c_void_p()
        status = int(lib.sym_poly_eval(
            self._h(), encode(gen), _ptr(v), int(auto),
            ctypes.byref(out_poly), ctypes.byref(out_expr),
        ))
        if status != 1 or lib.sym_last_status() != 0:
            _ffi.raise_last_error()
        if out_poly.value:
            return Poly._adopt(out_poly.value)
        return _from_ptr(out_expr.value)

    def homogenize(self, s: str) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_homogenize(self._h(), encode(s)))

    def sqf_part(self) -> "Poly":
        return Poly._adopt(get_lib().sym_poly_sqf_part(self._h()))

    def resultant(self, other: "Poly") -> Expr:
        return _from_ptr(get_lib().sym_poly_resultant(self._h(), other._h()))

    def discriminant(self) -> Expr:
        return _from_ptr(get_lib().sym_poly_discriminant(self._h()))
