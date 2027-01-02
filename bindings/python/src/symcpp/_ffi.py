"""ctypes loading and C ABI declarations for the SymC++ shared library."""

from __future__ import annotations

import ctypes
import ctypes.util
import os
import sys
from pathlib import Path
from typing import Optional


class SymCppError(Exception):
    """Error reported by the SymC++ C ABI."""

    def __init__(self, status: int, message: str):
        self.status = status
        self.message = message
        super().__init__(f"SymC++ error {status}: {message}")


class ExpandOptions(ctypes.Structure):
    _fields_ = [
        ("deep", ctypes.c_int),
        ("power_base", ctypes.c_int),
        ("power_exp", ctypes.c_int),
        ("mul", ctypes.c_int),
        ("log", ctypes.c_int),
        ("multinomial", ctypes.c_int),
        ("basic", ctypes.c_int),
        ("func", ctypes.c_int),
        ("force", ctypes.c_int),
        ("factor", ctypes.c_int),
        ("exact", ctypes.c_int),
        ("frac", ctypes.c_int),
        ("numer", ctypes.c_int),
        ("denom", ctypes.c_int),
        ("has_modulus", ctypes.c_int),
        ("modulus", ctypes.c_longlong),
    ]


class QQ(ctypes.Structure):
    _fields_ = [("numerator", ctypes.c_longlong), ("denominator", ctypes.c_longlong)]


class TruthTableRow(ctypes.Structure):
    _fields_ = [
        ("inputs", ctypes.POINTER(ctypes.c_int)),
        ("ninputs", ctypes.c_size_t),
        ("value", ctypes.c_void_p),
    ]


def _library_names():
    if sys.platform == "win32":
        return ["symcpp_c.dll", "libsymcpp_c.dll"]
    if sys.platform == "darwin":
        return ["libsymcpp_c.dylib", "symcpp_c.dylib"]
    return ["libsymcpp_c.so", "symcpp_c.so"]


def _find_library() -> str:
    explicit = os.environ.get("SYMCPP_LIBRARY")
    if explicit:
        return explicit
    dirs = []
    env_dir = os.environ.get("SYMCPP_LIB_DIR")
    if env_dir:
        dirs.append(Path(env_dir))
    here = Path(__file__).resolve().parent
    dirs.extend(
        [
            here,
            here.parent.parent / "lib",
            here.parents[3] / "build" if len(here.parents) >= 4 else here,
        ]
    )
    for directory in dirs:
        for name in _library_names():
            candidate = directory / name
            if candidate.is_file():
                return str(candidate)
    found = ctypes.util.find_library("symcpp_c")
    if found:
        return found
    names = ", ".join(_library_names())
    raise OSError(
        "unable to locate the SymC++ shared library "
        f"({names}); set SYMCPP_LIBRARY or SYMCPP_LIB_DIR"
    )


_lib = None
_c_char_p_p = ctypes.POINTER(ctypes.c_char_p)
_expr_p = ctypes.POINTER(ctypes.c_void_p)
_int_p = ctypes.POINTER(ctypes.c_int)
_ll_p = ctypes.POINTER(ctypes.c_longlong)
_size_p = ctypes.POINTER(ctypes.c_size_t)


