package symcpp.examples;

import symcpp.Expr;
import symcpp.Sym;

public final class Basic {
    private Basic() {
    }

    public static void main(String[] args) {
        try (Expr x = Sym.symbol("x");
             Expr one = Sym.integer(1);
             Expr two = Sym.integer(2);
             Expr sum = Sym.add(x, one);
             Expr expr = Sym.pow(sum, two);
             Expr expanded = expr.expand()) {
            System.out.println("expr: " + expr.str());
            System.out.println("expanded: " + expanded.str());
            System.out.println("latex: " + expanded.latex());
        }
        try (Expr pi = Sym.pi();
             Expr value = pi.evalf(20)) {
            System.out.println("pi: " + value.str());
        }
    }
}
