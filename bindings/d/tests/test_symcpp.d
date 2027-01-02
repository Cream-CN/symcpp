module test_symcpp;

import symcpp;
import std.stdio : writeln;
import core.stdc.stdlib : exit;

private int failures = 0;

private void check(string label, bool ok) {
    if (!ok) {
        ++failures;
        writeln("FAIL: ", label);
    }
}

private bool throwsSymError(void delegate() action) {
    try {
        action();
        return false;
    } catch (SymError) {
        return true;
    }
}

private bool eqLongs(long[] actual, long[] expected) {
    if (actual.length != expected.length) {
        return false;
    }
    foreach (i; 0 .. actual.length) {
        if (actual[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

void main() {
    auto x = symbol("x");
    auto y = symbol("y");
    auto one = integer(1);
    auto two = integer(2);
    auto sumE = add([x, one]);
    auto expr = pow(sumE, two);

    check("expr", expr.str() == "(x + 1)**2");
    check("srepr", expr.srepr() ==
          "Pow(Add(Integer(1), Symbol('x')), Integer(2))");
    check("latex", expr.latex() == "\\left(x + 1\\right)^{2}");

    auto expanded = expr.expand();
    check("expand", expanded.str() == "x**2 + 2*x + 1");
    check("expand latex", expanded.latex() == "x^{2} + 2 x + 1");

    auto sumRat = add([rational(1, 2), rational(1, 3)]);
    check("rational add", sumRat.str() == "5/6");
    check("rational(1, 0) throws",
          throwsSymError(() { auto bad = rational(1, 0); }));

    auto piE = pi();
    check("evalf pi default", piE.evalf().str() == "3.14159265358979");
    check("evalf pi", piE.evalf(15).str() == "3.14159265358979");
    check("evalf pi 20", evalf(piE, 20).str() ==
          "3.1415926535897932385");
    check("evalf digits check",
          throwsSymError(() { auto bad = evalf(piE, 0); }));

    check("neg", neg(x).str() == "-x");
    check("sub", sub(x, one).str() == "x - 1");
    check("divide", divide(x, two).str() == "x/2");

    auto parsed = parseExprEx("2x^2", ParseImplicit | ParseConvertXor);
    check("parse flags", parsed.str() == "2*x**2");
    check("parse invalid", throwsSymError(() { auto bad = parseExpr("("); }));

    auto input = parseExpr("(3*x + 1)**2");
    auto modded = expandWithOptions(input, withModulus(defaultExpandOptions(), 5));
    check("mod expand", modded.str() == "4*x**2 + x + 1");

    check("assumption positive", assumption(two, "positive") == TriState.yes);
    check("assumption zero", assumption(two, "zero") == TriState.no);
    check("assumption unknown", assumption(x, "positive") == TriState.unknown);
    check("assumption unknown fact",
          throwsSymError(() { auto r = assumption(x, "no_such_fact"); }));
    check("assumption null fact",
          throwsSymError(() { auto r = assumption(two, null); }));
    check("assumption empty fact",
          throwsSymError(() { auto r = assumption(two, ""); }));

    check("exp1", exp1().str() == "E");
    auto iPi = mul([imaginaryUnit(), piE]);
    check("exp(i*pi)", exp(iPi).str() == "-1");
    check("factorial", factorial(integer(5)).str() == "120");

    auto notX = logicalNot(x);
    check("not", notX.str() == "~x");
    auto cnf = toCNF(implies(x, y), false, false);
    check("cnf", cnf.str() == "y | ~x");
    auto xorXY = logicalXor([x, y]);
    check("gateinputcount", gateInputCount(xorXY) == 2);
    auto notY = logicalNot(y);
    auto clause1 = logicalOr([x, y]);
    auto clause2 = logicalOr([x, notY]);
    auto formula = logicalAnd([clause1, clause2]);
    auto simplified = simplifyLogic(formula, null, true, false, null);
    check("simplify_logic", simplified.str() == "x");

    // Empty n-ary inputs resolve to the C++ identities (C ABI accepts NULL/0).
    check("add empty", add([]).str() == "0");
    check("mul empty", mul([]).str() == "1");
    check("and empty", logicalAnd([]).str() == "True");
    check("or empty", logicalOr([]).str() == "False");
    check("xor empty", logicalXor([]).str() == "False");
    check("nand empty", logicalNand([]).str() == "False");
    check("nor empty", logicalNor([]).str() == "True");
    check("xnor empty", logicalXnor([]).str() == "True");
    check("exclusive empty", logicalExclusive([]).str() == "True");
    check("equivalent empty", equivalent([]).str() == "True");

    // Defaults match C++: is_nnf/to_nnf simplify=true, to_anf deep=true.
    auto nx = logicalNot(x);
    auto contradiction = logicalAnd([x, nx]);
    check("isNNF default simplify=true", !isNNF(contradiction));
    check("isNNF simplify=false", isNNF(contradiction, false));
    check("toNNF default simplify=true", toNNF(contradiction).str() == "False");
    check("toNNF simplify=false",
          toNNF(contradiction, false, null).str() == "x & ~x");

    auto z = symbol("z");
    auto orXY = logicalOr([x, y]);
    auto andZ = logicalAnd([orXY, z]);
    auto anfDefault = toANF(andZ);
    auto anfDeep = toANF(andZ, true);
    auto anfShallow = toANF(andZ, false);
    check("toANF default deep=true", anfDefault.str() == anfDeep.str());
    check("toANF deep=false differs", anfShallow.str() != anfDefault.str());

    check("prime", prime(10) == 29);
    check("primepi", primePi(100) == 25);
    check("nextprime", nextPrime(7, 1) == 11);
    check("prevprime", prevPrime(11) == 7);
    check("primorial", primorial(5, true) == 2310);
    check("primorial default", primorial(5) == 2310);
    check("primorial n", primorial(10, false) == 210);
    check("isprime", isPrime(97));
    auto factors360 = factorInt(360);
    check("factorint length", factors360.length == 3);
    if (factors360.length == 3) {
        check("factorint 0", factors360[0].prime == 2 &&
              factors360[0].exponent == 3);
        check("factorint 1", factors360[1].prime == 3 &&
              factors360[1].exponent == 2);
        check("factorint 2", factors360[2].prime == 5 &&
              factors360[2].exponent == 1);
    }
    check("divisors", eqLongs(divisors(12),
                               [1L, 2L, 3L, 4L, 6L, 12L]));
    check("factorint(1) empty", factorInt(1).length == 0);
    check("divisors(1)", eqLongs(divisors(1), [1L]));
    check("totient", totient(12) == 4);
    check("mobius", mobius(30) == -1);
    check("symmetric_residue", symmetricResidue(4, 6) == -2);
    auto crtResult = crt([6L, 10L], [4L, 6L], false, true);
    check("crt", crtResult.found && crtResult.residue == 16 &&
          crtResult.modulus == 30);
    auto crtNone = crt([12L, 6L], [3L, 4L], false, true);
    check("crt none", !crtNone.found);
    auto crtEmpty = crt([], [], false, true);
    check("crt empty", crtEmpty.found && crtEmpty.residue == 0 && crtEmpty.modulus == 1);
    auto crtNull = crt(null, null);
    check("crt null arrays", crtNull.found && crtNull.residue == 0 &&
          crtNull.modulus == 1);
    check("crt length mismatch",
          throwsSymError(() { auto bad = crt([6L], [4L, 6L]); }));
    check("legendre", legendreSymbol(3, 7) == -1);
    check("jacobi", jacobiSymbol(2, 15) == 1);
    check("prime(0) throws", throwsSymError(() { auto bad = prime(0); }));

    auto closed = integer(7);
    closed.close();
    closed.close();
    check("closed expr throws",
          throwsSymError(() { auto s = closed.str(); }));

    if (failures != 0) {
        writeln("symcpp D binding tests FAILED: ", failures, " failure(s)");
        exit(1);
    }
    writeln("symcpp D binding tests passed");
}
