//! Safe Rust bindings for the SymC++ C ABI.
//!
//! The crate links against the shared library built by the `symcpp_c_shared`
//! CMake target. Point `SYMCPP_LIB_DIR` at the directory containing
//! `libsymcpp_c.so` / `symcpp_c.dll` (or `SYMCPP_LIBRARY` at the exact file)
//! before running `cargo`.

use std::ffi::{CStr, CString};
use std::fmt;
use std::os::raw::{c_char, c_int, c_longlong, c_uint};
use std::ptr;

#[allow(non_camel_case_types)]
type c_size_t = usize;

use std::fmt::Write as _;

const SYM_OK: c_int = 0;

#[repr(C)]
struct SymExpr {
    _private: [u8; 0],
}

#[repr(C)]
struct SymPoly {
    _private: [u8; 0],
}

#[repr(C)]
#[derive(Clone, Copy, Debug)]
struct RawExpandOptions {
    deep: c_int,
    power_base: c_int,
    power_exp: c_int,
    mul: c_int,
    log: c_int,
    multinomial: c_int,
    basic: c_int,
    func: c_int,
    force: c_int,
    factor: c_int,
    exact: c_int,
    frac: c_int,
    numer: c_int,
    denom: c_int,
    has_modulus: c_int,
    modulus: c_longlong,
}

