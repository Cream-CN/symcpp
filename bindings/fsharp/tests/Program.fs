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

let expectSymStatus (status: SymStatus) (action: unit -> unit) (label: string) =
    try
        action ()
        failwith ("expected SymError " + string status + ": " + label)
    with
    | :? SymError as ex when ex.Status = status -> checks <- checks + 1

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
    let emptyCrt = crt [| |] [| |] false true
    check emptyCrt.Found "crt empty found"
    eqLong 0L emptyCrt.Residue "crt empty residue"
    eqLong 1L emptyCrt.Modulus "crt empty modulus"
    expectSymError (fun () -> crt [| 6L |] [| 1L; 2L |] false true |> ignore) "crt mismatched lengths"
    eqLong -1L (legendreSymbol 3L 7L) "legendre_symbol(3,7)"
    eqLong 1L (jacobiSymbol 2L 15L) "jacobi_symbol(2,15)"
    expectSymError (fun () -> prime 0L |> ignore) "prime(0)"

let testEdgeCases () =
    // Empty n-ary calls reach the C ABI with n=0 / NULL and return the C++
    // identity values (no crash, no managed rejection).
    eqString "0" ((add []).Str()) "empty add identity"
    eqString "1" ((mul []).Str()) "empty mul identity"
    eqString "True" ((logicalAnd []).Str()) "empty and identity"
    eqString "False" ((logicalOr []).Str()) "empty or identity"
    eqString "False" ((logicalXor []).Str()) "empty xor identity"
    eqString "False" ((logicalNand []).Str()) "empty nand identity"
    eqString "True" ((logicalNor []).Str()) "empty nor identity"
    eqString "True" ((logicalXnor []).Str()) "empty xnor identity"
    eqString "True" ((logicalExclusive []).Str()) "empty exclusive identity"
    eqString "True" ((equivalent []).Str()) "empty equivalent identity"

    use one = integer 1L
    expectSymError (fun () -> add [ one; null ] |> ignore) "add with null element"
    expectSymError (fun () -> logicalAnd [ one; null ] |> ignore) "and with null element"

    // UTF-8 round trip for non-ASCII symbols and parsed expressions.
    eqString "α" ((symbol "α").Str()) "UTF-8 symbol round trip"
    eqString "π" ((parseExpr "π").Str()) "UTF-8 parse round trip"

    // Null text is a C ABI invalid-argument error, not a crash.
    expectSymError (fun () -> symbol null |> ignore) "symbol(null)"
    expectSymError (fun () -> parseExpr null |> ignore) "parseExpr(null)"

    // Symmetric CRT flag.
    let symCrt = crt [| 5L |] [| 3L |] true true
    check (symCrt.Found && symCrt.Residue = -2L && symCrt.Modulus = 5L) "crt symmetric 3 mod 5 = -2"

    // solve_congruence: residues-first argument order, no check flag.
    let sol = solveCongruence [| 4L; 6L |] [| 6L; 10L |] false
    check (sol.Found && sol.Residue = 16L && sol.Modulus = 30L) "solve_congruence 4/6 mod 6/10 = 16 mod 30"
    let solNone = solveCongruence [| 3L; 4L |] [| 12L; 6L |] false
    check (not solNone.Found) "solve_congruence inconsistent returns no solution"
    let solSym = solveCongruence [| 3L |] [| 5L |] true
    check (solSym.Found && solSym.Residue = -2L && solSym.Modulus = 5L) "solve_congruence symmetric -2 mod 5"
    expectSymStatus SymStatus.Domain (fun () -> solveCongruence [||] [||] false |> ignore) "solve_congruence empty is domain error"
    expectSymError (fun () -> solveCongruence [| 1L |] [||] false |> ignore) "solve_congruence length mismatch"
    expectSymError (fun () -> solveCongruence null [| 1L |] false |> ignore) "solve_congruence null residues"

    // Default simplify=true for ToNNF/IsNNF collapses contradictions;
    // simplify=false keeps the structural NNF.
    use x = symbol "x"
    use notX = logicalNot x
    use contradiction = logicalAnd [ x; notX ]
    eqString "False" ((toNNF true null contradiction).Str()) "ToNNF simplify=true collapses x & ~x"
    eqString "x & ~x" ((toNNF false null contradiction).Str()) "ToNNF simplify=false keeps x & ~x"
    check (not (isNNF true contradiction)) "IsNNF simplify=true rejects contradictory pair"
    check (isNNF false contradiction) "IsNNF simplify=false is structural"

    // Default deep=true for ToANF fully expands over XOR.
    use y = symbol "y"
    use z = symbol "z"
    use orXY = logicalOr [ x; y ]
    use anfFormula = logicalAnd [ orXY; z ]
    eqString "(x & z) ^ (y & z) ^ (x & y & z)" ((toANF true anfFormula).Str()) "ToANF deep=true"
    eqString "z & (x | y)" ((toANF false anfFormula).Str()) "ToANF deep=false keeps nested form"

    // Buffer / edge inputs must not crash and stay consistent with the fixed
    // C ABI slice (factorint keeps the sign/zero as a factor).
    check ((factorInt 1L).Length = 0) "factorint(1) has no prime factors"
    let negFactors = factorInt -1L
    check (negFactors.Length = 1 && negFactors.[0].Prime = -1L && negFactors.[0].Exponent = 1L) "factorint(-1) = [(-1,1)]"
    let divOne = divisors 1L
    check (divOne.Length = 1 && divOne.[0] = 1L) "divisors(1) = [1]"
    check ((divisors 0L).Length = 0) "divisors(0) returns empty"
    let divNegOne = divisors -1L
    check (divNegOne.Length = 1 && divNegOne.[0] = 1L) "divisors(-1) returns [1]"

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
    testEdgeCases ()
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
