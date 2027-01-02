// Package symcpp provides cgo bindings for the SymC++ C ABI.
package symcpp

/*
#cgo CFLAGS: -I${SRCDIR}/../../include
#cgo LDFLAGS: -L${SRCDIR}/../../build -Wl,-rpath,${SRCDIR}/../../build -lsymcpp_c
#include <stdlib.h>
#include "symcpp/symcpp.h"

static sym_expr_t* go_sym_add(sym_expr_t** xs, size_t n) {
    return sym_add((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_mul(sym_expr_t** xs, size_t n) {
    return sym_mul((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_and(sym_expr_t** xs, size_t n) {
    return sym_and((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_or(sym_expr_t** xs, size_t n) {
    return sym_or((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_xor(sym_expr_t** xs, size_t n) {
    return sym_xor((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_nand(sym_expr_t** xs, size_t n) {
    return sym_nand((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_nor(sym_expr_t** xs, size_t n) {
    return sym_nor((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_xnor(sym_expr_t** xs, size_t n) {
    return sym_xnor((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_exclusive(sym_expr_t** xs, size_t n) {
    return sym_exclusive((const sym_expr_t* const*)xs, n);
}
static sym_expr_t* go_sym_equivalent(sym_expr_t** xs, size_t n) {
    return sym_equivalent((const sym_expr_t* const*)xs, n);
}
*/
import "C"

import (
	"errors"
	"fmt"
	"runtime"
	"unsafe"
)

// Status mirrors sym_status_t.
type Status int

const (
	StatusOK              Status = 0
	StatusInvalidArgument Status = 1
	StatusDomain          Status = 2
	StatusOutOfMemory     Status = 3
	StatusNotImplemented  Status = 4
	StatusInternal        Status = 5
)

// Error is a failure reported by the SymC++ C ABI.
type Error struct {
	Status  Status
	Message string
}

func (e *Error) Error() string {
	return fmt.Sprintf("SymC++ error %d: %s", int(e.Status), e.Message)
}

func lastError() error {
	st := Status(C.sym_last_status())
	msg := C.GoString(C.sym_status_message(C.sym_status_t(st)))
	return &Error{Status: st, Message: msg}
}

func statusOK() bool {
	return C.sym_last_status() == C.SYM_OK
}

func takeString(p *C.char) (string, error) {
	if p == nil {
		return "", lastError()
	}
	defer C.sym_string_free(p)
	return C.GoString(p), nil
}

func wrapExpr(p *C.sym_expr_t) (*Expr, error) {
	if p == nil {
		return nil, lastError()
	}
	e := &Expr{ptr: p}
	runtime.SetFinalizer(e, func(e *Expr) { e.Close() })
	return e, nil
}

// Expr owns an immutable sym_expr_t handle.
type Expr struct {
	ptr *C.sym_expr_t
}

// Close releases the underlying expression handle. It is safe to call twice.
func (e *Expr) Close() {
	if e != nil && e.ptr != nil {
		C.sym_expr_free(e.ptr)
		e.ptr = nil
		runtime.SetFinalizer(e, nil)
	}
}

func (e *Expr) raw() (*C.sym_expr_t, error) {
	if e == nil || e.ptr == nil {
		return nil, &Error{Status: StatusInvalidArgument, Message: "expression is closed"}
	}
	return e.ptr, nil
}

func (e *Expr) Str() (string, error) {
	p, err := e.raw()
	if err != nil {
		return "", err
	}
	s, err := takeString(C.sym_str(p))
	runtime.KeepAlive(e)
	return s, err
}

func (e *Expr) SRepr() (string, error) {
	p, err := e.raw()
	if err != nil {
		return "", err
	}
	s, err := takeString(C.sym_srepr(p))
	runtime.KeepAlive(e)
	return s, err
}

func (e *Expr) Latex() (string, error) {
	p, err := e.raw()
	if err != nil {
		return "", err
	}
	s, err := takeString(C.sym_latex(p))
	runtime.KeepAlive(e)
	return s, err
}

// String implements fmt.Stringer; failures render as "<error>".
func (e *Expr) String() string {
	s, err := e.Str()
	if err != nil {
		return "<error>"
	}
	return s
}

