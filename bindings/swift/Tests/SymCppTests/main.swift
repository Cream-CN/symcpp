import Foundation
import SymCpp

var checks = 0

func check(_ condition: Bool, _ label: String) {
    if !condition {
        fputs("FAIL: \(label)\n", stderr)
        exit(1)
    }
    checks += 1
}

func eq(_ expected: String, _ actual: String, _ label: String) {
    if expected != actual {
        fputs("FAIL: \(label)\n  expected: \(expected)\n  actual:   \(actual)\n", stderr)
        exit(1)
    }
    checks += 1
}

func eq(_ expected: Int64, _ actual: Int64, _ label: String) {
    if expected != actual {
        fputs("FAIL: \(label)\n  expected: \(expected)\n  actual:   \(actual)\n", stderr)
        exit(1)
    }
    checks += 1
}

func expectSymError(_ body: () throws -> Void, _ label: String,
                    status: SymStatus? = nil) {
    do {
        try body()
    } catch let error as SymError {
        if let expected = status, error.status != expected {
            fputs("FAIL: \(label): unexpected status \(error.status)\n", stderr)
            exit(1)
        }
        if error.status == .ok {
            fputs("FAIL: \(label): SymError with OK status\n", stderr)
            exit(1)
        }
        checks += 1
        return
    } catch {
        fputs("FAIL: \(label): unexpected error \(error)\n", stderr)
        exit(1)
    }
    fputs("FAIL: \(label): expected SymError\n", stderr)
    exit(1)
}