def _configure(lib):
    def proto(name, restype, argtypes):
        fn = getattr(lib, name)
        fn.restype = restype
        fn.argtypes = argtypes
        return fn

    v = ctypes.c_void_p
    cp = ctypes.c_char_p
    i = ctypes.c_int
    u = ctypes.c_uint
    ll = ctypes.c_longlong
    sz = ctypes.c_size_t

    proto("sym_last_status", i, [])
    proto("sym_status_message", cp, [i])
    proto("sym_expr_free", None, [v])
    proto("sym_string_free", None, [v])
    proto("sym_expr_array_free", None, [_expr_p, sz])
    proto("sym_ints_free", None, [ctypes.c_void_p])
    proto("sym_poly_free", None, [v])

    proto("sym_symbol", v, [cp])
    proto("sym_integer", v, [ll])
    proto("sym_rational", v, [ll, ll])
    for name in (
        "sym_imaginary_unit",
        "sym_exp1",
        "sym_pi",
        "sym_zoo",
        "sym_boolean_true",
        "sym_boolean_false",
    ):
        proto(name, v, [])
    for name in (
        "sym_exp",
        "sym_log",
        "sym_factorial",
        "sym_subfactorial",
        "sym_factorial2",
        "sym_as_boolean",
        "sym_not",
    ):
        proto(name, v, [v])
    for name in (
        "sym_rising_factorial",
        "sym_falling_factorial",
        "sym_binomial",
        "sym_pow",
        "sym_implies",
    ):
        proto(name, v, [v, v])
    proto("sym_ite", v, [v, v, v])
    for name in ("sym_add", "sym_mul", "sym_and", "sym_or", "sym_xor", "sym_nand",
                 "sym_nor", "sym_xnor", "sym_exclusive", "sym_equivalent"):
        proto(name, v, [_expr_p, sz])
    proto("sym_expand", v, [v])
    proto("sym_expand_with_options", v, [v, ctypes.POINTER(ExpandOptions)])
    proto("sym_expand_mul", v, [v, i])
    proto("sym_expand_multinomial", v, [v, i])
    proto("sym_expand_log", v, [v, i, i, i])
    proto("sym_expand_power_base", v, [v, i, i])
    proto("sym_expand_power_exp", v, [v, i])
    proto("sym_expand_func", v, [v, i])
    proto("sym_evalf", v, [v, i])
    proto("sym_sympify", v, [cp])
    proto("sym_parse_expr", v, [cp])
    proto("sym_parse_expr_ex", v, [cp, u])
    for name in ("sym_str", "sym_srepr", "sym_latex"):
        proto(name, v, [v])
    proto("sym_assumption", i, [v, cp])

    for name in ("sym_is_literal", "sym_is_cnf", "sym_is_dnf", "sym_is_anf"):
        proto(name, i, [v])
    proto("sym_is_nnf", i, [v, i])
    proto("sym_to_nnf", v, [v, i, cp])
    proto("sym_to_cnf", v, [v, i, i])
    proto("sym_to_dnf", v, [v, i, i])
    proto("sym_to_anf", v, [v, i])
    proto("sym_eliminate_implications", v, [v, cp])
    proto("sym_simplify_logic", v, [v, cp, i, i, v])
    proto("sym_conjuncts", ctypes.POINTER(v), [v, _size_p])
    proto("sym_disjuncts", ctypes.POINTER(v), [v, _size_p])
    proto("sym_gateinputcount", ll, [v])
    proto("sym_term_to_integer", ll, [cp])
    proto("sym_integer_to_term", ctypes.POINTER(i), [ll, sz, _size_p])
    proto("sym_truth_table", ctypes.POINTER(TruthTableRow), [v, _expr_p, sz, i, _size_p])
    proto("sym_truth_table_free", None, [ctypes.POINTER(TruthTableRow), sz])
    proto("sym_sop_form", v, [_expr_p, sz, _int_p, sz, _int_p, sz])
    proto("sym_pos_form", v, [_expr_p, sz, _int_p, sz, _int_p, sz])
    proto("sym_anf_form", v, [_expr_p, sz, _int_p, sz])
    proto("sym_anf_coeffs", ctypes.POINTER(i), [_int_p, sz, _size_p])
    proto("sym_bool_minterm", v, [ll, _expr_p, sz])
    proto("sym_bool_maxterm", v, [ll, _expr_p, sz])
    proto("sym_bool_monomial", v, [ll, _expr_p, sz])

    ll_fns = (
        "sym_ntheory_prime", "sym_ntheory_primepi", "sym_ntheory_prevprime",
        "sym_ntheory_composite", "sym_ntheory_compositepi",
        "sym_ntheory_totient", "sym_ntheory_reduced_totient", "sym_ntheory_primenu",
        "sym_ntheory_primeomega", "sym_ntheory_mobius", "sym_ntheory_abundance",
    )
    for name in ll_fns:
        proto(name, ll, [ll])
    # Both take two long long arguments; declaring only the first makes
    # ctypes marshal the second as a default 32-bit int (truncating large k/n)
    # and leaves the ABI signature incomplete.
    proto("sym_ntheory_divisor_sigma", ll, [ll, ll])
    proto("sym_ntheory_n_order", ll, [ll, ll])
    for name in (
        "sym_ntheory_isprime", "sym_ntheory_is_square", "sym_ntheory_is_mersenne_prime",
        "sym_ntheory_is_perfect", "sym_ntheory_is_abundant", "sym_ntheory_is_deficient",
        "sym_ntheory_is_carmichael",
    ):
        proto(name, i, [ll])
    proto("sym_ntheory_nextprime", ll, [ll, ll])
    proto("sym_ntheory_primorial", ll, [ll, i])
    proto("sym_ntheory_factorint", ll, [ll, _ll_p, _ll_p, sz])
    for name in ("sym_ntheory_primefactors", "sym_ntheory_divisors",
                 "sym_ntheory_proper_divisors"):
        proto(name, ll, [ll, _ll_p, sz])
    proto("sym_ntheory_divisor_count", ll, [ll, ll, i])
    for name in ("sym_ntheory_multiplicity", "sym_ntheory_multiplicity_in_factorial"):
        proto(name, ll, [ll, ll])
    proto("sym_ntheory_core", ll, [ll, ll])
    proto("sym_ntheory_is_amicable", i, [ll, ll])
    for name in ("sym_ntheory_dra", "sym_ntheory_drm"):
        proto(name, ll, [ll, ll])
    proto("sym_ntheory_symmetric_residue", ll, [ll, ll])
    proto("sym_ntheory_crt", i, [_ll_p, _ll_p, sz, i, i, _ll_p, _ll_p])
    proto("sym_ntheory_solve_congruence", i, [_ll_p, _ll_p, sz, i, _ll_p, _ll_p])
    proto("sym_ntheory_primitive_root", i, [ll, _ll_p])
    proto("sym_ntheory_is_primitive_root", i, [ll, ll])
    proto("sym_ntheory_legendre_symbol", ll, [ll, ll])
    proto("sym_ntheory_jacobi_symbol", ll, [ll, ll])
    proto("sym_ntheory_quadratic_residues", ll, [ll, _ll_p, sz])
    proto("sym_ntheory_is_quad_residue", i, [ll, ll])
    proto("sym_ntheory_sqrt_mod", i, [ll, ll, _ll_p])
    proto("sym_ntheory_sqrt_mod_iter", ll, [ll, ll, _ll_p, sz])
    proto("sym_ntheory_digits", ll, [ll, ll, _ll_p, sz])
    proto("sym_ntheory_is_palindromic", i, [ll, ll])

    proto("sym_poly_from_expr", v, [v, _c_char_p_p, sz, cp])
    proto("sym_poly_from_dict", v, [_c_char_p_p, sz, _int_p, _ll_p, _ll_p, sz, cp])
    proto("sym_poly_zero", v, [_c_char_p_p, sz, cp])
    proto("sym_poly_one", v, [_c_char_p_p, sz, cp])
    proto("sym_poly_str", v, [v])
    proto("sym_poly_as_expr", v, [v])
    proto("sym_poly_domain_name", v, [v])
    for name in ("sym_poly_lc", "sym_poly_tc", "sym_poly_content",
                 "sym_poly_resultant", "sym_poly_discriminant"):
        args = [v, v] if name in ("sym_poly_resultant",) else [v]
        proto(name, v, args)
    proto("sym_poly_length", ll, [v])
    proto("sym_poly_degree", ll, [v, i])
    proto("sym_poly_total_degree", ll, [v])
    proto("sym_poly_homogeneous_order", i, [v, _ll_p])
    proto("sym_poly_eq", i, [v, v, i])
    for name in (
        "sym_poly_is_zero", "sym_poly_is_one", "sym_poly_is_monic",
        "sym_poly_is_primitive", "sym_poly_is_ground", "sym_poly_is_linear",
        "sym_poly_is_quadratic", "sym_poly_is_monomial", "sym_poly_is_homogeneous",
        "sym_poly_is_univariate", "sym_poly_is_multivariate", "sym_poly_is_sqf",
    ):
        proto(name, i, [v])
    for name in ("sym_poly_add", "sym_poly_sub", "sym_poly_mul", "sym_poly_gcd",
                 "sym_poly_lcm"):
        proto(name, v, [v, v])
    for name in ("sym_poly_neg", "sym_poly_abs", "sym_poly_sqr", "sym_poly_sqf_part"):
        proto(name, v, [v])
    proto("sym_poly_pow", v, [v, i])
    for name in ("sym_poly_add_ground", "sym_poly_sub_ground", "sym_poly_mul_ground"):
        proto(name, v, [v, v])
    proto("sym_poly_div", i, [v, v, i, ctypes.POINTER(v), ctypes.POINTER(v)])
    for name in ("sym_poly_rem", "sym_poly_quo", "sym_poly_exquo"):
        proto(name, v, [v, v, i])
    proto("sym_poly_cofactors", i, [v, v, ctypes.POINTER(v), ctypes.POINTER(v)])
    proto("sym_poly_primitive", i, [v, ctypes.POINTER(v), ctypes.POINTER(v)])
    proto("sym_poly_monic", v, [v, i])
    proto("sym_poly_diff", v, [v, i, i])
    proto("sym_poly_eval", i, [v, cp, v, i, ctypes.POINTER(v), ctypes.POINTER(v)])
    proto("sym_poly_homogenize", v, [v, cp])


