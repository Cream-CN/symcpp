package symcpp.tests;

import symcpp.CrtResult;
import symcpp.ExpandOptions;
import symcpp.Expr;
import symcpp.Factor;
import symcpp.ParseFlags;
import symcpp.Sym;
import symcpp.SymError;
import symcpp.SymStatus;
import symcpp.TriState;

public final class SymCppTests {
    private static int checks = 0;

    private SymCppTests() {
    }

    private interface Action {
        void run();
    }

    private static void check(boolean condition, String label) {
        if (!condition) {
            throw new RuntimeException("assertion failed: " + label);
        }
        ++checks;
    }

    private static void eq(String expected, String actual, String label) {
        if (!expected.equals(actual)) {
            throw new RuntimeException("assertion failed: " + label
                + "\n  expected: " + expected + "\n  actual:   " + actual);
        }
        ++checks;
    }

    private static void eq(long expected, long actual, String label) {
        if (expected != actual) {
            throw new RuntimeException("assertion failed: " + label
                + "\n  expected: " + expected + "\n  actual:   " + actual);
        }
        ++checks;
    }

    private static void expectSymError(Action action, String label) {
        try {
            action.run();
        } catch (SymError ex) {
            if (ex.getStatus() == SymStatus.OK) {
                throw new RuntimeException("SymError with OK status: " + label);
            }
            ++checks;
            return;
        }
        throw new RuntimeException("expected SymError: " + label);
    }

    public static void main(String[] args) {
        try {
            run();
            System.out.println("symcpp Java binding tests passed (" + checks + " checks)");
        } catch (Throwable ex) {
            System.err.println("symcpp Java binding tests FAILED: " + ex);
            ex.printStackTrace(System.err);
            System.exit(1);
        }
    }

