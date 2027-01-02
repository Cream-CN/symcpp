package symcpp

import (
	"reflect"
	"testing"
)

func str(t *testing.T, e *Expr) string {
	t.Helper()
	s, err := e.Str()
	if err != nil {
		t.Fatalf("Str failed: %v", err)
	}
	return s
}

func TestExprCore(t *testing.T) {
	x, err := Symbol("x")
	if err != nil {
		t.Fatal(err)
	}
	defer x.Close()
	one, err := Integer(1)
	if err != nil {
		t.Fatal(err)
	}
	defer one.Close()
	two, err := Integer(2)
	if err != nil {
		t.Fatal(err)
	}
	defer two.Close()
	sum, err := x.Add(one)
	if err != nil {
		t.Fatal(err)
	}
	defer sum.Close()
	expr, err := sum.Pow(two)
	if err != nil {
		t.Fatal(err)
	}
	defer expr.Close()
	if got := str(t, expr); got != "(x + 1)**2" {
		t.Fatalf("expr = %q", got)
	}
	expanded, err := expr.Expand()
	if err != nil {
		t.Fatal(err)
	}
	defer expanded.Close()
	if got := str(t, expanded); got != "x**2 + 2*x + 1" {
		t.Fatalf("expanded = %q", got)
	}
	latex, err := expanded.Latex()
	if err != nil || latex != "x^{2} + 2 x + 1" {
		t.Fatalf("latex = %q, err = %v", latex, err)
	}
	half, _ := Rational(1, 2)
	defer half.Close()
	third, _ := Rational(1, 3)
	defer third.Close()
	sumRat, _ := half.Add(third)
	defer sumRat.Close()
	if got := str(t, sumRat); got != "5/6" {
		t.Fatalf("sumRat = %q", got)
	}
	if _, err := Rational(1, 0); err == nil {
		t.Fatal("expected domain error")
	}
}

func TestParseEvalExpand(t *testing.T) {
	e, err := ParseExprEx("2x^2", ParseImplicit|ParseConvertXor)
	if err != nil {
		t.Fatal(err)
	}
	defer e.Close()
	if got := str(t, e); got != "2*x**2" {
		t.Fatalf("parsed = %q", got)
	}
	pi, _ := Pi()
	defer pi.Close()
	ev, err := pi.Evalf(15)
	if err != nil {
		t.Fatal(err)
	}
	defer ev.Close()
	if got := str(t, ev); got != "3.14159265358979" {
		t.Fatalf("evalf = %q", got)
	}
	in, _ := ParseExpr("(3*x + 1)**2")
	defer in.Close()
	mod := int64(5)
	out, err := in.ExpandWithOptions(ExpandOptions{
		Deep: true, PowerBase: true, PowerExp: true, Mul: true, Log: true,
		Multinomial: true, Basic: true, Modulus: &mod,
	})
	if err != nil {
		t.Fatal(err)
	}
	defer out.Close()
	if got := str(t, out); got != "4*x**2 + x + 1" {
		t.Fatalf("mod expand = %q", got)
	}
}

func TestAssumptionsAndLogic(t *testing.T) {
	two, _ := Integer(2)
	defer two.Close()
	if v, err := two.Assumption("positive"); err != nil || v != TriTrue {
		t.Fatalf("positive = %v, %v", v, err)
	}
	x, _ := Symbol("x")
	defer x.Close()
	y, _ := Symbol("y")
	defer y.Close()
	imp, err := Implies(x, y)
	if err != nil {
		t.Fatal(err)
	}
	defer imp.Close()
	cnf, err := ToCNF(imp, false, false)
	if err != nil {
		t.Fatal(err)
	}
	defer cnf.Close()
	if got := str(t, cnf); got != "y | ~x" {
		t.Fatalf("cnf = %q", got)
	}
	xor, _ := Xor(x, y)
	defer xor.Close()
	if n, err := GateInputCount(xor); err != nil || n != 2 {
		t.Fatalf("gatecount = %d, %v", n, err)
	}
}

func TestNumberTheory(t *testing.T) {
	if p, err := Prime(10); err != nil || p != 29 {
		t.Fatalf("prime = %d, %v", p, err)
	}
	if ok, err := IsPrime(97); err != nil || !ok {
		t.Fatalf("isprime = %v, %v", ok, err)
	}
	if f, err := FactorInt(360); err != nil || !reflect.DeepEqual(f, map[int64]int64{2: 3, 3: 2, 5: 1}) {
		t.Fatalf("factorint = %v, %v", f, err)
	}
	if d, err := Divisors(12); err != nil || !reflect.DeepEqual(d, []int64{1, 2, 3, 4, 6, 12}) {
		t.Fatalf("divisors = %v, %v", d, err)
	}
	if r, m, ok, err := CRT([]int64{6, 10}, []int64{4, 6}, false, true); err != nil || !ok || r != 16 || m != 30 {
		t.Fatalf("crt = %d, %d, %v, %v", r, m, ok, err)
	}
	if _, _, ok, err := CRT([]int64{12, 6}, []int64{3, 4}, false, true); err != nil || ok {
		t.Fatalf("inconsistent crt = ok %v, err %v", ok, err)
	}
	if _, err := Prime(0); err == nil {
		t.Fatal("expected error for prime(0)")
	}
}
