package main

import (
	"fmt"

	symcpp "github.com/Cream-CN/symcpp/bindings/go"
)

func main() {
	x, _ := symcpp.Symbol("x")
	defer x.Close()
	one, _ := symcpp.Integer(1)
	defer one.Close()
	two, _ := symcpp.Integer(2)
	defer two.Close()
	sum, _ := x.Add(one)
	defer sum.Close()
	expr, _ := sum.Pow(two)
	defer expr.Close()
	expanded, _ := expr.Expand()
	defer expanded.Close()
	fmt.Println("expr =", expr)
	fmt.Println("expanded =", expanded)
	latex, _ := expanded.Latex()
	fmt.Println("latex =", latex)
	pi, _ := symcpp.Pi()
	defer pi.Close()
	ev, _ := pi.Evalf(20)
	defer ev.Close()
	fmt.Println("pi(20) =", ev)
	factors, _ := symcpp.FactorInt(360)
	fmt.Println("factorint(360) =", factors)
}