func Symbol(name string) (*Expr, error) {
	cname := C.CString(name)
	defer C.free(unsafe.Pointer(cname))
	return wrapExpr(C.sym_symbol(cname))
}

func Integer(value int64) (*Expr, error) {
	return wrapExpr(C.sym_integer(C.longlong(value)))
}

func Rational(p, q int64) (*Expr, error) {
	return wrapExpr(C.sym_rational(C.longlong(p), C.longlong(q)))
}

func ImaginaryUnit() (*Expr, error) { return wrapExpr(C.sym_imaginary_unit()) }
func Exp1() (*Expr, error)          { return wrapExpr(C.sym_exp1()) }
func Pi() (*Expr, error)            { return wrapExpr(C.sym_pi()) }
func Zoo() (*Expr, error)           { return wrapExpr(C.sym_zoo()) }

func (e *Expr) binary(other *Expr, fn func(a, b *C.sym_expr_t) *C.sym_expr_t) (*Expr, error) {
	a, err := e.raw()
	if err != nil {
		return nil, err
	}
	b, err := other.raw()
	if err != nil {
		return nil, err
	}
	r := fn(a, b)
	runtime.KeepAlive(e)
	runtime.KeepAlive(other)
	return wrapExpr(r)
}

func (e *Expr) Exp() (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	defer runtime.KeepAlive(e)
	return wrapExpr(C.sym_exp(p))
}

func (e *Expr) Log() (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	defer runtime.KeepAlive(e)
	return wrapExpr(C.sym_log(p))
}

func (e *Expr) Factorial() (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	defer runtime.KeepAlive(e)
	return wrapExpr(C.sym_factorial(p))
}

func (e *Expr) Subfactorial() (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	defer runtime.KeepAlive(e)
	return wrapExpr(C.sym_subfactorial(p))
}

func (e *Expr) Factorial2() (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	defer runtime.KeepAlive(e)
	return wrapExpr(C.sym_factorial2(p))
}

func (e *Expr) RisingFactorial(k *Expr) (*Expr, error) {
	return e.binary(k, func(a, b *C.sym_expr_t) *C.sym_expr_t { return C.sym_rising_factorial(a, b) })
}

func (e *Expr) FallingFactorial(k *Expr) (*Expr, error) {
	return e.binary(k, func(a, b *C.sym_expr_t) *C.sym_expr_t { return C.sym_falling_factorial(a, b) })
}

func (e *Expr) Binomial(k *Expr) (*Expr, error) {
	return e.binary(k, func(a, b *C.sym_expr_t) *C.sym_expr_t { return C.sym_binomial(a, b) })
}

func (e *Expr) Pow(other *Expr) (*Expr, error) {
	return e.binary(other, func(a, b *C.sym_expr_t) *C.sym_expr_t { return C.sym_pow(a, b) })
}

func exprPtrs(exprs []*Expr) ([]*C.sym_expr_t, error) {
	ptrs := make([]*C.sym_expr_t, len(exprs))
	for i, e := range exprs {
		p, err := e.raw()
		if err != nil {
			return nil, err
		}
		ptrs[i] = p
	}
	return ptrs, nil
}

func nary(exprs []*Expr, fn func(**C.sym_expr_t, C.size_t) *C.sym_expr_t) (*Expr, error) {
	ptrs, err := exprPtrs(exprs)
	if err != nil {
		return nil, err
	}
	var data **C.sym_expr_t
	if len(ptrs) > 0 {
		data = &ptrs[0]
	}
	p := fn(data, C.size_t(len(ptrs)))
	runtime.KeepAlive(exprs)
	return wrapExpr(p)
}

func Add(exprs ...*Expr) (*Expr, error) {
	return nary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t {
		return C.go_sym_add(p, n)
	})
}

func Mul(exprs ...*Expr) (*Expr, error) {
	return nary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t {
		return C.go_sym_mul(p, n)
	})
}

func (e *Expr) Add(other *Expr) (*Expr, error) { return Add(e, other) }
func (e *Expr) Mul(other *Expr) (*Expr, error) { return Mul(e, other) }