extern "C" {
    fn sym_last_status() -> c_int;
    fn sym_status_message(status: c_int) -> *const c_char;
    fn sym_expr_free(expr: *mut SymExpr);
    fn sym_string_free(s: *mut c_char);
    fn sym_poly_free(poly: *mut SymPoly);
    fn sym_expr_array_free(items: *mut *mut SymExpr, count: c_size_t);
    fn sym_ints_free(values: *mut c_int);

    fn sym_symbol(name: *const c_char) -> *mut SymExpr;
    fn sym_integer(value: c_longlong) -> *mut SymExpr;
    fn sym_rational(p: c_longlong, q: c_longlong) -> *mut SymExpr;
    fn sym_imaginary_unit() -> *mut SymExpr;
    fn sym_exp1() -> *mut SymExpr;
    fn sym_pi() -> *mut SymExpr;
    fn sym_zoo() -> *mut SymExpr;
    fn sym_exp(arg: *const SymExpr) -> *mut SymExpr;
    fn sym_log(arg: *const SymExpr) -> *mut SymExpr;
    fn sym_factorial(n: *const SymExpr) -> *mut SymExpr;
    fn sym_subfactorial(arg: *const SymExpr) -> *mut SymExpr;
    fn sym_factorial2(arg: *const SymExpr) -> *mut SymExpr;
    fn sym_rising_factorial(x: *const SymExpr, k: *const SymExpr) -> *mut SymExpr;
    fn sym_falling_factorial(x: *const SymExpr, k: *const SymExpr) -> *mut SymExpr;
    fn sym_binomial(n: *const SymExpr, k: *const SymExpr) -> *mut SymExpr;
    fn sym_add(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_mul(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_pow(base: *const SymExpr, exp: *const SymExpr) -> *mut SymExpr;
    fn sym_evalf(expr: *const SymExpr, n: c_int) -> *mut SymExpr;
    fn sym_expand(expr: *const SymExpr) -> *mut SymExpr;
    fn sym_expand_with_options(
        expr: *const SymExpr,
        options: *const RawExpandOptions,
    ) -> *mut SymExpr;
    fn sym_expand_mul(expr: *const SymExpr, deep: c_int) -> *mut SymExpr;
    fn sym_expand_multinomial(expr: *const SymExpr, deep: c_int) -> *mut SymExpr;
    fn sym_expand_log(
        expr: *const SymExpr,
        deep: c_int,
        force: c_int,
        factor: c_int,
    ) -> *mut SymExpr;
    fn sym_expand_power_base(
        expr: *const SymExpr,
        deep: c_int,
        force: c_int,
    ) -> *mut SymExpr;
    fn sym_expand_power_exp(expr: *const SymExpr, deep: c_int) -> *mut SymExpr;
    fn sym_expand_func(expr: *const SymExpr, deep: c_int) -> *mut SymExpr;
    fn sym_sympify(text: *const c_char) -> *mut SymExpr;
    fn sym_parse_expr(text: *const c_char) -> *mut SymExpr;
    fn sym_parse_expr_ex(text: *const c_char, flags: c_uint) -> *mut SymExpr;
    fn sym_str(expr: *const SymExpr) -> *mut c_char;
    fn sym_srepr(expr: *const SymExpr) -> *mut c_char;
    fn sym_latex(expr: *const SymExpr) -> *mut c_char;
    fn sym_assumption(expr: *const SymExpr, fact: *const c_char) -> c_int;

    fn sym_boolean_true() -> *mut SymExpr;
    fn sym_boolean_false() -> *mut SymExpr;
    fn sym_as_boolean(expr: *const SymExpr) -> *mut SymExpr;
    fn sym_not(expr: *const SymExpr) -> *mut SymExpr;
    fn sym_and(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_or(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_xor(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_nand(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_nor(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_xnor(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_exclusive(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_implies(a: *const SymExpr, b: *const SymExpr) -> *mut SymExpr;
    fn sym_equivalent(args: *const *const SymExpr, nargs: c_size_t) -> *mut SymExpr;
    fn sym_ite(
        condition: *const SymExpr,
        true_branch: *const SymExpr,
        false_branch: *const SymExpr,
    ) -> *mut SymExpr;
    fn sym_is_literal(expr: *const SymExpr) -> c_int;
    fn sym_is_nnf(expr: *const SymExpr, simplify: c_int) -> c_int;
    fn sym_is_cnf(expr: *const SymExpr) -> c_int;
    fn sym_is_dnf(expr: *const SymExpr) -> c_int;
    fn sym_is_anf(expr: *const SymExpr) -> c_int;
    fn sym_to_nnf(expr: *const SymExpr, simplify: c_int, form: *const c_char) -> *mut SymExpr;
    fn sym_to_cnf(expr: *const SymExpr, simplify: c_int, force: c_int) -> *mut SymExpr;
    fn sym_to_dnf(expr: *const SymExpr, simplify: c_int, force: c_int) -> *mut SymExpr;
    fn sym_to_anf(expr: *const SymExpr, deep: c_int) -> *mut SymExpr;
    fn sym_eliminate_implications(expr: *const SymExpr, form: *const c_char) -> *mut SymExpr;
    fn sym_simplify_logic(
        expr: *const SymExpr,
        form: *const c_char,
        deep: c_int,
        force: c_int,
        dontcare_or_null: *const SymExpr,
    ) -> *mut SymExpr;
    fn sym_gateinputcount(expr: *const SymExpr) -> c_longlong;

    fn sym_ntheory_prime(n: c_longlong) -> c_longlong;
    fn sym_ntheory_nextprime(n: c_longlong, ith: c_longlong) -> c_longlong;
    fn sym_ntheory_prevprime(n: c_longlong) -> c_longlong;
    fn sym_ntheory_primorial(n: c_longlong, nth: c_int) -> c_longlong;
    fn sym_ntheory_isprime(n: c_longlong) -> c_int;
    fn sym_ntheory_factorint(
        n: c_longlong,
        out_primes: *mut c_longlong,
        out_exponents: *mut c_longlong,
        capacity: c_size_t,
    ) -> c_longlong;
    fn sym_ntheory_divisors(
        n: c_longlong,
        out: *mut c_longlong,
        capacity: c_size_t,
    ) -> c_longlong;
    fn sym_ntheory_totient(n: c_longlong) -> c_longlong;
    fn sym_ntheory_mobius(n: c_longlong) -> c_longlong;
    fn sym_ntheory_symmetric_residue(a: c_longlong, m: c_longlong) -> c_longlong;
    fn sym_ntheory_crt(
        moduli: *const c_longlong,
        residues: *const c_longlong,
        n: c_size_t,
        symmetric: c_int,
        check: c_int,
        out_residue: *mut c_longlong,
        out_modulus: *mut c_longlong,
    ) -> c_int;
    fn sym_ntheory_legendre_symbol(a: c_longlong, p: c_longlong) -> c_longlong;
    fn sym_ntheory_jacobi_symbol(m: c_longlong, n: c_longlong) -> c_longlong;
}

/// Error reported by the C ABI (status code plus status message).
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SymError {
    pub status: i32,
    pub message: String,
}

impl SymError {
    fn new(status: i32, message: impl Into<String>) -> Self {
        Self {
            status,
            message: message.into(),
        }
    }
}

impl fmt::Display for SymError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "SymC++ error {}: {}", self.status, self.message)
    }
}

impl std::error::Error for SymError {}

fn status_message_raw(status: c_int) -> String {
    unsafe {
        let raw = sym_status_message(status);
        if raw.is_null() {
            "unknown error".to_string()
        } else {
            CStr::from_ptr(raw).to_string_lossy().into_owned()
        }
    }
}

fn last_error() -> SymError {
    let status = unsafe { sym_last_status() };
    SymError::new(status, status_message_raw(status))
}

fn invalid_argument(detail: &str) -> SymError {
    SymError::new(1, format!("invalid argument: {detail}"))
}

fn to_cstring(text: &str) -> Result<CString, SymError> {
    CString::new(text).map_err(|_| invalid_argument("string contains NUL"))
}

fn take_expr(ptr: *mut SymExpr) -> Result<Expr, SymError> {
    if ptr.is_null() {
        Err(last_error())
    } else {
        Ok(Expr { ptr })
    }
}

fn take_string(ptr: *mut c_char) -> Result<String, SymError> {
    if ptr.is_null() {
        return Err(last_error());
    }
    let text = unsafe { CStr::from_ptr(ptr).to_string_lossy().into_owned() };
    unsafe { sym_string_free(ptr) };
    Ok(text)
}

/// Immutable symbolic expression owning a `sym_expr_t` handle.
pub struct Expr {
    ptr: *mut SymExpr,
}

impl Expr {
    fn raw(&self) -> *const SymExpr {
        self.ptr as *const SymExpr
    }

    pub fn symbol(name: &str) -> Result<Self, SymError> {
        let c = to_cstring(name)?;
        take_expr(unsafe { sym_symbol(c.as_ptr()) })
    }

    pub fn integer(value: i64) -> Result<Self, SymError> {
        take_expr(unsafe { sym_integer(value as c_longlong) })
    }

    pub fn rational(numerator: i64, denominator: i64) -> Result<Self, SymError> {
        take_expr(unsafe { sym_rational(numerator as c_longlong, denominator as c_longlong) })
    }

    pub fn imaginary_unit() -> Result<Self, SymError> {
        take_expr(unsafe { sym_imaginary_unit() })
    }

    pub fn exp1() -> Result<Self, SymError> {
        take_expr(unsafe { sym_exp1() })
    }

    pub fn pi() -> Result<Self, SymError> {
        take_expr(unsafe { sym_pi() })
    }

    pub fn zoo() -> Result<Self, SymError> {
        take_expr(unsafe { sym_zoo() })
    }

    fn unary_ptr(&self, f: unsafe extern "C" fn(*const SymExpr) -> *mut SymExpr) -> Result<Self, SymError> {
        take_expr(unsafe { f(self.raw()) })
    }

    fn binary_ptr(
        &self,
        other: &Expr,
        f: unsafe extern "C" fn(*const SymExpr, *const SymExpr) -> *mut SymExpr,
    ) -> Result<Self, SymError> {
        take_expr(unsafe { f(self.raw(), other.raw()) })
    }

    pub fn exp(&self) -> Result<Self, SymError> {
        self.unary_ptr(sym_exp)
    }

    pub fn log(&self) -> Result<Self, SymError> {
        self.unary_ptr(sym_log)
    }

    pub fn factorial(&self) -> Result<Self, SymError> {
        self.unary_ptr(sym_factorial)
    }

    pub fn subfactorial(&self) -> Result<Self, SymError> {
        self.unary_ptr(sym_subfactorial)
    }

    pub fn factorial2(&self) -> Result<Self, SymError> {
        self.unary_ptr(sym_factorial2)
    }

    pub fn rising_factorial(&self, k: &Expr) -> Result<Self, SymError> {
        self.binary_ptr(k, sym_rising_factorial)
    }

    pub fn falling_factorial(&self, k: &Expr) -> Result<Self, SymError> {
        self.binary_ptr(k, sym_falling_factorial)
    }

    pub fn binomial(&self, k: &Expr) -> Result<Self, SymError> {
        self.binary_ptr(k, sym_binomial)
    }

    pub fn add_all(args: &[&Expr]) -> Result<Self, SymError> {
        Self::nary(args, sym_add)
    }

    pub fn mul_all(args: &[&Expr]) -> Result<Self, SymError> {
        Self::nary(args, sym_mul)
    }

    fn nary(
        args: &[&Expr],
        f: unsafe extern "C" fn(*const *const SymExpr, c_size_t) -> *mut SymExpr,
    ) -> Result<Self, SymError> {
        let ptrs: Vec<*const SymExpr> = args.iter().map(|e| e.raw()).collect();
        let data = if ptrs.is_empty() { ptr::null() } else { ptrs.as_ptr() };
        take_expr(unsafe { f(data, ptrs.len() as c_size_t) })
    }

    pub fn add(&self, other: &Expr) -> Result<Self, SymError> {
        Self::add_all(&[self, other])
    }

    pub fn sub(&self, other: &Expr) -> Result<Self, SymError> {
        let neg_one = Expr::integer(-1)?;
        let neg = other.mul(&neg_one)?;
        self.add(&neg)
    }

    pub fn mul(&self, other: &Expr) -> Result<Self, SymError> {
        Self::mul_all(&[self, other])
    }

    pub fn div(&self, other: &Expr) -> Result<Self, SymError> {
        let neg_one = Expr::integer(-1)?;
        let inv = other.pow(&neg_one)?;
        self.mul(&inv)
    }

    pub fn neg(&self) -> Result<Self, SymError> {
        let neg_one = Expr::integer(-1)?;
        self.mul(&neg_one)
    }

    pub fn pow(&self, exponent: &Expr) -> Result<Self, SymError> {
        self.binary_ptr(exponent, sym_pow)
    }

    pub fn evalf(&self, digits: i32) -> Result<Self, SymError> {
        if digits < 1 {
            return Err(invalid_argument("evalf digits must be >= 1"));
        }
        take_expr(unsafe { sym_evalf(self.raw(), digits as c_int) })
    }

    pub fn expand(&self) -> Result<Self, SymError> {
        take_expr(unsafe { sym_expand(self.raw()) })
    }

    pub fn expand_with(&self, options: &ExpandOptions) -> Result<Self, SymError> {
        let raw = options.to_raw();
        take_expr(unsafe { sym_expand_with_options(self.raw(), &raw) })
    }

    pub fn expand_mul(&self, deep: bool) -> Result<Self, SymError> {
        take_expr(unsafe { sym_expand_mul(self.raw(), deep as c_int) })
    }

    pub fn expand_multinomial(&self, deep: bool) -> Result<Self, SymError> {
        take_expr(unsafe { sym_expand_multinomial(self.raw(), deep as c_int) })
    }

    pub fn expand_log(&self, deep: bool, force: bool, factor: bool) -> Result<Self, SymError> {
        take_expr(unsafe {
            sym_expand_log(self.raw(), deep as c_int, force as c_int, factor as c_int)
        })
    }

    pub fn expand_power_base(&self, deep: bool, force: bool) -> Result<Self, SymError> {
        take_expr(unsafe {
            sym_expand_power_base(self.raw(), deep as c_int, force as c_int)
        })
    }

    pub fn expand_power_exp(&self, deep: bool) -> Result<Self, SymError> {
        take_expr(unsafe { sym_expand_power_exp(self.raw(), deep as c_int) })
    }

    pub fn expand_func(&self, deep: bool) -> Result<Self, SymError> {
        take_expr(unsafe { sym_expand_func(self.raw(), deep as c_int) })
    }

    pub fn sympify(text: &str) -> Result<Self, SymError> {
        let c = to_cstring(text)?;
        take_expr(unsafe { sym_sympify(c.as_ptr()) })
    }

    pub fn parse_expr(text: &str) -> Result<Self, SymError> {
        let c = to_cstring(text)?;
        take_expr(unsafe { sym_parse_expr(c.as_ptr()) })
    }

    pub fn parse_expr_ex(text: &str, flags: u32) -> Result<Self, SymError> {
        let c = to_cstring(text)?;
        take_expr(unsafe { sym_parse_expr_ex(c.as_ptr(), flags as c_uint) })
    }

    pub fn to_str(&self) -> Result<String, SymError> {
        take_string(unsafe { sym_str(self.raw()) })
    }

    pub fn srepr(&self) -> Result<String, SymError> {
        take_string(unsafe { sym_srepr(self.raw()) })
    }

    pub fn latex(&self) -> Result<String, SymError> {
        take_string(unsafe { sym_latex(self.raw()) })
    }

    /// Returns `Ok(Some(true/false))`, `Ok(None)` for an unknown fact, or an error.
    pub fn assumption(&self, fact: &str) -> Result<Option<bool>, SymError> {
        let c = to_cstring(fact)?;
        let value = unsafe { sym_assumption(self.raw(), c.as_ptr()) };
        if unsafe { sym_last_status() } != SYM_OK {
            return Err(last_error());
        }
        match value {
            1 => Ok(Some(true)),
            0 => Ok(Some(false)),
            _ => Ok(None),
        }
    }
}

impl Drop for Expr {
    fn drop(&mut self) {
        if !self.ptr.is_null() {
            unsafe { sym_expr_free(self.ptr) };
            self.ptr = ptr::null_mut();
        }
    }
}

impl fmt::Display for Expr {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self.to_str() {
            Ok(text) => f.write_str(&text),
            Err(_) => Err(fmt::Error),
        }
    }
}

impl fmt::Debug for Expr {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self.srepr() {
            Ok(text) => write!(f, "Expr({text})"),
            Err(_) => write!(f, "Expr(<error>)"),
        }
    }
}

/// Expand options matching `sym_expand_options_t`; defaults match SymPy.
#[derive(Debug, Clone)]
pub struct ExpandOptions {
    pub deep: bool,
    pub power_base: bool,
    pub power_exp: bool,
    pub mul: bool,
    pub log: bool,
    pub multinomial: bool,
    pub basic: bool,
    pub func: bool,
    pub force: bool,
    pub factor: bool,
    pub exact: bool,
    pub frac: bool,
    pub numer: bool,
    pub denom: bool,
    pub modulus: Option<i64>,
}

impl Default for ExpandOptions {
    fn default() -> Self {
        Self {
            deep: true,
            power_base: true,
            power_exp: true,
            mul: true,
            log: true,
            multinomial: true,
            basic: true,
            func: false,
            force: false,
            factor: false,
            exact: false,
            frac: false,
            numer: false,
            denom: false,
            modulus: None,
        }
    }
}

impl ExpandOptions {
    fn to_raw(&self) -> RawExpandOptions {
        let bit = |v: bool| v as c_int;
        RawExpandOptions {
            deep: bit(self.deep),
            power_base: bit(self.power_base),
            power_exp: bit(self.power_exp),
            mul: bit(self.mul),
            log: bit(self.log),
            multinomial: bit(self.multinomial),
            basic: bit(self.basic),
            func: bit(self.func),
            force: bit(self.force),
            factor: bit(self.factor),
            exact: bit(self.exact),
            frac: bit(self.frac),
            numer: bit(self.numer),
            denom: bit(self.denom),
            has_modulus: self.modulus.is_some() as c_int,
            modulus: self.modulus.unwrap_or(0) as c_longlong,
        }
    }
}

pub const PARSE_IMPLICIT: u32 = 1;
pub const PARSE_CONVERT_XOR: u32 = 2;
pub const PARSE_RATIONAL: u32 = 4;

/// Propositional logic wrappers (`sympy.logic.boolalg` slice).
pub mod logic {
    use super::*;

    pub fn boolean_true() -> Result<Expr, SymError> {
        take_expr(unsafe { sym_boolean_true() })
    }

    pub fn boolean_false() -> Result<Expr, SymError> {
        take_expr(unsafe { sym_boolean_false() })
    }

    pub fn as_boolean(expr: &Expr) -> Result<Expr, SymError> {
        take_expr(unsafe { sym_as_boolean(expr.raw()) })
    }

    pub fn not(expr: &Expr) -> Result<Expr, SymError> {
        take_expr(unsafe { sym_not(expr.raw()) })
    }

    pub fn and(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_and)
    }

    pub fn or(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_or)
    }

    pub fn xor(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_xor)
    }

    pub fn nand(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_nand)
    }

    pub fn nor(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_nor)
    }

    pub fn xnor(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_xnor)
    }

    pub fn exclusive(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_exclusive)
    }

    pub fn implies(a: &Expr, b: &Expr) -> Result<Expr, SymError> {
        take_expr(unsafe { sym_implies(a.raw(), b.raw()) })
    }

    pub fn equivalent(args: &[&Expr]) -> Result<Expr, SymError> {
        Expr::nary(args, sym_equivalent)
    }

    pub fn ite(condition: &Expr, true_branch: &Expr, false_branch: &Expr) -> Result<Expr, SymError> {
        take_expr(unsafe { sym_ite(condition.raw(), true_branch.raw(), false_branch.raw()) })
    }

    fn predicate(value: c_int) -> Result<bool, SymError> {
        if value == -1 || unsafe { sym_last_status() } != SYM_OK {
            Err(last_error())
        } else {
            Ok(value != 0)
        }
    }

    pub fn is_literal(expr: &Expr) -> Result<bool, SymError> {
        predicate(unsafe { sym_is_literal(expr.raw()) })
    }

    pub fn is_nnf(expr: &Expr, simplify: bool) -> Result<bool, SymError> {
        predicate(unsafe { sym_is_nnf(expr.raw(), simplify as c_int) })
    }

    pub fn is_cnf(expr: &Expr) -> Result<bool, SymError> {
        predicate(unsafe { sym_is_cnf(expr.raw()) })
    }

    pub fn is_dnf(expr: &Expr) -> Result<bool, SymError> {
        predicate(unsafe { sym_is_dnf(expr.raw()) })
    }

    pub fn is_anf(expr: &Expr) -> Result<bool, SymError> {
        predicate(unsafe { sym_is_anf(expr.raw()) })
    }

    fn optional_form(form: Option<&str>) -> Result<Option<CString>, SymError> {
        form.map(to_cstring).transpose()
    }

    pub fn to_nnf(expr: &Expr, simplify: bool, form: Option<&str>) -> Result<Expr, SymError> {
        let c = optional_form(form)?;
        let p = c.as_ref().map_or(ptr::null(), |s| s.as_ptr());
        take_expr(unsafe { sym_to_nnf(expr.raw(), simplify as c_int, p) })
    }

    pub fn to_cnf(expr: &Expr, simplify: bool, force: bool) -> Result<Expr, SymError> {
        take_expr(unsafe {
            sym_to_cnf(expr.raw(), simplify as c_int, force as c_int)
        })
    }

    pub fn to_dnf(expr: &Expr, simplify: bool, force: bool) -> Result<Expr, SymError> {
        take_expr(unsafe {
            sym_to_dnf(expr.raw(), simplify as c_int, force as c_int)
        })
    }

    pub fn to_anf(expr: &Expr, deep: bool) -> Result<Expr, SymError> {
        take_expr(unsafe { sym_to_anf(expr.raw(), deep as c_int) })
    }

    pub fn eliminate_implications(expr: &Expr, form: Option<&str>) -> Result<Expr, SymError> {
        let c = optional_form(form)?;
        let p = c.as_ref().map_or(ptr::null(), |s| s.as_ptr());
        take_expr(unsafe { sym_eliminate_implications(expr.raw(), p) })
    }

    pub fn simplify_logic(
        expr: &Expr,
        form: Option<&str>,
        deep: bool,
        force: bool,
    ) -> Result<Expr, SymError> {
        let c = optional_form(form)?;
        let p = c.as_ref().map_or(ptr::null(), |s| s.as_ptr());
        take_expr(unsafe {
            sym_simplify_logic(expr.raw(), p, deep as c_int, force as c_int, ptr::null())
        })
    }

    pub fn gateinputcount(expr: &Expr) -> Result<i64, SymError> {
        let value = unsafe { sym_gateinputcount(expr.raw()) };
        if value < 0 || unsafe { sym_last_status() } != SYM_OK {
            Err(last_error())
        } else {
            Ok(value as i64)
        }
    }
}

