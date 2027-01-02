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

    Private Sub ExpectSymStatus(ByVal status As SymStatus, ByVal action As Action, ByVal label As String)
        Try
            action()
        Catch ex As SymError
            If ex.Status = status Then
                checks += 1
                Return
            End If
            Throw
        End Try
        Throw New Exception("expected SymError " & status.ToString() & ": " & label)
    End Sub

    Private Function StrOf(ByVal make As Func(Of Expr)) As String
        Using e As Expr = make()
            Return e.Str()
        End Using
    End Function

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
        Dim eDefault As Expr = piExpr.Evalf()
        EqString("3.14159265358979", eDefault.Str(), "pi.Evalf() default 15")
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
        EqLong(2310L, Sym.Primorial(5), "primorial default nth=true")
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
        Dim emptyCrt As CrtResult = Sym.Crt(New Long() {}, New Long() {}, False, True)
        Check(emptyCrt.Found AndAlso emptyCrt.Residue = 0L AndAlso emptyCrt.Modulus = 1L, "crt empty input returns 0 mod 1")
        ExpectSymError(Sub()
                           Dim bad As CrtResult = Sym.Crt(New Long() {6L}, New Long() {1L, 2L}, False, True)
                       End Sub, "crt mismatched lengths")
        EqLong(-1L, Sym.LegendreSymbol(3, 7), "legendre_symbol(3,7)")
        EqLong(1L, Sym.JacobiSymbol(2, 15), "jacobi_symbol(2,15)")
        ExpectSymError(Sub()
                           Dim bad As Long = Sym.Prime(0)
                       End Sub, "prime(0)")

        RunEdgeCases()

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

    Private Sub RunEdgeCases()
        ' Empty n-ary calls reach the C ABI with n=0 / NULL and return the C++
        ' identity values (no crash, no managed rejection).
        EqString("0", StrOf(Function() Sym.Add()), "empty add identity")
        EqString("1", StrOf(Function() Sym.Mul()), "empty mul identity")
        EqString("True", StrOf(Function() Sym.LogicalAnd()), "empty and identity")
        EqString("False", StrOf(Function() Sym.LogicalOr()), "empty or identity")
        EqString("False", StrOf(Function() Sym.LogicalXor()), "empty xor identity")
        EqString("False", StrOf(Function() Sym.LogicalNand()), "empty nand identity")
        EqString("True", StrOf(Function() Sym.LogicalNor()), "empty nor identity")
        EqString("True", StrOf(Function() Sym.LogicalXnor()), "empty xnor identity")
        EqString("True", StrOf(Function() Sym.LogicalExclusive()), "empty exclusive identity")
        EqString("True", StrOf(Function() Sym.Equivalent()), "empty equivalent identity")

        Using one As Expr = Sym.IntegerValue(1)
            ExpectSymError(Sub() Sym.Add(one, Nothing), "add with null element")
            ExpectSymError(Sub() Sym.LogicalAnd(one, Nothing), "and with null element")
        End Using
        ExpectSymError(Sub() Sym.Add(Nothing), "add with null array")

        ' UTF-8 round trip for non-ASCII symbols and parsed expressions.
        EqString("α", StrOf(Function() Sym.Symbol("α")), "UTF-8 symbol round trip")
        EqString("π", StrOf(Function() Sym.ParseExpr("π")), "UTF-8 parse round trip")

        ' Null text is a C ABI invalid-argument error, not a crash.
        ExpectSymError(Sub() Sym.Symbol(Nothing), "symbol(Nothing)")
        ExpectSymError(Sub() Sym.ParseExpr(Nothing), "parseExpr(Nothing)")

        ' Symmetric CRT flag.
        Dim symCrt As CrtResult = Sym.Crt(New Long() {5L}, New Long() {3L}, True, True)
        Check(symCrt.Found AndAlso symCrt.Residue = -2L AndAlso symCrt.Modulus = 5L, "crt symmetric 3 mod 5 = -2")

        ' solve_congruence: residues-first argument order, no check flag.
        Dim sol As CrtResult = Sym.SolveCongruence(New Long() {4L, 6L}, New Long() {6L, 10L})
        Check(sol.Found AndAlso sol.Residue = 16L AndAlso sol.Modulus = 30L, "solve_congruence 4/6 mod 6/10 = 16 mod 30")
        Dim solNone As CrtResult = Sym.SolveCongruence(New Long() {3L, 4L}, New Long() {12L, 6L})
        Check(Not solNone.Found, "solve_congruence inconsistent returns no solution")
        Dim solSym As CrtResult = Sym.SolveCongruence(New Long() {3L}, New Long() {5L}, True)
        Check(solSym.Found AndAlso solSym.Residue = -2L AndAlso solSym.Modulus = 5L, "solve_congruence symmetric -2 mod 5")
        ExpectSymStatus(SymStatus.Domain, Sub() Sym.SolveCongruence(New Long() {}, New Long() {}), "solve_congruence empty is domain error")
        ExpectSymError(Sub() Sym.SolveCongruence(New Long() {1L}, New Long() {}), "solve_congruence length mismatch")
        ExpectSymError(Sub() Sym.SolveCongruence(Nothing, New Long() {1L}), "solve_congruence null residues")

        ' Default simplify=true for ToNNF/IsNNF collapses contradictions;
        ' simplify=false keeps the structural NNF.
        Using x As Expr = Sym.Symbol("x")
            Using notX As Expr = Sym.LogicalNot(x)
                Using contradiction As Expr = Sym.LogicalAnd(x, notX)
                    EqString("False", StrOf(Function() Sym.ToNNF(contradiction)), "ToNNF default simplify=true collapses x & ~x")
                    EqString("x & ~x", StrOf(Function() Sym.ToNNF(contradiction, False, Nothing)), "ToNNF simplify=false keeps x & ~x")
                    Check(Not Sym.IsNNF(contradiction), "IsNNF default simplified rejects contradictory pair")
                    Check(Sym.IsNNF(contradiction, False), "IsNNF simplify=false is structural")
                End Using
            End Using
        End Using

        ' Default deep=true for ToANF fully expands over XOR.
        Using x As Expr = Sym.Symbol("x")
            Using y As Expr = Sym.Symbol("y")
                Using z As Expr = Sym.Symbol("z")
                    Using orXY As Expr = Sym.LogicalOr(x, y)
                        Using anfFormula As Expr = Sym.LogicalAnd(orXY, z)
                            EqString("(x & z) ^ (y & z) ^ (x & y & z)", StrOf(Function() Sym.ToANF(anfFormula)), "ToANF default deep=true")
                            EqString("z & (x | y)", StrOf(Function() Sym.ToANF(anfFormula, False)), "ToANF deep=false keeps nested form")
                        End Using
                    End Using
                End Using
            End Using
        End Using

        ' Buffer / edge inputs must not crash and stay consistent with the fixed
        ' C ABI slice (factorint keeps the sign/zero as a factor).
        Check(Sym.FactorInt(1L).Length = 0, "factorint(1) has no prime factors")
        Dim negFactors As Factor() = Sym.FactorInt(-1L)
        Check(negFactors.Length = 1 AndAlso negFactors(0).Prime = -1L AndAlso negFactors(0).Exponent = 1L, "factorint(-1) = [(-1,1)]")
        Dim divOne As Long() = Sym.Divisors(1L)
        Check(divOne.Length = 1 AndAlso divOne(0) = 1L, "divisors(1) = [1]")
        Check(Sym.Divisors(0L).Length = 0, "divisors(0) returns empty")
        Dim divNegOne As Long() = Sym.Divisors(-1L)
        Check(divNegOne.Length = 1 AndAlso divNegOne(0) = 1L, "divisors(-1) returns [1]")
    End Sub
End Module