func (e *Expr) Sub(other *Expr) (*Expr, error) {
	negOne, err := Integer(-1)
	if err != nil {
		return nil, err
	}
	defer negOne.Close()
	neg, err := other.Mul(negOne)
	if err != nil {
		return nil, err
	}
	defer neg.Close()
	return e.Add(neg)
}

func (e *Expr) Div(other *Expr) (*Expr, error) {
	negOne, err := Integer(-1)
	if err != nil {
		return nil, err
	}
	defer negOne.Close()
	inv, err := other.Pow(negOne)
	if err != nil {
		return nil, err
	}
	defer inv.Close()
	return e.Mul(inv)
}

func (e *Expr) Neg() (*Expr, error) {
	negOne, err := Integer(-1)
	if err != nil {
		return nil, err
	}
	defer negOne.Close()
	return e.Mul(negOne)
}

func (e *Expr) Evalf(n int) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_evalf(p, C.int(n))
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func (e *Expr) Expand() (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_expand(p)
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func (e *Expr) ExpandMul(deep bool) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_expand_mul(p, boolInt(deep))
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func (e *Expr) ExpandPowerExp(deep bool) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_expand_power_exp(p, boolInt(deep))
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func (e *Expr) ExpandFunc(deep bool) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_expand_func(p, boolInt(deep))
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func boolInt(v bool) C.int {
	if v {
		return 1
	}
	return 0
}

// ExpandOptions mirrors sym_expand_options_t.
type ExpandOptions struct {
	Deep, PowerBase, PowerExp, Mul, Log, Multinomial, Basic bool
	Func, Force, Factor, Exact, Frac, Numer, Denom          bool
	Modulus                                                 *int64
}

func DefaultExpandOptions() ExpandOptions {
	return ExpandOptions{
		Deep: true, PowerBase: true, PowerExp: true, Mul: true,
		Log: true, Multinomial: true, Basic: true,
	}
}

func (e *Expr) ExpandWithOptions(o ExpandOptions) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	var raw C.sym_expand_options_t
	raw.deep = boolInt(o.Deep)
	raw.power_base = boolInt(o.PowerBase)
	raw.power_exp = boolInt(o.PowerExp)
	raw.mul = boolInt(o.Mul)
	raw.log = boolInt(o.Log)
	raw.multinomial = boolInt(o.Multinomial)
	raw.basic = boolInt(o.Basic)
	raw._func = boolInt(o.Func)
	raw.force = boolInt(o.Force)
	raw.factor = boolInt(o.Factor)
	raw.exact = boolInt(o.Exact)
	raw.frac = boolInt(o.Frac)
	raw.numer = boolInt(o.Numer)
	raw.denom = boolInt(o.Denom)
	if o.Modulus != nil {
		raw.has_modulus = 1
		raw.modulus = C.longlong(*o.Modulus)
	}
	r := C.sym_expand_with_options(p, &raw)
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

// Parse flags for ParseExprEx.
const (
	ParseImplicit   uint32 = 1
	ParseConvertXor uint32 = 2
	ParseRational   uint32 = 4
)

func Sympify(text string) (*Expr, error) {
	c := C.CString(text)
	defer C.free(unsafe.Pointer(c))
	return wrapExpr(C.sym_sympify(c))
}

func ParseExpr(text string) (*Expr, error) {
	c := C.CString(text)
	defer C.free(unsafe.Pointer(c))
	return wrapExpr(C.sym_parse_expr(c))
}

func ParseExprEx(text string, flags uint32) (*Expr, error) {
	c := C.CString(text)
	defer C.free(unsafe.Pointer(c))
	return wrapExpr(C.sym_parse_expr_ex(c, C.uint(flags)))
}

type TriState int

const (
	TriUnknown TriState = -1
	TriFalse   TriState = 0
	TriTrue    TriState = 1
)

func (e *Expr) Assumption(fact string) (TriState, error) {
	p, err := e.raw()
	if err != nil {
		return TriUnknown, err
	}
	// Keep e (and its finalizer) alive across the C call on every return
	// path, including the error branch below.
	defer runtime.KeepAlive(e)
	c := C.CString(fact)
	defer C.free(unsafe.Pointer(c))
	v := int(C.sym_assumption(p, c))
	if !statusOK() {
		return TriUnknown, lastError()
	}
	return TriState(v), nil
}

// BooleanTrue / BooleanFalse construct constant Boolean atoms.
func BooleanTrue() (*Expr, error)  { return wrapExpr(C.sym_boolean_true()) }
func BooleanFalse() (*Expr, error) { return wrapExpr(C.sym_boolean_false()) }

func AsBoolean(e *Expr) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_as_boolean(p)
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func Not(e *Expr) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_not(p)
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func logicNary(exprs []*Expr, fn func(**C.sym_expr_t, C.size_t) *C.sym_expr_t) (*Expr, error) {
	return nary(exprs, fn)
}

func And(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_and(p, n) })
}
func Or(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_or(p, n) })
}
func Xor(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_xor(p, n) })
}
func Nand(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_nand(p, n) })
}
func Nor(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_nor(p, n) })
}
func Xnor(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_xnor(p, n) })
}
func Exclusive(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_exclusive(p, n) })
}
func Equivalent(exprs ...*Expr) (*Expr, error) {
	return logicNary(exprs, func(p **C.sym_expr_t, n C.size_t) *C.sym_expr_t { return C.go_sym_equivalent(p, n) })
}

