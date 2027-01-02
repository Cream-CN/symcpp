"""Number-theory wrappers (sympy.ntheory slice)."""

from __future__ import annotations

import ctypes
from typing import List, Optional, Sequence, Tuple

from . import _ffi
from ._ffi import get_lib

LL = ctypes.c_longlong


def _ll_call(name: str, *args) -> int:
    lib = get_lib()
    result = int(getattr(lib, name)(*args))
    if lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return result


def _bool_call(name: str, *args) -> bool:
    lib = get_lib()
    result = int(getattr(lib, name)(*args))
    if result == -1 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return bool(result)


def prime(n: int) -> int:
    return _ll_call("sym_ntheory_prime", n)


def primepi(n: int) -> int:
    return _ll_call("sym_ntheory_primepi", n)


def nextprime(n: int, ith: int = 1) -> int:
    return _ll_call("sym_ntheory_nextprime", n, ith)


def prevprime(n: int) -> int:
    return _ll_call("sym_ntheory_prevprime", n)


def primorial(n: int, nth: bool = True) -> int:
    return _ll_call("sym_ntheory_primorial", n, int(nth))


def composite(nth: int) -> int:
    return _ll_call("sym_ntheory_composite", nth)


def compositepi(n: int) -> int:
    return _ll_call("sym_ntheory_compositepi", n)


def isprime(n: int) -> bool:
    return _bool_call("sym_ntheory_isprime", n)


def is_square(n: int) -> bool:
    return _bool_call("sym_ntheory_is_square", n)


def is_mersenne_prime(n: int) -> bool:
    return _bool_call("sym_ntheory_is_mersenne_prime", n)


def factorint(n: int) -> dict:
    lib = get_lib()
    count = int(lib.sym_ntheory_factorint(n, None, None, 0))
    if lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    if count <= 0:
        return {}
    primes = (LL * count)()
    exps = (LL * count)()
    got = int(lib.sym_ntheory_factorint(n, primes, exps, count))
    if got < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return {int(primes[i]): int(exps[i]) for i in range(got)}


def _array_call(name: str, n: int, *prefix) -> List[int]:
    lib = get_lib()
    fn = getattr(lib, name)
    count = int(fn(n, *prefix, None, 0))
    if count < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    if count == 0:
        return []
    buf = (LL * count)()
    got = int(fn(n, *prefix, buf, count))
    if got < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return [int(buf[i]) for i in range(got)]


def primefactors(n: int) -> List[int]:
    return _array_call("sym_ntheory_primefactors", n)


def divisors(n: int) -> List[int]:
    return _array_call("sym_ntheory_divisors", n)


def proper_divisors(n: int) -> List[int]:
    return _array_call("sym_ntheory_proper_divisors", n)


def divisor_count(n: int, modulus: int = 1, proper: bool = False) -> int:
    return _ll_call("sym_ntheory_divisor_count", n, modulus, int(proper))


def divisor_sigma(n: int, k: int = 1) -> int:
    return _ll_call("sym_ntheory_divisor_sigma", n, k)


def multiplicity(p: int, n: int) -> int:
    return _ll_call("sym_ntheory_multiplicity", p, n)


def multiplicity_in_factorial(p: int, n: int) -> int:
    return _ll_call("sym_ntheory_multiplicity_in_factorial", p, n)


def totient(n: int) -> int:
    return _ll_call("sym_ntheory_totient", n)


def reduced_totient(n: int) -> int:
    return _ll_call("sym_ntheory_reduced_totient", n)


def primenu(n: int) -> int:
    return _ll_call("sym_ntheory_primenu", n)


def primeomega(n: int) -> int:
    return _ll_call("sym_ntheory_primeomega", n)


def mobius(n: int) -> int:
    return _ll_call("sym_ntheory_mobius", n)


def core(n: int, t: int = 2) -> int:
    return _ll_call("sym_ntheory_core", n, t)


def is_perfect(n: int) -> bool:
    return _bool_call("sym_ntheory_is_perfect", n)


def is_abundant(n: int) -> bool:
    return _bool_call("sym_ntheory_is_abundant", n)


def is_deficient(n: int) -> bool:
    return _bool_call("sym_ntheory_is_deficient", n)


def is_amicable(m: int, n: int) -> bool:
    return _bool_call("sym_ntheory_is_amicable", m, n)


def is_carmichael(n: int) -> bool:
    return _bool_call("sym_ntheory_is_carmichael", n)


