Imports System
Imports SymCpp

Module Program
    Private checks As Integer = 0

    Private Sub Check(ByVal condition As Boolean, ByVal label As String)
        If Not condition Then
            Throw New Exception("assertion failed: " & label)
        End If
        checks += 1
    End Sub

    Private Sub EqString(ByVal expected As String, ByVal actual As String, ByVal label As String)
        If Not String.Equals(expected, actual, StringComparison.Ordinal) Then
            Throw New Exception("assertion failed: " & label & vbCrLf &
                                "  expected: " & expected & vbCrLf &
                                "  actual:   " & actual)
        End If
        checks += 1
    End Sub

    Private Sub EqLong(ByVal expected As Long, ByVal actual As Long, ByVal label As String)
        If expected <> actual Then
            Throw New Exception("assertion failed: " & label & vbCrLf &
                                "  expected: " & expected.ToString() & vbCrLf &
                                "  actual:   " & actual.ToString())
        End If
        checks += 1
    End Sub

    Private Sub ExpectSymError(ByVal action As Action, ByVal label As String)
        Try
            action()
        Catch ex As SymError
            checks += 1
            Return
        End Try
        Throw New Exception("expected SymError: " & label)
    End Sub

    Sub Main()
        Try
            RunTests()
            Console.WriteLine("symcpp VB.NET binding tests passed (" & checks.ToString() & " checks)")
            Environment.ExitCode = 0
        Catch ex As Exception
            Console.Error.WriteLine("symcpp VB.NET binding tests FAILED: " & ex.ToString())
            Environment.ExitCode = 1
        End Try
    End Sub

    Private Sub RunTests()
        Dim x As Expr = Sym.Symbol("x")
        Dim one As Expr = Sym.IntegerValue(1)
        Dim two As Expr = Sym.IntegerValue(2)

        EqString("x", x.Str(), "symbol str")
        EqString("1", one.Str(), "integer str")
        Dim sumOp As Expr = x + one
        EqString("x + 1", sumOp.Str(), "operator +")
        Dim negX As Expr = -x
        EqString("-x", negX.Str(), "operator unary -")
        Dim diff As Expr = x - one
        EqString("x - 1", diff.Str(), "operator -")
        Dim prod As Expr = x * two
        EqString("2*x", prod.Str(), "operator *")
        Dim quotient As Expr = x / two
        EqString("x/2", quotient.Str(), "operator /")

        Dim powSum As Expr = Sym.Add(x, one)
        Dim p As Expr = Sym.Pow(powSum, two)
        EqString("(x + 1)**2", p.Str(), "pow str")
        EqString("Pow(Add(Integer(1), Symbol('x')), Integer(2))", p.SRepr(), "pow srepr")
        EqString("\left(x + 1\right)^{2}", p.LaTeX(), "pow latex")
        Dim expanded As Expr = p.Expand()
        EqString("x**2 + 2*x + 1", expanded.Str(), "expanded str")
        EqString("x^{2} + 2 x + 1", expanded.LaTeX(), "expanded latex")
        EqString("x**2 + 2*x + 1", Sym.ToStr(expanded), "Sym.ToStr")
        Dim expanded2 As Expr = Sym.ExpandWithOptions(p)
        EqString("x**2 + 2*x + 1", expanded2.Str(), "ExpandWithOptions default")
        Dim expanded3 As Expr = p.ExpandWithOptions()
        EqString("x**2 + 2*x + 1", expanded3.Str(), "Expr.ExpandWithOptions default")

        Dim half As Expr = Sym.Rational(1, 2)
        Dim third As Expr = Sym.Rational(1, 3)
        Dim ratSum As Expr = Sym.Add(half, third)
        EqString("5/6", ratSum.Str(), "rational addition")
        ExpectSymError(Sub()
                           Dim bad As Expr = Sym.Rational(1, 0)
                       End Sub, "rational with zero denominator")

        Dim piExpr As Expr = Sym.Pi()
        Dim e15 As Expr = piExpr.Evalf(15)
        EqString("3.14159265358979", e15.Str(), "pi.evalf(15)")
        Dim e20 As Expr = Sym.Evalf(piExpr, 20)
        EqString("3.1415926535897932385", e20.Str(), "pi.evalf(20)")
        ExpectSymError(Sub()
                           Dim bad As Expr = piExpr.Evalf(0)
                       End Sub, "evalf(0)")

        Dim parsedFlags As ParseFlags = CType(ParseFlags.Implicit Or ParseFlags.ConvertXor, ParseFlags)
        Dim parsed As Expr = Sym.ParseExprEx("2x^2", parsedFlags)
        EqString("2*x**2", parsed.Str(), "parse_expr_ex flags")
        ExpectSymError(Sub()
                           Dim bad As Expr = Sym.ParseExpr("(")
                       End Sub, "parse_expr invalid input")

        Dim modBase As Expr = Sym.ParseExpr("(3*x + 1)**2")
        Dim options As ExpandOptions = Sym.WithModulus(Sym.DefaultExpandOptions(), 5)
        Check(options.HasModulus AndAlso options.Modulus = 5, "WithModulus options")
        Dim modExpanded As Expr = Sym.ExpandWithOptions(modBase, options)
        EqString("4*x**2 + x + 1", modExpanded.Str(), "expand with modulus 5")

        Dim twoValue As Expr = Sym.IntegerValue(2)
        Dim xValue As Expr = Sym.Symbol("x")
        Check(Sym.Assumption(twoValue, "positive") = TriState.Yes, "2 positive")
        Check(Sym.Assumption(twoValue, "zero") = TriState.No, "2 zero")
        Check(Sym.Assumption(xValue, "positive") = TriState.Unknown, "x positive unknown")
        ExpectSymError(Sub()
                           Dim r As TriState = xValue.Assumption("no_such_fact")
                       End Sub, "unknown assumption fact")

        Dim eExpr As Expr = Sym.Exp1()
        Dim iExpr As Expr = Sym.ImaginaryUnit()
        Dim piExpr2 As Expr = Sym.Pi()
        EqString("E", eExpr.Str(), "exp1 str")
        Dim argExpr As Expr = Sym.Mul(iExpr, piExpr2)
        Dim minusOne As Expr = Sym.Exp(argExpr)
        EqString("-1", minusOne.Str(), "exp(i*pi)")
        Dim five As Expr = Sym.IntegerValue(5)
        Dim fact As Expr = Sym.Factorial(five)
        EqString("120", fact.Str(), "factorial(5)")

        Dim xLogic As Expr = Sym.Symbol("x")
        Dim yLogic As Expr = Sym.Symbol("y")
        Dim notX As Expr = Sym.LogicalNot(xLogic)
        EqString("~x", notX.Str(), "not x")
        Dim imply As Expr = Sym.Implies(xLogic, yLogic)
        Dim cnf As Expr = Sym.ToCNF(imply, False, False)
        EqString("y | ~x", cnf.Str(), "to_cnf(Implies(x,y))")
        Check(Sym.IsCNF(cnf), "to_cnf result is CNF")
        Dim xorXY As Expr = Sym.LogicalXor(xLogic, yLogic)
        EqLong(2L, Sym.GateInputCount(xorXY), "gateinputcount(xor)")
        Check(Sym.IsLiteral(xLogic), "symbol is literal")
        Check(Not Sym.IsLiteral(xorXY), "xor is not literal")
        Dim notY As Expr = Sym.LogicalNot(yLogic)
        Dim clause1 As Expr = Sym.LogicalOr(xLogic, yLogic)
        Dim clause2 As Expr = Sym.LogicalOr(xLogic, notY)
        Dim formula As Expr = Sym.LogicalAnd(clause1, clause2)
        Dim simplified As Expr = Sym.SimplifyLogic(formula, Nothing, True, False, Nothing)
        EqString("x", simplified.Str(), "simplify_logic")

        EqLong(29L, Sym.Prime(10), "prime(10)")
        EqLong(25L, Sym.PrimePi(100), "primepi(100)")
        EqLong(11L, Sym.NextPrime(7), "nextprime(7)")
        EqLong(7L, Sym.PrevPrime(11), "prevprime(11)")
        EqLong(2310L, Sym.Primorial(5, True), "primorial(5, nth=true)")
        EqLong(210L, Sym.Primorial(10, False), "primorial(10, nth=false)")
        Check(Sym.IsPrime(97), "isprime(97)")
        Check(Not Sym.IsPrime(98), "isprime(98)")

        Dim factors As Factor() = Sym.FactorInt(360)
        Check(factors.Length = 3, "factorint(360) count")
        EqLong(2L, factors(0).Prime, "factorint p0")
        EqLong(3L, factors(0).Exponent, "factorint e0")
        EqLong(3L, factors(1).Prime, "factorint p1")
        EqLong(2L, factors(1).Exponent, "factorint e1")
        EqLong(5L, factors(2).Prime, "factorint p2")
        EqLong(1L, factors(2).Exponent, "factorint e2")

        Dim divisors As Long() = Sym.Divisors(12)
        Dim expectedDivisors As Long() = {1L, 2L, 3L, 4L, 6L, 12L}
        EqLong(CLng(expectedDivisors.Length), CLng(divisors.Length), "divisors(12) count")
        For i As Integer = 0 To expectedDivisors.Length - 1
            EqLong(expectedDivisors(i), divisors(i), "divisors(12)[" & i.ToString() & "]")
        Next
        EqLong(4L, Sym.Totient(12), "totient(12)")
        EqLong(-1L, Sym.Mobius(30), "mobius(30)")
        EqLong(-2L, Sym.SymmetricResidue(4, 6), "symmetric_residue(4,6)")

        Dim crtResult As CrtResult = Sym.Crt(New Long() {6L, 10L}, New Long() {4L, 6L}, False, True)
        Check(crtResult.Found, "crt found")
        EqLong(16L, crtResult.Residue, "crt residue")
        EqLong(30L, crtResult.Modulus, "crt modulus")
        Dim noCrt As CrtResult = Sym.Crt(New Long() {12L, 6L}, New Long() {3L, 4L}, False, True)
        Check(Not noCrt.Found, "crt no solution")
        ExpectSymError(Sub()
                           Dim bad As CrtResult = Sym.Crt(New Long() {6L}, New Long() {1L, 2L}, False, True)
                       End Sub, "crt mismatched lengths")
        EqLong(-1L, Sym.LegendreSymbol(3, 7), "legendre_symbol(3,7)")
        EqLong(1L, Sym.JacobiSymbol(2, 15), "jacobi_symbol(2,15)")
        ExpectSymError(Sub()
                           Dim bad As Long = Sym.Prime(0)
                       End Sub, "prime(0)")

        Dim lifetime As Expr = Sym.IntegerValue(7)
        lifetime.Close()
        lifetime.Close()
        ExpectSymError(Sub()
                           Dim s As String = lifetime.Str()
                       End Sub, "use after Close")
        ExpectSymError(Sub()
                           Dim s As String = Sym.ToStr(lifetime)
                       End Sub, "static use after Close")
        Dim disposed As Expr = Sym.IntegerValue(8)
        disposed.Dispose()
        disposed.Dispose()
        ExpectSymError(Sub()
                           Dim e As Expr = disposed.Evalf(5)
                       End Sub, "use after Dispose")
        ExpectSymError(Sub()
                           Dim s As String = Sym.ToStr(Nothing)
                       End Sub, "null expression")
    End Sub
End Module