func Implies(a, b *Expr) (*Expr, error) {
	ap, err := a.raw()
	if err != nil {
		return nil, err
	}
	bp, err := b.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_implies(ap, bp)
	runtime.KeepAlive(a)
	runtime.KeepAlive(b)
	return wrapExpr(r)
}

func ITE(cond, t, f *Expr) (*Expr, error) {
	cp, err := cond.raw()
	if err != nil {
		return nil, err
	}
	tp, err := t.raw()
	if err != nil {
		return nil, err
	}
	fp, err := f.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_ite(cp, tp, fp)
	runtime.KeepAlive(cond)
	runtime.KeepAlive(t)
	runtime.KeepAlive(f)
	return wrapExpr(r)
}

func pred(v C.int) (bool, error) {
	if v == -1 || !statusOK() {
		return false, lastError()
	}
	return v != 0, nil
}

func IsLiteral(e *Expr) (bool, error) {
	p, err := e.raw()
	if err != nil {
		return false, err
	}
	defer runtime.KeepAlive(e)
	return pred(C.sym_is_literal(p))
}
func IsCNF(e *Expr) (bool, error) {
	p, err := e.raw()
	if err != nil {
		return false, err
	}
	defer runtime.KeepAlive(e)
	return pred(C.sym_is_cnf(p))
}
func IsDNF(e *Expr) (bool, error) {
	p, err := e.raw()
	if err != nil {
		return false, err
	}
	defer runtime.KeepAlive(e)
	return pred(C.sym_is_dnf(p))
}
func IsANF(e *Expr) (bool, error) {
	p, err := e.raw()
	if err != nil {
		return false, err
	}
	defer runtime.KeepAlive(e)
	return pred(C.sym_is_anf(p))
}

func (e *Expr) IsNNF(simplify bool) (bool, error) {
	p, err := e.raw()
	if err != nil {
		return false, err
	}
	r := C.sym_is_nnf(p, boolInt(simplify))
	runtime.KeepAlive(e)
	return pred(r)
}

func ToNNF(e *Expr, simplify bool, form string) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	var cf *C.char
	if form != "" {
		cf = C.CString(form)
		defer C.free(unsafe.Pointer(cf))
	}
	r := C.sym_to_nnf(p, boolInt(simplify), cf)
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func ToCNF(e *Expr, simplify, force bool) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_to_cnf(p, boolInt(simplify), boolInt(force))
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func ToDNF(e *Expr, simplify, force bool) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_to_dnf(p, boolInt(simplify), boolInt(force))
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func ToANF(e *Expr, deep bool) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	r := C.sym_to_anf(p, boolInt(deep))
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func SimplifyLogic(e *Expr, form string, deep, force bool) (*Expr, error) {
	p, err := e.raw()
	if err != nil {
		return nil, err
	}
	var cf *C.char
	if form != "" {
		cf = C.CString(form)
		defer C.free(unsafe.Pointer(cf))
	}
	r := C.sym_simplify_logic(p, cf, boolInt(deep), boolInt(force), nil)
	runtime.KeepAlive(e)
	return wrapExpr(r)
}

