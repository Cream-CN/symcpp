using System;
using SymCpp;

internal static class Program
{
    private static int checks = 0;

    private static void Check(bool condition, string label)
    {
        if (!condition)
        {
            throw new Exception("assertion failed: " + label);
        }
        ++checks;
    }

    private static void Eq(string expected, string actual, string label)
    {
        if (!string.Equals(expected, actual, StringComparison.Ordinal))
        {
            throw new Exception("assertion failed: " + label + "\n  expected: " + expected + "\n  actual:   " + actual);
        }
        ++checks;
    }

    private static void EqLong(long expected, long actual, string label)
    {
        if (expected != actual)
        {
            throw new Exception("assertion failed: " + label + "\n  expected: " + expected + "\n  actual:   " + actual);
        }
        ++checks;
    }

    private static void ExpectSymError(Action action, string label)
    {
        try
        {
            action();
        }
        catch (SymError)
        {
            ++checks;
            return;
        }
        throw new Exception("expected SymError: " + label);
    }

    private static void ExpectSymStatus(SymStatus status, Action action, string label)
    {
        try
        {
            action();
        }
        catch (SymError ex)
        {
            if (ex.Status == status)
            {
                ++checks;
                return;
            }
            throw;
        }
        throw new Exception("expected SymError " + status + ": " + label);
    }

    private static string StrOf(Func<Expr> make)
    {
        using (Expr e = make())
        {
            return e.Str();
        }
    }