def abundance(n: int) -> int:
    return _ll_call("sym_ntheory_abundance", n)


def dra(n: int, b: int = 10) -> int:
    return _ll_call("sym_ntheory_dra", n, b)


def drm(n: int, b: int = 10) -> int:
    return _ll_call("sym_ntheory_drm", n, b)


def symmetric_residue(a: int, m: int) -> int:
    return _ll_call("sym_ntheory_symmetric_residue", a, m)


def crt(moduli: Sequence[int], residues: Sequence[int], *, symmetric: bool = False,
        check: bool = True) -> Optional[Tuple[int, int]]:
    if len(moduli) != len(residues):
        raise ValueError("moduli and residues must have the same length")
    n = len(moduli)
    lib = get_lib()
    mods = (LL * n)(*moduli) if n else None
    ress = (LL * n)(*residues) if n else None
    out_r = LL(0)
    out_m = LL(0)
    status = int(lib.sym_ntheory_crt(
        mods, ress, n, int(symmetric), int(check), ctypes.byref(out_r),
        ctypes.byref(out_m)))
    if status == -1 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    if status == 0:
        return None
    return int(out_r.value), int(out_m.value)


def solve_congruence(residues: Sequence[int], moduli: Sequence[int], *,
                     symmetric: bool = False) -> Optional[Tuple[int, int]]:
    if len(moduli) != len(residues):
        raise ValueError("residues and moduli must have the same length")
    n = len(residues)
    lib = get_lib()
    ress = (LL * n)(*residues) if n else None
    mods = (LL * n)(*moduli) if n else None
    out_r = LL(0)
    out_m = LL(0)
    status = int(lib.sym_ntheory_solve_congruence(
        ress, mods, n, int(symmetric), ctypes.byref(out_r), ctypes.byref(out_m)))
    if status == -1 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    if status == 0:
        return None
    return int(out_r.value), int(out_m.value)


def n_order(a: int, n: int) -> int:
    return _ll_call("sym_ntheory_n_order", a, n)


def primitive_root(p: int) -> Optional[int]:
    lib = get_lib()
    out = LL(0)
    status = int(lib.sym_ntheory_primitive_root(p, ctypes.byref(out)))
    if status == -1 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return int(out.value) if status == 1 else None


def is_primitive_root(a: int, p: int) -> bool:
    return _bool_call("sym_ntheory_is_primitive_root", a, p)


def legendre_symbol(a: int, p: int) -> int:
    return _ll_call("sym_ntheory_legendre_symbol", a, p)


def jacobi_symbol(m: int, n: int) -> int:
    return _ll_call("sym_ntheory_jacobi_symbol", m, n)


def quadratic_residues(p: int) -> List[int]:
    lib = get_lib()
    count = int(lib.sym_ntheory_quadratic_residues(p, None, 0))
    if count < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    if count == 0:
        return []
    buf = (LL * count)()
    got = int(lib.sym_ntheory_quadratic_residues(p, buf, count))
    if got < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return [int(buf[i]) for i in range(got)]


def is_quad_residue(a: int, p: int) -> bool:
    return _bool_call("sym_ntheory_is_quad_residue", a, p)


def sqrt_mod(a: int, p: int) -> Optional[int]:
    lib = get_lib()
    out = LL(0)
    status = int(lib.sym_ntheory_sqrt_mod(a, p, ctypes.byref(out)))
    if status == -1 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return int(out.value) if status == 1 else None


def sqrt_mod_iter(a: int, p: int) -> List[int]:
    lib = get_lib()
    count = int(lib.sym_ntheory_sqrt_mod_iter(a, p, None, 0))
    if count < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    if count == 0:
        return []
    buf = (LL * count)()
    got = int(lib.sym_ntheory_sqrt_mod_iter(a, p, buf, count))
    if got < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return [int(buf[i]) for i in range(got)]


def digits(n: int, base: int = 10) -> List[int]:
    lib = get_lib()
    count = int(lib.sym_ntheory_digits(n, base, None, 0))
    if count < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    if count == 0:
        return []
    buf = (LL * count)()
    got = int(lib.sym_ntheory_digits(n, base, buf, count))
    if got < 0 or lib.sym_last_status() != 0:
        _ffi.raise_last_error()
    return [int(buf[i]) for i in range(got)]


def is_palindromic(n: int, base: int = 10) -> bool:
    return _bool_call("sym_ntheory_is_palindromic", n, base)