func GateInputCount(e *Expr) (int64, error) {
	p, err := e.raw()
	if err != nil {
		return 0, err
	}
	defer runtime.KeepAlive(e)
	r := int64(C.sym_gateinputcount(p))
	if r < 0 || !statusOK() {
		return 0, lastError()
	}
	return r, nil
}

// Number theory wrappers.

func ntheoryLL(v C.longlong) (int64, error) {
	if !statusOK() {
		return 0, lastError()
	}
	return int64(v), nil
}

func Prime(n int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_prime(C.longlong(n)))
}
func PrimePi(n int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_primepi(C.longlong(n)))
}
func NextPrime(n, ith int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_nextprime(C.longlong(n), C.longlong(ith)))
}
func PrevPrime(n int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_prevprime(C.longlong(n)))
}
func Primorial(n int64, nth bool) (int64, error) {
	return ntheoryLL(C.sym_ntheory_primorial(C.longlong(n), boolInt(nth)))
}
func Totient(n int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_totient(C.longlong(n)))
}
func Mobius(n int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_mobius(C.longlong(n)))
}
func LegendreSymbol(a, p int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_legendre_symbol(C.longlong(a), C.longlong(p)))
}
func JacobiSymbol(m, n int64) (int64, error) {
	return ntheoryLL(C.sym_ntheory_jacobi_symbol(C.longlong(m), C.longlong(n)))
}

func IsPrime(n int64) (bool, error) {
	v := C.sym_ntheory_isprime(C.longlong(n))
	if v == -1 || !statusOK() {
		return false, lastError()
	}
	return v != 0, nil
}

func IsSquare(n int64) (bool, error) {
	v := C.sym_ntheory_is_square(C.longlong(n))
	if v == -1 || !statusOK() {
		return false, lastError()
	}
	return v != 0, nil
}

func FactorInt(n int64) (map[int64]int64, error) {
	count := int64(C.sym_ntheory_factorint(C.longlong(n), nil, nil, 0))
	if count < 0 || !statusOK() {
		return nil, lastError()
	}
	if count == 0 {
		return map[int64]int64{}, nil
	}
	primes := make([]C.longlong, count)
	exps := make([]C.longlong, count)
	got := int64(C.sym_ntheory_factorint(
		C.longlong(n), &primes[0], &exps[0], C.size_t(count)))
	if got < 0 || !statusOK() {
		return nil, lastError()
	}
	out := make(map[int64]int64, got)
	for i := int64(0); i < got; i++ {
		out[int64(primes[i])] = int64(exps[i])
	}
	return out, nil
}

func Divisors(n int64) ([]int64, error) {
	count := int64(C.sym_ntheory_divisors(C.longlong(n), nil, 0))
	if count < 0 || !statusOK() {
		return nil, lastError()
	}
	if count == 0 {
		return []int64{}, nil
	}
	buf := make([]C.longlong, count)
	got := int64(C.sym_ntheory_divisors(C.longlong(n), &buf[0], C.size_t(count)))
	if got < 0 || !statusOK() {
		return nil, lastError()
	}
	out := make([]int64, got)
	for i := int64(0); i < got; i++ {
		out[i] = int64(buf[i])
	}
	return out, nil
}

func CRT(moduli, residues []int64, symmetric, check bool) (int64, int64, bool, error) {
	if len(moduli) != len(residues) {
		return 0, 0, false, errors.New("moduli and residues must have the same length")
	}
	n := len(moduli)
	mods := make([]C.longlong, n)
	ress := make([]C.longlong, n)
	for i := 0; i < n; i++ {
		mods[i] = C.longlong(moduli[i])
		ress[i] = C.longlong(residues[i])
	}
	var modsPtr, ressPtr *C.longlong
	if n > 0 {
		modsPtr = &mods[0]
		ressPtr = &ress[0]
	}
	var outR, outM C.longlong
	status := C.sym_ntheory_crt(
		modsPtr, ressPtr, C.size_t(n),
		boolInt(symmetric), boolInt(check), &outR, &outM)
	if status == -1 || !statusOK() {
		return 0, 0, false, lastError()
	}
	if status == 0 {
		return 0, 0, false, nil
	}
	return int64(outR), int64(outM), true, nil
}