/// Number-theory wrappers (`sympy.ntheory` slice).
pub mod ntheory {
    use super::*;

    fn number(value: c_longlong) -> Result<i64, SymError> {
        if unsafe { sym_last_status() } != SYM_OK {
            Err(last_error())
        } else {
            Ok(value as i64)
        }
    }

    pub fn prime(n: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_prime(n as c_longlong) })
    }

    pub fn nextprime(n: i64, ith: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_nextprime(n as c_longlong, ith as c_longlong) })
    }

    pub fn prevprime(n: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_prevprime(n as c_longlong) })
    }

    pub fn primorial(n: i64, nth: bool) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_primorial(n as c_longlong, nth as c_int) })
    }

    pub fn isprime(n: i64) -> Result<bool, SymError> {
        let value = unsafe { sym_ntheory_isprime(n as c_longlong) };
        if value == -1 || unsafe { sym_last_status() } != SYM_OK {
            Err(last_error())
        } else {
            Ok(value != 0)
        }
    }

    pub fn factorint(n: i64) -> Result<Vec<(i64, i64)>, SymError> {
        let count = unsafe { sym_ntheory_factorint(n as c_longlong, ptr::null_mut(), ptr::null_mut(), 0) };
        if count < 0 || unsafe { sym_last_status() } != SYM_OK {
            return Err(last_error());
        }
        if count == 0 {
            return Ok(Vec::new());
        }
        let len = count as usize;
        let mut primes = vec![0 as c_longlong; len];
        let mut exps = vec![0 as c_longlong; len];
        let got = unsafe {
            sym_ntheory_factorint(
                n as c_longlong,
                primes.as_mut_ptr(),
                exps.as_mut_ptr(),
                len as c_size_t,
            )
        };
        if got < 0 || unsafe { sym_last_status() } != SYM_OK {
            return Err(last_error());
        }
        Ok((0..got as usize)
            .map(|i| (primes[i] as i64, exps[i] as i64))
            .collect())
    }

    pub fn divisors(n: i64) -> Result<Vec<i64>, SymError> {
        let count = unsafe { sym_ntheory_divisors(n as c_longlong, ptr::null_mut(), 0) };
        if count < 0 || unsafe { sym_last_status() } != SYM_OK {
            return Err(last_error());
        }
        if count == 0 {
            return Ok(Vec::new());
        }
        let mut buf = vec![0 as c_longlong; count as usize];
        let got = unsafe {
            sym_ntheory_divisors(n as c_longlong, buf.as_mut_ptr(), count as c_size_t)
        };
        if got < 0 || unsafe { sym_last_status() } != SYM_OK {
            return Err(last_error());
        }
        Ok(buf[..got as usize].iter().map(|v| *v as i64).collect())
    }

    pub fn totient(n: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_totient(n as c_longlong) })
    }

    pub fn mobius(n: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_mobius(n as c_longlong) })
    }

    pub fn symmetric_residue(a: i64, m: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_symmetric_residue(a as c_longlong, m as c_longlong) })
    }

    pub fn crt(
        moduli: &[i64],
        residues: &[i64],
        symmetric: bool,
        check: bool,
    ) -> Result<Option<(i64, i64)>, SymError> {
        if moduli.len() != residues.len() {
            return Err(invalid_argument("moduli and residues must have the same length"));
        }
        let n = moduli.len();
        let mods: Vec<c_longlong> = moduli.iter().map(|v| *v as c_longlong).collect();
        let ress: Vec<c_longlong> = residues.iter().map(|v| *v as c_longlong).collect();
        let mut out_r: c_longlong = 0;
        let mut out_m: c_longlong = 0;
        let status = unsafe {
            sym_ntheory_crt(
                mods.as_ptr(),
                ress.as_ptr(),
                n as c_size_t,
                symmetric as c_int,
                check as c_int,
                &mut out_r,
                &mut out_m,
            )
        };
        if status == -1 || unsafe { sym_last_status() } != SYM_OK {
            return Err(last_error());
        }
        if status == 0 {
            Ok(None)
        } else {
            Ok(Some((out_r as i64, out_m as i64)))
        }
    }

    pub fn legendre_symbol(a: i64, p: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_legendre_symbol(a as c_longlong, p as c_longlong) })
    }

    pub fn jacobi_symbol(m: i64, n: i64) -> Result<i64, SymError> {
        number(unsafe { sym_ntheory_jacobi_symbol(m as c_longlong, n as c_longlong) })
    }
}

/// Return the C ABI status message for a status code.
pub fn status_message(status: i32) -> String {
    status_message_raw(status as c_int)
}

#[allow(dead_code)]
fn _keep_array_free_referenced() {
    let _ = sym_expr_array_free as unsafe extern "C" fn(*mut *mut SymExpr, c_size_t);
    let _ = sym_ints_free as unsafe extern "C" fn(*mut c_int);
    let _ = sym_poly_free as unsafe extern "C" fn(*mut SymPoly);
    let mut s = String::new();
    let _ = write!(&mut s, "{}", symcpp_version());
}

fn symcpp_version() -> &'static str {
    env!("CARGO_PKG_VERSION")
}
