module Program

open System
open SymCpp

let mutable checks = 0

let check (condition: bool) (label: string) =
    if not condition then
        failwith ("assertion failed: " + label)
    checks <- checks + 1

let eqString (expected: string) (actual: string) (label: string) =
    if not (String.Equals(expected, actual, StringComparison.Ordinal)) then
        failwith (sprintf "assertion failed: %s\n  expected: %s\n  actual:   %s" label expected actual)
    checks <- checks + 1

let eqLong (expected: int64) (actual: int64) (label: string) =
    if expected <> actual then
        failwith (sprintf "assertion failed: %s\n  expected: %d\n  actual:   %d" label expected actual)
    checks <- checks + 1

let expectSymError (action: unit -> unit) (label: string) =
    try
        action ()
        failwith ("expected SymError: " + label)
    with
    | :? SymError -> checks <- checks + 1

let testExpressions () =
    use x = symbol "x"
    use one = integer 1L
    use two = integer 2L
    eqString "x" (x.Str()) "symbol str"
    eqString "1" (one.Str()) "integer str"
    use sumExpr = add [ x; one ]
    eqString "x + 1" (sumExpr.Str()) "add"
    use negExpr = neg x
    eqString "-x" (negExpr.Str()) "neg"
    use subExpr = sub x one
    eqString "x - 1" (subExpr.Str()) "sub"
    use mulExpr = mul [ x; two ]
    eqString "2*x" (mulExpr.Str()) "mul"
    use divExpr = divide x two
    eqString "x/2" (divExpr.Str()) "divide"

    use p = pow sumExpr two
    eqString "(x + 1)**2" (p.Str()) "pow str"
    eqString "Pow(Add(Integer(1), Symbol('x')), Integer(2))" (p.SRepr()) "pow srepr"
    eqString "\\left(x + 1\\right)^{2}" (p.LaTeX()) "pow latex"
    use expanded = expand p
    eqString "x**2 + 2*x + 1" (expanded.Str()) "expanded str"
    eqString "x^{2} + 2 x + 1" (expanded.LaTeX()) "expanded latex"
    eqString "x**2 + 2*x + 1" (str expanded) "str function"
    use expandedDefault = expandWithOptions (defaultExpandOptions()) p
    eqString "x**2 + 2*x + 1" (expandedDefault.Str()) "expandWithOptions default"

let testRationalsAndEvalf () =
    use half = rational 1L 2L
    use third = rational 1L 3L
    use sumRat = add [ half; third ]
    eqString "5/6" (sumRat.Str()) "rational addition"
    expectSymError (fun () -> rational 1L 0L |> ignore) "rational with zero denominator"

    use piExpr = pi ()
    use e15 = evalf 15 piExpr
    eqString "3.14159265358979" (e15.Str()) "pi.evalf(15)"
    use e20 = evalf 20 piExpr
    eqString "3.1415926535897932385" (e20.Str()) "pi.evalf(20)"
    expectSymError (fun () -> evalf 0 piExpr |> ignore) "evalf(0)"

let testParsingAndExpandOptions () =
    let flags = ParseFlags.Implicit ||| ParseFlags.ConvertXor
    use parsed = parseExprEx "2x^2" flags
    eqString "2*x**2" (parsed.Str()) "parseExprEx flags"
    expectSymError (fun () -> parseExpr "(" |> ignore) "parse_expr invalid input"

    use modBase = parseExpr "(3*x + 1)**2"
    let options = withModulus (defaultExpandOptions()) 5L
    check (options.HasModulus && options.Modulus = 5L) "WithModulus options"
    use modExpanded = expandWithOptions options modBase
    eqString "4*x**2 + x + 1" (modExpanded.Str()) "expand with modulus 5"

let testAssumptions () =
    use two = integer 2L
    use x = symbol "x"
    check (assumption "positive" two = TriState.Yes) "2 positive"
    check (assumption "zero" two = TriState.No) "2 zero"
    check (assumption "positive" x = TriState.Unknown) "x positive unknown"
    expectSymError (fun () -> assumption "no_such_fact" x |> ignore) "unknown assumption fact"

let testConstants () =
    use e = exp1 ()
    use i = imaginaryUnit ()
    use piExpr = pi ()
    eqString "E" (e.Str()) "exp1 str"
    use argExpr = mul [ i; piExpr ]
    use minusOne = exp argExpr
    eqString "-1" (minusOne.Str()) "exp(i*pi)"
    use five = integer 5L
    use fact = factorial five
    eqString "120" (fact.Str()) "factorial(5)"