    private static void run() {
        try (Expr x = Sym.symbol("x");
             Expr one = Sym.integer(1);
             Expr two = Sym.integer(2)) {
            eq("x", x.str(), "symbol str");
            eq("1", one.str(), "integer str");
            try (Expr sum = Sym.add(x, one)) {
                eq("x + 1", sum.str(), "add");
            }
            try (Expr neg = Sym.neg(x)) {
                eq("-x", neg.str(), "neg");
            }
            try (Expr diff = Sym.sub(x, one)) {
                eq("x - 1", diff.str(), "sub");
            }
            try (Expr prod = Sym.mul(x, two)) {
                eq("2*x", prod.str(), "mul");
            }
            try (Expr quotient = Sym.divide(x, two)) {
                eq("x/2", quotient.str(), "divide");
            }

            // Empty n-ary inputs resolve to the C++ identity values: the C ABI
            // accepts (NULL, 0) and returns them successfully, not an error.
            try (Expr zero = Sym.add();
                 Expr mulOne = Sym.mul();
                 Expr andTrue = Sym.logicalAnd();
                 Expr orFalse = Sym.logicalOr();
                 Expr xorFalse = Sym.logicalXor();
                 Expr nandFalse = Sym.logicalNand();
                 Expr norTrue = Sym.logicalNor();
                 Expr xnorTrue = Sym.logicalXnor();
                 Expr exclusiveTrue = Sym.logicalExclusive();
                 Expr equivalentTrue = Sym.equivalent()) {
                eq("0", zero.str(), "add() empty identity");
                eq("1", mulOne.str(), "mul() empty identity");
                eq("True", andTrue.str(), "logicalAnd() empty identity");
                eq("False", orFalse.str(), "logicalOr() empty identity");
                eq("False", xorFalse.str(), "logicalXor() empty identity");
                eq("False", nandFalse.str(), "logicalNand() empty identity");
                eq("True", norTrue.str(), "logicalNor() empty identity");
                eq("True", xnorTrue.str(), "logicalXnor() empty identity");
                eq("True", exclusiveTrue.str(), "logicalExclusive() empty identity");
                eq("True", equivalentTrue.str(), "equivalent() empty identity");
            }

            try (Expr p = Sym.pow(Sym.add(x, one), two)) {
                eq("(x + 1)**2", p.str(), "pow str");
                eq("Pow(Add(Integer(1), Symbol('x')), Integer(2))", p.srepr(), "pow srepr");
                eq("\\left(x + 1\\right)^{2}", p.latex(), "pow latex");
                try (Expr expanded = p.expand()) {
                    eq("x**2 + 2*x + 1", expanded.str(), "expanded str");
                    eq("x^{2} + 2 x + 1", expanded.latex(), "expanded latex");
                    eq("x**2 + 2*x + 1", Sym.str(expanded), "Sym.str");
                }
                try (Expr expanded2 = Sym.expandWithOptions(p)) {
                    eq("x**2 + 2*x + 1", expanded2.str(), "expandWithOptions default");
                }
                try (Expr expanded3 = p.expandWithOptions(Sym.defaultExpandOptions())) {
                    eq("x**2 + 2*x + 1", expanded3.str(), "Expr.expandWithOptions default");
                }
            }
        }

        try (Expr half = Sym.rational(1, 2);
             Expr third = Sym.rational(1, 3);
             Expr sum = Sym.add(half, third)) {
            eq("5/6", sum.str(), "rational addition");
        }
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.rational(1, 0);
            }
        }, "rational with zero denominator");

        try (Expr pi = Sym.pi()) {
            try (Expr eDefault = pi.evalf()) {
                eq("3.14159265358979", eDefault.str(), "pi.evalf() default 15");
            }
            try (Expr e15 = pi.evalf(15)) {
                eq("3.14159265358979", e15.str(), "pi.evalf(15)");
            }
            try (Expr e20 = Sym.evalf(pi, 20)) {
                eq("3.1415926535897932385", e20.str(), "pi.evalf(20)");
            }
            expectSymError(new Action() {
                @Override
                public void run() {
                    pi.evalf(0);
                }
            }, "evalf(0)");
        }

        try (Expr parsed = Sym.parseExprEx("2x^2", ParseFlags.IMPLICIT | ParseFlags.CONVERT_XOR)) {
            eq("2*x**2", parsed.str(), "parseExprEx flags");
        }
        try (Expr parsedDefault = Sym.parseExprEx("2*x**2")) {
            eq("2*x**2", parsedDefault.str(), "parseExprEx default flags");
        }
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.parseExpr("(");
            }
        }, "parseExpr invalid input");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.parseExpr(null);
            }
        }, "parseExpr null input");

        try (Expr modBase = Sym.parseExpr("(3*x + 1)**2")) {
            ExpandOptions original = Sym.defaultExpandOptions();
            ExpandOptions options = Sym.withModulus(original, 5);
            check(options.hasModulus() && options.getModulus() == 5, "withModulus options");
            check(!original.hasModulus() && original.getModulus() == 0,
                "withModulus returns a copy");
            ExpandOptions defaults = Sym.defaultExpandOptions();
            check(defaults.isDeep() && defaults.isPowerBase() && defaults.isPowerExp()
                && defaults.isMul() && defaults.isLog() && defaults.isMultinomial()
                && defaults.isBasic() && !defaults.isFunc() && !defaults.isForce()
                && !defaults.isFactor() && !defaults.isExact() && !defaults.isFrac()
                && !defaults.isNumer() && !defaults.isDenom() && !defaults.hasModulus()
                && defaults.getModulus() == 0, "default ExpandOptions");
            try (Expr modExpanded = Sym.expandWithOptions(modBase, options)) {
                eq("4*x**2 + x + 1", modExpanded.str(), "expand with modulus 5");
            }
        }

        try (Expr two = Sym.integer(2);
             Expr x = Sym.symbol("x")) {
            check(Sym.assumption(two, "positive") == TriState.YES, "2 positive");
            check(Sym.assumption(two, "zero") == TriState.NO, "2 zero");
            check(Sym.assumption(x, "positive") == TriState.UNKNOWN, "x positive unknown");
            expectSymError(new Action() {
                @Override
                public void run() {
                    x.assumption("no_such_fact");
                }
            }, "unknown assumption fact");
            expectSymError(new Action() {
                @Override
                public void run() {
                    Sym.assumption(two, null);
                }
            }, "null assumption fact");
            expectSymError(new Action() {
                @Override
                public void run() {
                    Sym.assumption(two, "");
                }
            }, "empty assumption fact");
        }

        try (Expr e = Sym.exp1();
             Expr i = Sym.imaginaryUnit();
             Expr pi = Sym.pi()) {
            eq("E", e.str(), "exp1 str");
            try (Expr arg = Sym.mul(i, pi);
                 Expr minusOne = Sym.exp(arg)) {
                eq("-1", minusOne.str(), "exp(i*pi)");
            }
        }
        try (Expr five = Sym.integer(5);
             Expr fact = Sym.factorial(five)) {
            eq("120", fact.str(), "factorial(5)");
        }
        try (Expr two = Sym.integer(2);
             Expr three = Sym.integer(3);
             Expr five = Sym.integer(5)) {
            try (Expr zoo = Sym.zoo()) {
                eq("zoo", zoo.str(), "zoo str");
            }
            try (Expr sub = Sym.subfactorial(five)) {
                eq("44", sub.str(), "subfactorial(5)");
            }
            try (Expr f2 = Sym.factorial2(five)) {
                eq("15", f2.str(), "factorial2(5)");
            }
            try (Expr rising = Sym.risingFactorial(two, three)) {
                eq("24", rising.str(), "risingFactorial(2,3)");
            }
            try (Expr falling = Sym.fallingFactorial(five, three)) {
                eq("60", falling.str(), "fallingFactorial(5,3)");
            }
            try (Expr binom = Sym.binomial(five, two)) {
                eq("10", binom.str(), "binomial(5,2)");
            }
            try (Expr x = Sym.symbol("x");
                 Expr y = Sym.symbol("y");
                 Expr pbase = Sym.pow(Sym.mul(x, y), two)) {
                try (Expr expanded = Sym.expandPowerBase(pbase)) {
                    eq("x**2*y**2", expanded.str(), "expandPowerBase");
                }
                try (Expr p = Sym.pow(two, Sym.add(x, y));
                     Expr expanded = Sym.expandPowerExp(p)) {
                    eq("2**x*2**y", expanded.str(), "expandPowerExp");
                }
            }
        }
        try (Expr t = Sym.booleanTrue();
             Expr f = Sym.booleanFalse()) {
            eq("True", t.str(), "booleanTrue str");
            eq("False", f.str(), "booleanFalse str");
            try (Expr x = Sym.symbol("x");
                 Expr asBool = Sym.asBoolean(x)) {
                eq("x", asBool.str(), "asBoolean(x)");
            }
        }
        try (Expr x = Sym.symbol("x");
             Expr y = Sym.symbol("y")) {
            try (Expr notX = Sym.logicalNot(x)) {
                eq("~x", notX.str(), "not x");
            }
            try (Expr imply = Sym.implies(x, y);
                 Expr cnf = Sym.toCnf(imply, false, false)) {
                eq("y | ~x", cnf.str(), "toCnf(Implies(x,y))");
                check(Sym.isCnf(cnf), "toCnf result is CNF");
            }
            try (Expr xor = Sym.logicalXor(x, y)) {
                eq(2L, Sym.gateInputCount(xor), "gateinputcount(xor)");
                check(Sym.isLiteral(x), "symbol is literal");
                check(!Sym.isLiteral(xor), "xor is not literal");
            }
            try (Expr notY = Sym.logicalNot(y);
                 Expr clause1 = Sym.logicalOr(x, y);
                 Expr clause2 = Sym.logicalOr(x, notY);
                 Expr formula = Sym.logicalAnd(clause1, clause2)) {
                try (Expr simplified = Sym.simplifyLogic(formula, null, true, false, null)) {
                    eq("x", simplified.str(), "simplifyLogic");
                }
            }
        }

        // Defaults must match the C++ signature: is_nnf/to_nnf simplify=true
        // and to_anf deep=true. x & ~x is structurally NNF but contains a
        // complementary pair, so simplified checks reject it and to_nnf
        // reduces it to False; (x|y)&z only distributes under deep ANF.
        try (Expr x = Sym.symbol("x");
             Expr y = Sym.symbol("y");
             Expr z = Sym.symbol("z");
             Expr nx = Sym.logicalNot(x);
             Expr contradiction = Sym.logicalAnd(x, nx);
             Expr orXY = Sym.logicalOr(x, y);
             Expr andZ = Sym.logicalAnd(orXY, z)) {
            check(!Sym.isNnf(contradiction), "isNnf default simplify=true");
            check(Sym.isNnf(contradiction, false), "isNnf(simplify=false) structural");
            try (Expr simplified = Sym.toNnf(contradiction)) {
                eq("False", simplified.str(), "toNnf default simplify=true");
            }
            try (Expr structural = Sym.toNnf(contradiction, false, null)) {
                eq("x & ~x", structural.str(), "toNnf(simplify=false) unchanged");
            }
            try (Expr anfDefault = Sym.toAnf(andZ);
                 Expr anfDeep = Sym.toAnf(andZ, true);
                 Expr anfShallow = Sym.toAnf(andZ, false)) {
                eq(anfDeep.str(), anfDefault.str(), "toAnf default deep=true");
                check(!anfShallow.str().equals(anfDefault.str()),
                        "toAnf(deep=false) does not distribute");
            }
        }

        eq(29L, Sym.prime(10), "prime(10)");
        eq(25L, Sym.primePi(100), "primepi(100)");
        eq(11L, Sym.nextPrime(7), "nextprime(7)");
        eq(7L, Sym.prevPrime(11), "prevprime(11)");
        eq(2310L, Sym.primorial(5, true), "primorial(5, nth=true)");
        eq(2310L, Sym.primorial(5), "primorial default nth=true");
        eq(210L, Sym.primorial(10, false), "primorial(10, nth=false)");
        check(Sym.isPrime(97), "isprime(97)");
        check(!Sym.isPrime(98), "isprime(98)");

        Factor[] factors = Sym.factorInt(360);
        check(factors.length == 3, "factorint(360) count");
        eq(2L, factors[0].prime, "factorint p0");
        eq(3L, factors[0].exponent, "factorint e0");
        eq(3L, factors[1].prime, "factorint p1");
        eq(2L, factors[1].exponent, "factorint e1");
        eq(5L, factors[2].prime, "factorint p2");
        eq(1L, factors[2].exponent, "factorint e2");

        long[] divisors = Sym.divisors(12);
        long[] expectedDivisors = { 1, 2, 3, 4, 6, 12 };
        eq(expectedDivisors.length, divisors.length, "divisors(12) count");
        for (int i = 0; i < expectedDivisors.length; ++i) {
            eq(expectedDivisors[i], divisors[i], "divisors(12)[" + i + "]");
        }
        Factor[] oneFactors = Sym.factorInt(1);
        check(oneFactors.length == 0, "factorint(1) has no prime factors");
        long[] oneDivisors = Sym.divisors(1);
        eq(1, oneDivisors.length, "divisors(1) count");
        eq(1L, oneDivisors[0], "divisors(1) = [1]");
        eq(4L, Sym.totient(12), "totient(12)");
        eq(-1L, Sym.mobius(30), "mobius(30)");
        eq(-2L, Sym.symmetricResidue(4, 6), "symmetric_residue(4,6)");

        CrtResult crt = Sym.crt(new long[] { 6, 10 }, new long[] { 4, 6 }, false, true);
        check(crt.found, "crt found");
        eq(16L, crt.residue, "crt residue");
        eq(30L, crt.modulus, "crt modulus");
        CrtResult defaultCrt = Sym.crt(new long[] { 6, 10 }, new long[] { 4, 6 });
        check(defaultCrt.found && defaultCrt.residue == 16L && defaultCrt.modulus == 30L,
            "crt default arguments");
        CrtResult noCrt = Sym.crt(new long[] { 12, 6 }, new long[] { 3, 4 }, false, true);
        check(!noCrt.found, "crt no solution");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.crt(new long[] { 6 }, new long[] { 1, 2 }, false, true);
            }
        }, "crt mismatched lengths");
        CrtResult emptyCrt = Sym.crt(new long[0], new long[0], false, true);
        check(emptyCrt.found && emptyCrt.residue == 0L && emptyCrt.modulus == 1L,
            "crt empty input returns 0 mod 1");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.crt(null, new long[0], false, true);
            }
        }, "crt null moduli array");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.crt(new long[0], null, false, true);
            }
        }, "crt null residues array");
        eq(-1L, Sym.legendreSymbol(3, 7), "legendre_symbol(3,7)");
        eq(1L, Sym.jacobiSymbol(2, 15), "jacobi_symbol(2,15)");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.prime(0);
            }
        }, "prime(0)");

        Expr lifetime = Sym.integer(7);
        lifetime.close();
        lifetime.close();
        check(lifetime.isClosed(), "Close marks expression closed");
        expectSymError(new Action() {
            @Override
            public void run() {
                lifetime.str();
            }
        }, "use after close");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.str(lifetime);
            }
        }, "static use after close");
        eq("<error>", lifetime.toString(), "toString after close");
        Expr disposed = Sym.integer(8);
        disposed.close();
        disposed.close();
        expectSymError(new Action() {
            @Override
            public void run() {
                disposed.evalf(5);
            }
        }, "use after close (evalf)");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.str(null);
            }
        }, "null expression");
        expectSymError(new Action() {
            @Override
            public void run() {
                Sym.add((Expr[]) null);
            }
        }, "null nary array");
    }
}