def get_lib():
    global _lib
    if _lib is None:
        lib = ctypes.CDLL(_find_library())
        _configure(lib)
        _lib = lib
    return _lib


def last_error() -> SymCppError:
    lib = get_lib()
    status = int(lib.sym_last_status())
    raw = lib.sym_status_message(status)
    message = raw.decode("utf-8", "replace") if raw else "unknown error"
    return SymCppError(status, message)


def raise_last_error():
    raise last_error()


def take_string(ptr) -> str:
    lib = get_lib()
    if not ptr:
        raise_last_error()
    try:
        return ctypes.string_at(ptr).decode("utf-8")
    finally:
        lib.sym_string_free(ptr)


def expr_array(values):
    if not values:
        return None
    arr = (ctypes.c_void_p * len(values))()
    for idx, value in enumerate(values):
        arr[idx] = value
    return arr


def char_p_array(values):
    if not values:
        return None
    # ctypes stores only the raw pointer when assigning a bytes object to a
    # c_char_p array slot; the temporary bytes would otherwise be released
    # right after the assignment, leaving every slot dangling. Keep the
    # encoded bytes alive on the array wrapper until the C call returns.
    encoded = [value.encode("utf-8") for value in values]
    arr = (ctypes.c_char_p * len(encoded))(*encoded)
    arr._keepalive = encoded
    return arr


def encode(value) -> bytes:
    return value.encode("utf-8")