let testLogic () =
    use x = symbol "x"
    use y = symbol "y"
    use notX = logicalNot x
    eqString "~x" (notX.Str()) "not x"
    use imply = implies x y
    use cnf = toCNF false false imply
    eqString "y | ~x" (cnf.Str()) "to_cnf(Implies(x,y))"
    check (isCNF cnf) "to_cnf result is CNF"
    use xorXY = logicalXor [ x; y ]
    eqLong 2L (gateInputCount xorXY) "gateinputcount(xor)"
    check (isLiteral x) "symbol is literal"
    check (not (isLiteral xorXY)) "xor is not literal"
    use notY = logicalNot y
    use clause1 = logicalOr [ x; y ]
    use clause2 = logicalOr [ x; notY ]
    use formula = logicalAnd [ clause1; clause2 ]
    use simplified = simplifyLogic null true false null formula
    eqString "x" (simplified.Str()) "simplify_logic"

let testNumberTheory () =
    eqLong 29L (prime 10L) "prime(10)"
    eqLong 25L (primePi 100L) "primepi(100)"
    eqLong 11L (nextPrime 7L 1L) "nextprime(7)"
    eqLong 7L (prevPrime 11L) "prevprime(11)"
    eqLong 2310L (primorial 5L true) "primorial(5, nth=true)"
    eqLong 210L (primorial 10L false) "primorial(10, nth=false)"
    check (isPrime 97L) "isprime(97)"
    check (not (isPrime 98L)) "isprime(98)"

    let factors = factorInt 360L
    check (factors.Length = 3) "factorint(360) count"
    eqLong 2L factors.[0].Prime "factorint p0"
    eqLong 3L factors.[0].Exponent "factorint e0"
    eqLong 3L factors.[1].Prime "factorint p1"
    eqLong 2L factors.[1].Exponent "factorint e1"
    eqLong 5L factors.[2].Prime "factorint p2"
    eqLong 1L factors.[2].Exponent "factorint e2"

    check (divisors 12L = [| 1L; 2L; 3L; 4L; 6L; 12L |]) "divisors(12)"
    eqLong 4L (totient 12L) "totient(12)"
    eqLong -1L (mobius 30L) "mobius(30)"
    eqLong -2L (symmetricResidue 4L 6L) "symmetric_residue(4,6)"

    let crtResult = crt [| 6L; 10L |] [| 4L; 6L |] false true
    check crtResult.Found "crt found"
    eqLong 16L crtResult.Residue "crt residue"
    eqLong 30L crtResult.Modulus "crt modulus"
    let noCrt = crt [| 12L; 6L |] [| 3L; 4L |] false true
    check (not noCrt.Found) "crt no solution"
    expectSymError (fun () -> crt [| 6L |] [| 1L; 2L |] false true |> ignore) "crt mismatched lengths"
    eqLong -1L (legendreSymbol 3L 7L) "legendre_symbol(3,7)"
    eqLong 1L (jacobiSymbol 2L 15L) "jacobi_symbol(2,15)"
    expectSymError (fun () -> prime 0L |> ignore) "prime(0)"

let testLifetimes () =
    let lifetime = integer 7L
    lifetime.Close()
    lifetime.Close()
    expectSymError (fun () -> lifetime.Str() |> ignore) "use after Close"
    expectSymError (fun () -> str lifetime |> ignore) "static use after Close"
    let disposed = integer 8L
    (disposed :> IDisposable).Dispose()
    (disposed :> IDisposable).Dispose()
    expectSymError (fun () -> evalf 5 disposed |> ignore) "use after Dispose"
    expectSymError (fun () -> str null |> ignore) "null expression"

let runTests () =
    testExpressions ()
    testRationalsAndEvalf ()
    testParsingAndExpandOptions ()
    testAssumptions ()
    testConstants ()
    testLogic ()
    testNumberTheory ()
    testLifetimes ()

[<EntryPoint>]
let main _ =
    try
        runTests ()
        printfn "symcpp F# binding tests passed (%d checks)" checks
        0
    with ex ->
        eprintfn "symcpp F# binding tests FAILED: %s" (ex.ToString())
        1