    private static void RunEdgeCases()
    {
        // Empty n-ary calls must reach the C ABI with n=0 / NULL and return
        // the C++ identity values (no crash, no managed rejection).
        Eq("0", StrOf(() => Sym.Add()), "empty add identity");
        Eq("1", StrOf(() => Sym.Mul()), "empty mul identity");
        Eq("True", StrOf(() => Sym.LogicalAnd()), "empty and identity");
        Eq("False", StrOf(() => Sym.LogicalOr()), "empty or identity");
        Eq("False", StrOf(() => Sym.LogicalXor()), "empty xor identity");
        Eq("False", StrOf(() => Sym.LogicalNand()), "empty nand identity");
        Eq("True", StrOf(() => Sym.LogicalNor()), "empty nor identity");
        Eq("True", StrOf(() => Sym.LogicalXnor()), "empty xnor identity");
        Eq("True", StrOf(() => Sym.LogicalExclusive()), "empty exclusive identity");
        Eq("True", StrOf(() => Sym.Equivalent()), "empty equivalent identity");

        using (Expr one = Sym.Integer(1))
        {
            ExpectSymError(() => Sym.Add(one, null), "add with null element");
            ExpectSymError(() => Sym.LogicalAnd(one, null), "and with null element");
        }
        ExpectSymError(() => Sym.Add(null), "add with null array");

        // UTF-8 round trip for non-ASCII symbols and parsed expressions.
        Eq("α", StrOf(() => Sym.Symbol("α")), "UTF-8 symbol round trip");
        Eq("π", StrOf(() => Sym.ParseExpr("π")), "UTF-8 parse round trip");

        // Null text is a C ABI invalid-argument error, not a crash.
        ExpectSymError(() => Sym.Symbol(null), "symbol(null)");
        ExpectSymError(() => Sym.ParseExpr(null), "parseExpr(null)");

        // Symmetric CRT flag.
        CrtResult symCrt = Sym.Crt(new long[] { 5 }, new long[] { 3 }, true, true);
        Check(symCrt.Found && symCrt.Residue == -2 && symCrt.Modulus == 5, "crt symmetric 3 mod 5 = -2");

        // solve_congruence: residues-first argument order, no check flag.
        CrtResult sol = Sym.SolveCongruence(new long[] { 4, 6 }, new long[] { 6, 10 });
        Check(sol.Found && sol.Residue == 16 && sol.Modulus == 30, "solve_congruence 4/6 mod 6/10 = 16 mod 30");
        CrtResult solNone = Sym.SolveCongruence(new long[] { 3, 4 }, new long[] { 12, 6 });
        Check(!solNone.Found, "solve_congruence inconsistent returns no solution");
        CrtResult solSym = Sym.SolveCongruence(new long[] { 3 }, new long[] { 5 }, true);
        Check(solSym.Found && solSym.Residue == -2 && solSym.Modulus == 5, "solve_congruence symmetric -2 mod 5");
        ExpectSymStatus(SymStatus.Domain, () => Sym.SolveCongruence(new long[] { }, new long[] { }), "solve_congruence empty is C ABI domain error");
        ExpectSymError(() => Sym.SolveCongruence(new long[] { 1 }, new long[] { }), "solve_congruence length mismatch");
        ExpectSymError(() => Sym.SolveCongruence(null, new long[] { 1 }), "solve_congruence null residues");

        // Default simplify=true for ToNNF/IsNNF must collapse contradictions;
        // simplify=false keeps the structural NNF.
        using (Expr x = Sym.Symbol("x"))
        using (Expr notX = Sym.LogicalNot(x))
        using (Expr contradiction = Sym.LogicalAnd(x, notX))
        {
            Eq("False", StrOf(() => Sym.ToNNF(contradiction)), "ToNNF default simplify=true collapses x & ~x");
            Eq("x & ~x", StrOf(() => Sym.ToNNF(contradiction, false, null)), "ToNNF simplify=false keeps x & ~x");
            Check(!Sym.IsNNF(contradiction), "IsNNF default simplified rejects contradictory pair");
            Check(Sym.IsNNF(contradiction, false), "IsNNF simplify=false is structural");
        }

        // Default deep=true for ToANF fully expands over XOR.
        using (Expr x = Sym.Symbol("x"))
        using (Expr y = Sym.Symbol("y"))
        using (Expr z = Sym.Symbol("z"))
        using (Expr formula = Sym.LogicalAnd(Sym.LogicalOr(x, y), z))
        {
            Eq("(x & z) ^ (y & z) ^ (x & y & z)", StrOf(() => Sym.ToANF(formula)), "ToANF default deep=true");
            Eq("z & (x | y)", StrOf(() => Sym.ToANF(formula, false)), "ToANF deep=false keeps nested form");
        }

        // Buffer / edge inputs must not crash and must stay consistent with
        // the fixed C ABI slice (factorint keeps the sign/zero as a factor).
        Check(Sym.FactorInt(1).Length == 0, "factorint(1) has no prime factors");
        Factor[] negFactors = Sym.FactorInt(-1);
        Check(negFactors.Length == 1 && negFactors[0].Prime == -1 && negFactors[0].Exponent == 1, "factorint(-1) = [(-1,1)]");
        Check(Sym.Divisors(1).Length == 1 && Sym.Divisors(1)[0] == 1, "divisors(1) = [1]");
        Check(Sym.Divisors(0).Length == 0, "divisors(0) returns empty (C++ slice semantics)");
        Check(Sym.Divisors(-1).Length == 1 && Sym.Divisors(-1)[0] == 1, "divisors(-1) returns [1]");
    }

    private static int Main()
    {
        try
        {
            Run();
            Console.WriteLine("symcpp C# binding tests passed (" + checks + " checks)");
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("symcpp C# binding tests FAILED: " + ex);
            return 1;
        }
    }