func run() throws {
    do {
        let x = try Sym.symbol("x")
        let one = try Sym.integer(1)
        let two = try Sym.integer(2)
        eq("x", try x.str(), "symbol str")
        eq("1", try one.str(), "integer str")
        let sum = try Sym.add(x, one)
        eq("x + 1", try sum.str(), "add")
        eq("-x", try Sym.neg(x).str(), "neg")
        eq("x - 1", try Sym.sub(x, one).str(), "sub")
        eq("2*x", try Sym.mul(x, two).str(), "mul")
        eq("x/2", try Sym.divide(x, two).str(), "divide")

        let p = try Sym.pow(sum, two)
        eq("(x + 1)**2", try p.str(), "pow str")
        eq("Pow(Add(Integer(1), Symbol('x')), Integer(2))", try p.srepr(), "pow srepr")
        eq("\\left(x + 1\\right)^{2}", try p.latex(), "pow latex")
        eq("Pow(Add(Integer(1), Symbol('x')), Integer(2))", try Sym.srepr(p), "Sym.srepr")
        eq("\\left(x + 1\\right)^{2}", try Sym.latex(p), "Sym.latex")
        let expanded = try p.expand()
        eq("x**2 + 2*x + 1", try expanded.str(), "expanded str")
        eq("x^{2} + 2 x + 1", try expanded.latex(), "expanded latex")
        eq("x**2 + 2*x + 1", try Sym.str(expanded), "Sym.str")
        eq("x**2 + 2*x + 1", try Sym.expandWithOptions(p).str(), "expandWithOptions default")
        eq("x**2 + 2*x + 1",
           try p.expandWithOptions(Sym.defaultExpandOptions()).str(),
           "Expr.expandWithOptions default")
    }

    do {
        let half = try Sym.rational(1, 2)
        let third = try Sym.rational(1, 3)
        eq("5/6", try Sym.add(half, third).str(), "rational addition")
        expectSymError({ _ = try Sym.rational(1, 0) }, "rational with zero denominator")
    }

    do {
        let pi = try Sym.pi()
        eq("3.14159265358979", try pi.evalf().str(), "pi.evalf() default 15")
        eq("3.14159265358979", try pi.evalf(15).str(), "pi.evalf(15)")
        eq("3.1415926535897932385", try Sym.evalf(pi, digits: 20).str(), "pi.evalf(20)")
        expectSymError({ _ = try pi.evalf(0) }, "evalf(0)")
    }

    do {
        eq("2*x**2",
           try Sym.parseExprEx("2x^2", flags: [.implicit, .convertXor]).str(),
           "parseExprEx flags")
        eq("2*x**2", try Sym.parseExprEx("2*x**2").str(), "parseExprEx default flags")
        expectSymError({ _ = try Sym.parseExpr("(") }, "parseExpr invalid input")
        expectSymError({ _ = try Sym.parseExpr(nil) }, "parseExpr nil input")
        expectSymError({ _ = try Sym.sympify(nil) }, "sympify nil input")
        expectSymError({ _ = try Sym.symbol(nil) }, "symbol nil input")
    }

    do {
        let modBase = try Sym.parseExpr("(3*x + 1)**2")
        let original = Sym.defaultExpandOptions()
        let options = Sym.withModulus(original, 5)
        check(options.hasModulus && options.modulus == 5, "withModulus options")
        check(!original.hasModulus && original.modulus == 0, "withModulus returns a copy")
        let defaults = Sym.defaultExpandOptions()
        check(defaults.deep && defaults.powerBase && defaults.powerExp
              && defaults.mul && defaults.log && defaults.multinomial
              && defaults.basic && !defaults.function && !defaults.force
              && !defaults.factor && !defaults.exact && !defaults.frac
              && !defaults.numer && !defaults.denom && !defaults.hasModulus
              && defaults.modulus == 0, "default ExpandOptions")
        eq("4*x**2 + x + 1",
           try Sym.expandWithOptions(modBase, options).str(),
           "expand with modulus 5")
        expectSymError({
            _ = try Sym.expandWithOptions(modBase, Sym.withModulus(original, 0))
        }, "expand with modulus 0")
        eq("x**2 + 3*x + 2",
           try Sym.expandMul(try Sym.parseExpr("(x + 1)*(x + 2)")).str(),
           "expandMul")
        eq("x*(x - 2)*(x - 1)/6",
           try Sym.expandFunc(try Sym.parseExpr("binomial(x, 3)")).str(),
           "expandFunc")
        let expandedLog = try Sym.expandLog(try Sym.parseExpr("log(8)"))
        eq("3*log(2)", try expandedLog.str(), "expandLog")
        eq("x**2*y**2",
           try Sym.expandPowerBase(try Sym.parseExpr("(x*y)**2")).str(),
           "expandPowerBase")
        eq("2**x*2**y",
           try Sym.expandPowerExp(try Sym.parseExpr("2**(x + y)")).str(),
           "expandPowerExp")
        eq("x**2 + 2*x + 1",
           try Sym.expandMultinomial(try Sym.parseExpr("(x + 1)**2")).str(),
           "expandMultinomial")
    }

    do {
        let two = try Sym.integer(2)
        let x = try Sym.symbol("x")
        check(try Sym.assumption(two, fact: "positive") == .yes, "2 positive")
        check(try Sym.assumption(two, fact: "zero") == .no, "2 zero")
        check(try Sym.assumption(x, fact: "positive") == .unknown, "x positive unknown")
        check(try x.assumption("integer") == .unknown, "x integer unknown")
        expectSymError({ _ = try x.assumption("no_such_fact") }, "unknown assumption fact")
        expectSymError({ _ = try x.assumption(nil) }, "nil assumption fact")
    }

    do {
        let e = try Sym.exp1()
        let i = try Sym.imaginaryUnit()
        let pi = try Sym.pi()
        eq("E", try e.str(), "exp1 str")
        eq("-1", try Sym.exp(try Sym.mul(i, pi)).str(), "exp(i*pi)")
        let five = try Sym.integer(5)
        eq("120", try Sym.factorial(five).str(), "factorial(5)")
        eq("zoo", try Sym.zoo().str(), "zoo str")
        eq("44", try Sym.subfactorial(five).str(), "subfactorial(5)")
        eq("15", try Sym.factorial2(five).str(), "factorial2(5)")
        eq("24", try Sym.risingFactorial(try Sym.integer(2), try Sym.integer(3)).str(), "risingFactorial(2,3)")
        eq("60", try Sym.fallingFactorial(five, try Sym.integer(3)).str(), "fallingFactorial(5,3)")
        eq("10", try Sym.binomial(five, try Sym.integer(2)).str(), "binomial(5,2)")
    }

    do {
        let t = try Sym.booleanTrue()
        let f = try Sym.booleanFalse()
        eq("True", try t.str(), "booleanTrue str")
        eq("False", try f.str(), "booleanFalse str")
        let x = try Sym.symbol("x")
        let y = try Sym.symbol("y")
        eq("x", try Sym.asBoolean(x).str(), "asBoolean(x)")
        eq("~x", try Sym.logicalNot(x).str(), "not x")
        let imply = try Sym.implies(x, y)
        let cnf = try Sym.toCnf(imply, simplify: false, force: false)
        eq("y | ~x", try cnf.str(), "toCnf(Implies(x,y))")
        check(try Sym.isCnf(cnf), "toCnf result is CNF")
        check(try Sym.isNnf(cnf), "toCnf result is NNF")
        check(try Sym.isLiteral(x), "symbol is literal")
        let xor = try Sym.logicalXor(x, y)
        check(!(try Sym.isLiteral(xor)), "xor is not literal")
        eq(2, try Sym.gateInputCount(xor), "gateinputcount(xor)")
        let notY = try Sym.logicalNot(y)
        let clause1 = try Sym.logicalOr(x, y)
        let clause2 = try Sym.logicalOr(x, notY)
        let formula = try Sym.logicalAnd(clause1, clause2)
        let simplified = try Sym.simplifyLogic(formula, form: nil, deep: true,
                                                force: false, dontcare: nil)
        eq("x", try simplified.str(), "simplifyLogic")
        eq("y | ~x", try Sym.eliminateImplications(imply, form: nil).str(), "eliminateImplications")
        eq("y | ~x", try Sym.toNnf(imply, simplify: false, form: nil).str(), "toNnf")
        let dnf = try Sym.toDnf(imply, simplify: false, force: false)
        eq("y | ~x", try dnf.str(), "toDnf")
        check(try Sym.isDnf(dnf), "toDnf result is DNF")
        let anf = try Sym.toAnf(try Sym.logicalAnd(x, y))
        check(try Sym.isAnf(anf), "toAnf result is ANF")
        eq("~x", try Sym.logicalNand(x, x).str(), "logicalNand(x,x)")
        eq("False", try Sym.logicalNor(t, f).str(), "logicalNor(True,False)")
        eq("True", try Sym.logicalXnor(x, x).str(), "logicalXnor(x,x)")
        eq("~x", try Sym.logicalExclusive(x, x).str(), "logicalExclusive(x,x)")
        eq("True", try Sym.equivalent(x, x).str(), "equivalent(x,x)")
        eq("y", try Sym.ite(t, y, x).str(), "ite(True,y,x)")
        let conj = try Sym.conjuncts(try Sym.logicalAnd(x, y))
        check(conj.count == 2, "conjuncts(And(x,y)) count")
        if conj.count == 2 {
            eq("x", try conj[0].str(), "conjuncts[0]")
            eq("y", try conj[1].str(), "conjuncts[1]")
        }
        let disj = try Sym.disjuncts(try Sym.logicalOr(x, y))
        check(disj.count == 2, "disjuncts(Or(x,y)) count")
        if disj.count == 2 {
            eq("x", try disj[0].str(), "disjuncts[0]")
            eq("y", try disj[1].str(), "disjuncts[1]")
        }
        eq(5, try Sym.termToInteger("101"), "termToInteger 101")
        eq(5, try Sym.termToInteger("101"), "termToInteger repeat")
        let bits = try Sym.integerToTerm(5, bits: 4)
        check(bits == [0, 1, 0, 1], "integerToTerm(5, 4)")
        expectSymError({ _ = try Sym.termToInteger("102") }, "termToInteger invalid bits")
        expectSymError({ _ = try Sym.integerToTerm(5, bits: -1) }, "integerToTerm negative bits")
    }

    do {
        eq(29, try Sym.prime(10), "prime(10)")
        eq(25, try Sym.primePi(100), "primepi(100)")
        eq(11, try Sym.nextPrime(7), "nextprime(7)")
        eq(7, try Sym.prevPrime(11), "prevprime(11)")
        eq(2310, try Sym.primorial(5, nth: true), "primorial(5, nth=true)")
        eq(2310, try Sym.primorial(5), "primorial(5) default nth=true")
        eq(210, try Sym.primorial(10, nth: false), "primorial(10, nth=false)")
        check(try Sym.isPrime(97), "isprime(97)")
        check(!(try Sym.isPrime(98)), "isprime(98)")
        check(try Sym.isSquare(49), "isSquare(49)")
        check(!(try Sym.isSquare(48)), "isSquare(48)")
        check(try Sym.isMersennePrime(31), "isMersennePrime(31)")

        let factors = try Sym.factorInt(360)
        check(factors == [Factor(prime: 2, exponent: 3),
                          Factor(prime: 3, exponent: 2),
                          Factor(prime: 5, exponent: 1)],
              "factorInt(360)")
        check(try Sym.divisors(12) == [1, 2, 3, 4, 6, 12], "divisors(12)")
        check(try Sym.properDivisors(12) == [1, 2, 3, 4, 6], "properDivisors(12)")
        eq(4, try Sym.composite(1), "composite(1)")
        eq(5, try Sym.compositePi(10), "compositePi(10)")
        check(try Sym.primeFactors(12) == [2, 3], "primeFactors(12)")
        check(try Sym.primeFactors(0).isEmpty, "primeFactors(0)")
        eq(6, try Sym.divisorCount(12), "divisorCount(12)")
        eq(0, try Sym.divisorCount(12, modulus: 0), "divisorCount(12, modulus: 0)")
        eq(2, try Sym.divisorCount(12, modulus: 3, proper: true), "divisorCount(12, 3, proper)")
        eq(3, try Sym.divisorCount(12, modulus: 3), "divisorCount(12, modulus: 3)")
        eq(0, try Sym.divisorCount(12, modulus: 5), "divisorCount(12, modulus: 5)")
        eq(2, try Sym.multiplicity(2, 12), "multiplicity(2, 12)")
        eq(0, try Sym.multiplicity(2, 1), "multiplicity(2, 1)")
        eq(8, try Sym.multiplicityInFactorial(2, 10), "multiplicityInFactorial(2, 10)")
        eq(0, try Sym.multiplicityInFactorial(2, 0), "multiplicityInFactorial(2, 0)")
        eq(3, try Sym.core(12), "core(12)")
        eq(12, try Sym.core(12, 3), "core(12, 3)")
        eq(6, try Sym.dra(123), "dra(123) default base=10")
        eq(6, try Sym.drm(123), "drm(123) default base=10")
        eq(6, try Sym.dra(123, 10), "dra(123, 10)")
        eq(6, try Sym.drm(123, 10), "drm(123, 10)")
        eq(3, try Sym.nOrder(2, 7), "nOrder(2, 7)")
        eq(4, try Sym.totient(12), "totient(12)")
        eq(2, try Sym.reducedTotient(12), "reducedTotient(12)")
        eq(3, try Sym.primenu(30), "primenu(30)")
        eq(3, try Sym.primeOmega(30), "primeOmega(30)")
        eq(-1, try Sym.mobius(30), "mobius(30)")
        eq(-2, try Sym.symmetricResidue(4, 6), "symmetricResidue(4,6)")
        eq(28, try Sym.divisorSigma(12, 1), "divisorSigma(12,1)")
        check(try Sym.isPerfect(6), "isPerfect(6)")
        check(try Sym.isAbundant(12), "isAbundant(12)")
        check(try Sym.isDeficient(8), "isDeficient(8)")
        check(try Sym.isAmicable(220, 284), "isAmicable(220,284)")
        check(try Sym.isCarmichael(561), "isCarmichael(561)")
        eq(4, try Sym.abundance(12), "abundance(12)")

        let crt = try Sym.crt([6, 10], [4, 6], symmetric: false, check: true)
        check(crt.found, "crt found")
        eq(16, crt.residue, "crt residue")
        eq(30, crt.modulus, "crt modulus")
        let defaultCrt = try Sym.crt([6, 10], [4, 6])
        check(defaultCrt.found && defaultCrt.residue == 16 && defaultCrt.modulus == 30,
              "crt default arguments")
        let noCrt = try Sym.crt([12, 6], [3, 4], symmetric: false, check: true)
        check(!noCrt.found, "crt no solution")
        let emptyCrt = try Sym.crt([], [])
        check(emptyCrt.found && emptyCrt.residue == 0 && emptyCrt.modulus == 1,
              "crt empty input returns 0 mod 1")
        let solved = try Sym.solveCongruence([2, 3, 2], [3, 5, 7])
        check(solved.found && solved.residue == 23 && solved.modulus == 105,
              "solveCongruence 23 mod 105")
        let solvedSymmetric = try Sym.solveCongruence([2, 3, 4], [3, 5, 7], symmetric: true)
        check(solvedSymmetric.found && solvedSymmetric.residue == -52
              && solvedSymmetric.modulus == 105,
              "solveCongruence symmetric -52 mod 105")
        let unsolved = try Sym.solveCongruence([2, 4], [3, 6])
        check(!unsolved.found, "solveCongruence no solution")
        expectSymError({ _ = try Sym.solveCongruence([1], [2, 3]) },
                       "solveCongruence mismatched lengths")
        expectSymError({ _ = try Sym.solveCongruence([], []) },
                       "solveCongruence empty input", status: .domain)
        expectSymError({ _ = try Sym.crt([6], [1, 2]) }, "crt mismatched lengths")
        eq(-1, try Sym.legendreSymbol(3, 7), "legendreSymbol(3,7)")
        eq(1, try Sym.jacobiSymbol(2, 15), "jacobiSymbol(2,15)")
        let root = try Sym.primitiveRoot(7)
        check(root != nil, "primitiveRoot(7) exists")
        if let root = root {
            check(try Sym.isPrimitiveRoot(root, 7), "primitiveRoot(7) primitive")
        }
        let sqrt = try Sym.sqrtMod(2, 7)
        check(sqrt != nil && (sqrt! * sqrt!) % 7 == 2, "sqrtMod(2,7)")
        let residues = try Sym.quadraticResidues(7)
        check(residues == [0, 1, 2, 4], "quadraticResidues(7)")
        check(try Sym.isQuadResidue(2, 7), "isQuadResidue(2,7)")
        check(try Sym.sqrtModIter(2, 7).count == 2, "sqrtModIter(2,7)")
        check(try Sym.isPalindromic(121, base: 10), "isPalindromic(121)")
        let digits = try Sym.digits(123)
        check(digits == [10, 1, 2, 3], "digits(123)")
        expectSymError({ _ = try Sym.prime(0) }, "prime(0)")
    }

    do {
        let emptyAdd = try Sym.add([] as [Expr])
        eq("0", try emptyAdd.str(), "add empty array")
        let emptyMul = try Sym.mul([] as [Expr])
        eq("1", try emptyMul.str(), "mul empty array")
        eq("0", try Sym.add().str(), "add empty variadic")
        eq("1", try Sym.mul().str(), "mul empty variadic")
    }

    do {
        let lifetime = try Sym.integer(7)
        lifetime.close()
        lifetime.close()
        check(lifetime.isClosed, "close marks expression closed")
        expectSymError({ _ = try lifetime.str() }, "use after close")
        expectSymError({ _ = try Sym.str(lifetime) }, "static use after close")
        eq("<error>", lifetime.description, "description after close")
        let disposed = try Sym.integer(8)
        disposed.close()
        disposed.close()
        expectSymError({ _ = try disposed.evalf(5) }, "use after close (evalf)")
        expectSymError({ _ = try Sym.assumption(disposed, fact: "positive") },
                       "use after close (assumption)")
        expectSymError({ _ = try Sym.add([disposed]) }, "closed expression in add array")
        expectSymError({ _ = try Sym.expand(lifetime) }, "expand closed expression")
        expectSymError({ _ = try Sym.isCnf(disposed) }, "logic closed expression")
        expectSymError({ _ = try Sym.conjuncts(disposed) }, "conjuncts closed expression")
        expectSymError({ _ = try Sym.parseExprEx(nil, flags: .implicit) },
                       "parseExprEx nil input")
    }

    // ===================================================================
    // 补充覆盖：此前仅在“关闭后使用”路径出现、缺少成功断言的公开入口，
    // 以及默认参数、可选返回值、数组/输出缓冲与显式错误状态码。
    // ===================================================================
    do {
        let x = try Sym.symbol("x")
        let y = try Sym.symbol("y")
        let t = try Sym.booleanTrue()
        let f = try Sym.booleanFalse()

        // --- log 与 sympify 成功路径（此前只有 nil/错误路径）---
        eq("0", try Sym.log(try Sym.integer(1)).str(), "log(1)")
        eq("1", try Sym.log(try Sym.exp1()).str(), "log(E)")
        eq("2*x", try Sym.sympify("2*x").str(), "sympify success")
        let sympified = try Sym.sympify("x + 1").srepr()
        let parsed = try Sym.parseExpr("x + 1").srepr()
        check(sympified == parsed, "sympify matches parseExpr srepr")

        // --- Expr 便捷展开方法：与静态入口输出一致 ---
        let poly = try Sym.parseExpr("(x + 1)*(x + 2)")
        eq("x**2 + 3*x + 2", try poly.expandMul().str(), "Expr.expandMul")
        eq("3*log(2)", try (try Sym.parseExpr("log(8)")).expandLog().str(), "Expr.expandLog")
        eq("x**2*y**2",
           try (try Sym.parseExpr("(x*y)**2")).expandPowerBase().str(),
           "Expr.expandPowerBase")
        eq("2**x*2**y",
           try (try Sym.parseExpr("2**(x + y)")).expandPowerExp().str(),
           "Expr.expandPowerExp")
        eq("x*(x - 2)*(x - 1)/6",
           try (try Sym.parseExpr("binomial(x, 3)")).expandFunc().str(),
           "Expr.expandFunc")
        eq("x**2 + 2*x + 1",
           try (try Sym.parseExpr("(x + 1)**2")).expandMultinomial().str(),
           "Expr.expandMultinomial")
        eq("x**2 + 2*x + 1",
           try (try Sym.parseExpr("(x + 1)**2")).expand().str(), "Expr.expand")

        // --- 默认参数：toNnf simplify=true；divisorSigma k=1；isPalindromic base=10；nextPrime ith ---
        let imply = try Sym.implies(x, y)
        eq("y | ~x", try Sym.toNnf(imply).str(), "toNnf default simplify=true")
        check(try Sym.isNnf(try Sym.logicalAnd(x, y), simplify: false),
              "isNnf(simplify:false)")
        check(try Sym.isAnf(try Sym.toAnf(try Sym.logicalAnd(x, y), deep: false)),
              "toAnf(deep:false) result is ANF")
        check(try Sym.isCnf(try Sym.toCnf(imply, simplify: true)),
              "toCnf(simplify:true) result is CNF")
        check(try Sym.isDnf(try Sym.toDnf(imply, force: true)),
              "toDnf(force:true) result is DNF")
        eq(28, try Sym.divisorSigma(12), "divisorSigma default k=1")
        check(try Sym.isPalindromic(121), "isPalindromic default base=10")
        eq(13, try Sym.nextPrime(7, 2), "nextPrime(7, ith=2)")

        // --- simplifyLogic / eliminateImplications 的 form 与 dontcare 透传 ---
        let andXY = try Sym.logicalAnd(x, y)
        check(try Sym.isDnf(try Sym.simplifyLogic(andXY, form: "dnf")),
              "simplifyLogic form=dnf")
        check(try Sym.isCnf(try Sym.simplifyLogic(andXY, form: "cnf")),
              "simplifyLogic form=cnf")
        let withCare = try Sym.simplifyLogic(andXY, dontcare: try Sym.symbol("z"))
        check(!(try withCare.str().isEmpty), "simplifyLogic dontcare runs")
        eq("y | ~x", try Sym.eliminateImplications(imply, form: "cnf").str(),
           "eliminateImplications form=cnf")

        // --- 空 n 元逻辑：全部成功返回（当前 C ABI 的恒等/空合取语义，无崩溃）---
        eq("True", try Sym.logicalAnd([]).str(), "logicalAnd([])")
        eq("False", try Sym.logicalOr([]).str(), "logicalOr([])")
        eq("False", try Sym.logicalXor([]).str(), "logicalXor([])")
        eq("False", try Sym.logicalNand([]).str(), "logicalNand([])")
        eq("True", try Sym.logicalNor([]).str(), "logicalNor([])")
        eq("True", try Sym.logicalXnor([]).str(), "logicalXnor([])")
        eq("True", try Sym.logicalExclusive([]).str(), "logicalExclusive([]) empty conjunction")
        eq("True", try Sym.equivalent([]).str(), "equivalent([])")
        // 数组重载与可变参数重载必须等价
        eq(try Sym.logicalAnd([x, y]).str(), try Sym.logicalAnd(x, y).str(),
           "logicalAnd array == variadic")
        eq(try Sym.equivalent([x, y]).str(), try Sym.equivalent(x, y).str(),
           "equivalent array == variadic")
        eq(try Sym.add([x, y]).str(), try Sym.add(x, y).str(), "add array == variadic")
        eq(try Sym.mul([x, y]).str(), try Sym.mul(x, y).str(), "mul array == variadic")

        // --- 常量的 conjuncts/disjuncts 是单元素，而非空数组 ---
        let conjT = try Sym.conjuncts(t)
        check(conjT.count == 1 && (try? conjT[0].str()) == "True",
              "conjuncts(True) == [True]")
        let disjF = try Sym.disjuncts(f)
        check(disjF.count == 1 && (try? disjF[0].str()) == "False",
              "disjuncts(False) == [False]")

        // --- 可选返回值：无原根/无平方根为 nil，有解为精确值 ---
        check(try Sym.primitiveRoot(8) == nil, "primitiveRoot(8) is nil")
        eq(3, (try Sym.primitiveRoot(7)) ?? -1, "primitiveRoot(7) = 3")
        check(try Sym.sqrtMod(2, 5) == nil, "sqrtMod(2,5) is nil")
        eq(3, (try Sym.sqrtMod(2, 7)) ?? -1, "sqrtMod(2,7) = 3")
        check(try Sym.sqrtModIter(2, 5).isEmpty, "sqrtModIter(2,5) empty")
        check(try Sym.sqrtModIter(2, 7).count == 2, "sqrtModIter(2,7) has two roots")

        // --- crt：对称解、check=false、不一致无解 ---
        let crtSym = try Sym.crt([3, 5], [2, 3], symmetric: true)
        check(crtSym.found && crtSym.residue == -7 && crtSym.modulus == 15,
              "crt symmetric -7 mod 15")
        let crtFast = try Sym.crt([3, 5], [2, 3], check: false)
        check(crtFast.found && crtFast.residue == 8 && crtFast.modulus == 15,
              "crt check=false 8 mod 15")
        let crtBad = try Sym.crt([2, 4], [1, 2])
        check(!crtBad.found, "crt inconsistent system not found")

        // --- digits：非默认进制、0、负数（首位为带符号基标记）---
        check(try Sym.digits(0) == [10, 0], "digits(0) marker + zero")
        check(try Sym.digits(-123) == [-10, 1, 2, 3], "digits(-123) signed marker")
        check(try Sym.digits(0x123, base: 16) == [16, 1, 2, 3], "digits(0x123, base 16)")
        expectSymError({ _ = try Sym.digits(123, base: 1) },
                       "digits base=1 domain", status: .domain)
        expectSymError({ _ = try Sym.digits(123, base: 0) },
                       "digits base=0 domain", status: .domain)

        // --- integerToTerm / termToInteger 边界与状态码 ---
        check(try Sym.integerToTerm(0, bits: 0) == [0], "integerToTerm(0, bits=0)")
        check(try Sym.integerToTerm(0, bits: 4) == [0, 0, 0, 0],
              "integerToTerm(0,4) zero padding")
        expectSymError({ _ = try Sym.integerToTerm(-1, bits: 4) },
                       "integerToTerm negative value domain", status: .domain)
        expectSymError({ _ = try Sym.integerToTerm(5, bits: 2) },
                       "integerToTerm too few bits domain", status: .domain)
        expectSymError({ _ = try Sym.termToInteger("") },
                       "termToInteger empty domain", status: .domain)
        expectSymError({ _ = try Sym.termToInteger(nil) },
                       "termToInteger nil invalidArgument", status: .invalidArgument)
        expectSymError({ _ = try Sym.termToInteger(String(repeating: "1", count: 64)) },
                       "termToInteger overflow domain", status: .domain)

        // --- 零输入与特殊模数 ---
        check(try Sym.factorInt(0) == [Factor(prime: 0, exponent: 1)],
              "factorInt(0) = [0^1]")
        check(try Sym.divisors(0).isEmpty, "divisors(0) empty")
        check(try Sym.properDivisors(0).isEmpty, "properDivisors(0) empty")
        eq(4, try Sym.symmetricResidue(4, 0), "symmetricResidue(a, 0) returns a")
        // 观察项：当前 C++ 对负 p 的 quadratic_residues 静默返回空向量（OK 状态），
        // Swift 仅忠实转发；src 只读，不在绑定层改成错误。
        check(try Sym.quadraticResidues(-1).isEmpty, "quadraticResidues(-1) ABI empty")

        // --- 显式错误状态码（与 C ABI 枚举一致）---
        expectSymError({ _ = try Sym.evalf(try Sym.pi(), digits: -2) },
                       "evalf negative digits invalidArgument", status: .invalidArgument)
        expectSymError({ _ = try Sym.parseExprEx("x", flags: ParseFlags(rawValue: 8)) },
                       "unknown parse flag invalidArgument", status: .invalidArgument)
        expectSymError({
            _ = try Sym.expandWithOptions(x, Sym.defaultExpandOptions().withModulus(0))
        }, "expand modulus 0 domain", status: .domain)
        expectSymError({ _ = try Sym.crt([0], [0]) },
                       "crt zero modulus domain", status: .domain)
        expectSymError({ _ = try Sym.multiplicity(1, 12) },
                       "multiplicity p=1 domain", status: .domain)
        expectSymError({ _ = try Sym.nOrder(2, 4) },
                       "nOrder non-coprime domain", status: .domain)
        expectSymError({ _ = try Sym.quadraticResidues(0) },
                       "quadraticResidues(0) domain", status: .domain)
        expectSymError({ _ = try Sym.jacobiSymbol(2, 2) },
                       "jacobi even n domain", status: .domain)
        expectSymError({ _ = try Sym.legendreSymbol(3, 4) },
                       "legendre composite p domain", status: .domain)

        // --- CrtResult 未找到时输出清零与描述 ---
        let none = CrtResult(found: false, residue: 9, modulus: 9)
        check(!none.found && none.residue == 0 && none.modulus == 0,
              "CrtResult not-found zeroes outputs")
        eq("CrtResult[none]", none.description, "CrtResult none description")
        eq("CrtResult[8 mod 15]",
           CrtResult(found: true, residue: 8, modulus: 15).description,
           "CrtResult found description")

        // --- 有效表达式的 description 与 str 一致 ---
        eq("x", x.description, "Expr.description valid")

        // --- 关闭后使用：补齐算术/阶乘/其余逻辑门与数组入口 ---
        let dead = try Sym.integer(3)
        dead.close()
        let closedBodies: [() throws -> Void] = [
            { _ = try Sym.log(dead) },
            { _ = try Sym.exp(dead) },
            { _ = try Sym.factorial(dead) },
            { _ = try Sym.subfactorial(dead) },
            { _ = try Sym.factorial2(dead) },
            { _ = try Sym.risingFactorial(dead, y) },
            { _ = try Sym.fallingFactorial(dead, y) },
            { _ = try Sym.binomial(dead, y) },
            { _ = try Sym.pow(dead, y) },
            { _ = try Sym.add([dead]) },
            { _ = try Sym.mul([dead]) },
            { _ = try Sym.sub(dead, y) },
            { _ = try Sym.divide(dead, y) },
            { _ = try Sym.neg(dead) },
            { _ = try Sym.asBoolean(dead) },
            { _ = try Sym.logicalOr([dead]) },
            { _ = try Sym.logicalXor([dead]) },
            { _ = try Sym.logicalNand([dead]) },
            { _ = try Sym.logicalNor([dead]) },
            { _ = try Sym.logicalXnor([dead]) },
            { _ = try Sym.logicalExclusive([dead]) },
            { _ = try Sym.equivalent([dead]) },
        ]
        for body in closedBodies {
            expectSymError(body, "use after close (extra)")
        }
    }
}

do {
    try run()
    print("symcpp Swift binding tests passed (\(checks) checks)")
} catch {
    fputs("symcpp Swift binding tests FAILED: \(error)\n", stderr)
    exit(1)
}