    private static void Run()
    {
        using (Expr x = Sym.Symbol("x"))
        using (Expr one = Sym.Integer(1))
        using (Expr two = Sym.Integer(2))
        {
            Eq("x", x.Str(), "symbol str");
            Eq("1", one.Str(), "integer str");
            using (Expr sum = (x + one))
            {
                Eq("x + 1", sum.Str(), "operator +");
            }
            using (Expr neg = -x)
            {
                Eq("-x", neg.Str(), "operator unary -");
            }
            using (Expr diff = (x - one))
            {
                Eq("x - 1", diff.Str(), "operator -");
            }
            using (Expr prod = (x * two))
            {
                Eq("2*x", prod.Str(), "operator *");
            }
            using (Expr quotient = (x / two))
            {
                Eq("x/2", quotient.Str(), "operator /");
            }

            using (Expr p = Sym.Pow(Sym.Add(x, one), two))
            {
                Eq("(x + 1)**2", p.Str(), "pow str");
                Eq("Pow(Add(Integer(1), Symbol('x')), Integer(2))", p.SRepr(), "pow srepr");
                Eq("\\left(x + 1\\right)^{2}", p.LaTeX(), "pow latex");
                using (Expr expanded = p.Expand())
                {
                    Eq("x**2 + 2*x + 1", expanded.Str(), "expanded str");
                    Eq("x^{2} + 2 x + 1", expanded.LaTeX(), "expanded latex");
                    Eq("x**2 + 2*x + 1", Sym.ToStr(expanded), "Sym.ToStr");
                }
                using (Expr expanded2 = Sym.ExpandWithOptions(p))
                {
                    Eq("x**2 + 2*x + 1", expanded2.Str(), "ExpandWithOptions default");
                }
            }
        }

        using (Expr half = Sym.Rational(1, 2))
        using (Expr third = Sym.Rational(1, 3))
        using (Expr sum = Sym.Add(half, third))
        {
            Eq("5/6", sum.Str(), "rational addition");
        }
        ExpectSymError(() => Sym.Rational(1, 0), "rational with zero denominator");

        using (Expr pi = Sym.Pi())
        {
            using (Expr eDefault = pi.Evalf())
            {
                Eq("3.14159265358979", eDefault.Str(), "pi.Evalf() default 15");
            }
            using (Expr e15 = pi.Evalf(15))
            {
                Eq("3.14159265358979", e15.Str(), "pi.evalf(15)");
            }
            using (Expr e20 = Sym.Evalf(pi, 20))
            {
                Eq("3.1415926535897932385", e20.Str(), "pi.evalf(20)");
            }
            ExpectSymError(() => pi.Evalf(0), "evalf(0)");
        }

        using (Expr parsed = Sym.ParseExprEx("2x^2", ParseFlags.Implicit | ParseFlags.ConvertXor))
        {
            Eq("2*x**2", parsed.Str(), "parse_expr_ex flags");
        }
        ExpectSymError(() => Sym.ParseExpr("("), "parse_expr invalid input");

        using (Expr modBase = Sym.ParseExpr("(3*x + 1)**2"))
        {
            ExpandOptions options = Sym.WithModulus(Sym.DefaultExpandOptions(), 5);
            Check(options.HasModulus && options.Modulus == 5, "WithModulus options");
            using (Expr modExpanded = Sym.ExpandWithOptions(modBase, options))
            {
                Eq("4*x**2 + x + 1", modExpanded.Str(), "expand with modulus 5");
            }
        }

        using (Expr two = Sym.Integer(2))
        using (Expr x = Sym.Symbol("x"))
        {
            Check(Sym.Assumption(two, "positive") == TriState.Yes, "2 positive");
            Check(Sym.Assumption(two, "zero") == TriState.No, "2 zero");
            Check(Sym.Assumption(x, "positive") == TriState.Unknown, "x positive unknown");
            ExpectSymError(() => x.Assumption("no_such_fact"), "unknown assumption fact");
        }

        using (Expr e = Sym.Exp1())
        using (Expr i = Sym.ImaginaryUnit())
        using (Expr pi = Sym.Pi())
        {
            Eq("E", e.Str(), "exp1 str");
            using (Expr arg = Sym.Mul(i, pi))
            using (Expr minusOne = Sym.Exp(arg))
            {
                Eq("-1", minusOne.Str(), "exp(i*pi)");
            }
        }
        using (Expr five = Sym.Integer(5))
        using (Expr fact = Sym.Factorial(five))
        {
            Eq("120", fact.Str(), "factorial(5)");
        }
        using (Expr x = Sym.Symbol("x"))
        using (Expr y = Sym.Symbol("y"))
        {
            using (Expr notX = Sym.LogicalNot(x))
            {
                Eq("~x", notX.Str(), "not x");
            }
            using (Expr imply = Sym.Implies(x, y))
            using (Expr cnf = Sym.ToCNF(imply, false, false))
            {
                Eq("y | ~x", cnf.Str(), "to_cnf(Implies(x,y))");
                Check(Sym.IsCNF(cnf), "to_cnf result is CNF");
            }
            using (Expr xor = Sym.LogicalXor(x, y))
            {
                EqLong(2, Sym.GateInputCount(xor), "gateinputcount(xor)");
                Check(Sym.IsLiteral(x), "symbol is literal");
                Check(!Sym.IsLiteral(xor), "xor is not literal");
            }
            using (Expr notY = Sym.LogicalNot(y))
            using (Expr clause1 = Sym.LogicalOr(x, y))
            using (Expr clause2 = Sym.LogicalOr(x, notY))
            using (Expr formula = Sym.LogicalAnd(clause1, clause2))
            {
                using (Expr simplified = Sym.SimplifyLogic(formula, null, true, false, null))
                {
                    Eq("x", simplified.Str(), "simplify_logic");
                }
            }
        }

        EqLong(29, Sym.Prime(10), "prime(10)");
        EqLong(25, Sym.PrimePi(100), "primepi(100)");
        EqLong(11, Sym.NextPrime(7), "nextprime(7)");
        EqLong(7, Sym.PrevPrime(11), "prevprime(11)");
        EqLong(2310, Sym.Primorial(5, true), "primorial(5, nth=true)");
        EqLong(2310, Sym.Primorial(5), "primorial default nth=true");
        EqLong(210, Sym.Primorial(10, false), "primorial(10, nth=false)");
        Check(Sym.IsPrime(97), "isprime(97)");
        Check(!Sym.IsPrime(98), "isprime(98)");

        Factor[] factors = Sym.FactorInt(360);
        Check(factors.Length == 3, "factorint(360) count");
        EqLong(2, factors[0].Prime, "factorint p0");
        EqLong(3, factors[0].Exponent, "factorint e0");
        EqLong(3, factors[1].Prime, "factorint p1");
        EqLong(2, factors[1].Exponent, "factorint e1");
        EqLong(5, factors[2].Prime, "factorint p2");
        EqLong(1, factors[2].Exponent, "factorint e2");

        long[] divisors = Sym.Divisors(12);
        long[] expectedDivisors = { 1, 2, 3, 4, 6, 12 };
        EqLong(expectedDivisors.Length, divisors.Length, "divisors(12) count");
        for (int i = 0; i < expectedDivisors.Length; ++i)
        {
            EqLong(expectedDivisors[i], divisors[i], "divisors(12)[" + i + "]");
        }
        EqLong(4, Sym.Totient(12), "totient(12)");
        EqLong(-1, Sym.Mobius(30), "mobius(30)");
        EqLong(-2, Sym.SymmetricResidue(4, 6), "symmetric_residue(4,6)");

        CrtResult crt = Sym.Crt(new long[] { 6, 10 }, new long[] { 4, 6 }, false, true);
        Check(crt.Found, "crt found");
        EqLong(16, crt.Residue, "crt residue");
        EqLong(30, crt.Modulus, "crt modulus");
        CrtResult noCrt = Sym.Crt(new long[] { 12, 6 }, new long[] { 3, 4 }, false, true);
        Check(!noCrt.Found, "crt no solution");
        CrtResult emptyCrt = Sym.Crt(new long[] { }, new long[] { }, false, true);
        Check(emptyCrt.Found && emptyCrt.Residue == 0 && emptyCrt.Modulus == 1, "crt empty input returns 0 mod 1");
        ExpectSymError(() => Sym.Crt(new long[] { 6 }, new long[] { 1, 2 }, false, true), "crt mismatched lengths");
        EqLong(-1, Sym.LegendreSymbol(3, 7), "legendre_symbol(3,7)");
        EqLong(1, Sym.JacobiSymbol(2, 15), "jacobi_symbol(2,15)");
        ExpectSymError(() => Sym.Prime(0), "prime(0)");

        RunEdgeCases();

        Expr lifetime = Sym.Integer(7);
        lifetime.Close();
        lifetime.Close();
        ExpectSymError(() => lifetime.Str(), "use after Close");
        ExpectSymError(() => Sym.ToStr(lifetime), "static use after Close");
        Expr disposed = Sym.Integer(8);
        disposed.Dispose();
        disposed.Dispose();
        ExpectSymError(() => disposed.Evalf(5), "use after Dispose");
        ExpectSymError(() => Sym.ToStr(null), "null expression");
    }
}
