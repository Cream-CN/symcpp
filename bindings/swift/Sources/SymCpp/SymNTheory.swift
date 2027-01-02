import CSymCpp

extension Sym {
    // MARK: - Array helpers

    private static func i64Array(_ call: (UnsafeMutablePointer<Int64>?, Int) -> Int64) throws -> [Int64] {
        let total = call(nil, 0)
        try CSupport.checkStatus()
        if total < 0 {
            throw SymError(status: .internalError, message: "ntheory returned a negative length")
        }
        if total == 0 { return [] }
        var capacity = Int(total)
        for _ in 0..<3 {
            var buffer = [Int64](repeating: 0, count: capacity)
            let written = buffer.withUnsafeMutableBufferPointer { ptr in
                call(ptr.baseAddress, ptr.count)
            }
            try CSupport.checkStatus()
            if written < 0 {
                throw SymError(status: .internalError, message: "ntheory returned a negative count")
            }
            if written <= capacity {
                return Array(buffer.prefix(Int(written)))
            }
            capacity = Int(written)
        }
        throw SymError(status: .internalError, message: "ntheory array size changed repeatedly")
    }

    // MARK: - Prime generation and primality

    public static func prime(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_prime(n))
    }

    public static func primePi(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_primepi(n))
    }

    public static func nextPrime(_ n: Int64, _ ith: Int64 = 1) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_nextprime(n, ith))
    }

    public static func prevPrime(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_prevprime(n))
    }

    public static func primorial(_ n: Int64, nth: Bool = true) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_primorial(n, CSupport.flag(nth)))
    }

    public static func composite(_ nth: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_composite(nth))
    }

    public static func compositePi(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_compositepi(n))
    }

    public static func isPrime(_ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_isprime(n))
    }

    public static func isSquare(_ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_square(n))
    }

    public static func isMersennePrime(_ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_mersenne_prime(n))
    }

    // MARK: - Factorization, divisors, and arithmetic functions

    public static func factorInt(_ n: Int64) throws -> [Factor] {
        let total = sym_ntheory_factorint(n, nil, nil, 0)
        try CSupport.checkStatus()
        if total < 0 {
            throw SymError(status: .internalError, message: "factorint returned a negative count")
        }
        if total == 0 { return [] }
        var capacity = Int(total)
        for _ in 0..<3 {
            var primes = [Int64](repeating: 0, count: capacity)
            var exponents = [Int64](repeating: 0, count: capacity)
            let written = primes.withUnsafeMutableBufferPointer { p in
                exponents.withUnsafeMutableBufferPointer { e in
                    sym_ntheory_factorint(n, p.baseAddress, e.baseAddress, p.count)
                }
            }
            try CSupport.checkStatus()
            if written < 0 {
                throw SymError(status: .internalError, message: "factorint returned a negative count")
            }
            if written <= capacity {
                var result: [Factor] = []
                result.reserveCapacity(Int(written))
                for index in 0..<Int(written) {
                    result.append(Factor(prime: primes[index], exponent: exponents[index]))
                }
                return result
            }
            capacity = Int(written)
        }
        throw SymError(status: .internalError, message: "factorint array size changed repeatedly")
    }

    public static func primeFactors(_ n: Int64) throws -> [Int64] {
        try i64Array { out, capacity in sym_ntheory_primefactors(n, out, capacity) }
    }

    public static func divisors(_ n: Int64) throws -> [Int64] {
        try i64Array { out, capacity in sym_ntheory_divisors(n, out, capacity) }
    }

    public static func properDivisors(_ n: Int64) throws -> [Int64] {
        try i64Array { out, capacity in sym_ntheory_proper_divisors(n, out, capacity) }
    }

    public static func divisorCount(_ n: Int64, modulus: Int64 = 1,
                                    proper: Bool = false) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_divisor_count(n, modulus, CSupport.flag(proper)))
    }

    public static func divisorSigma(_ n: Int64, _ k: Int64 = 1) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_divisor_sigma(n, k))
    }

    public static func multiplicity(_ p: Int64, _ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_multiplicity(p, n))
    }

    public static func multiplicityInFactorial(_ p: Int64, _ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_multiplicity_in_factorial(p, n))
    }

    public static func totient(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_totient(n))
    }

    public static func reducedTotient(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_reduced_totient(n))
    }

    public static func primenu(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_primenu(n))
    }

    public static func primeOmega(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_primeomega(n))
    }

    public static func mobius(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_mobius(n))
    }

    public static func core(_ n: Int64, _ t: Int64 = 2) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_core(n, t))
    }

    public static func isPerfect(_ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_perfect(n))
    }

    public static func isAbundant(_ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_abundant(n))
    }

    public static func isDeficient(_ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_deficient(n))
    }

    public static func isAmicable(_ m: Int64, _ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_amicable(m, n))
    }

    public static func isCarmichael(_ n: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_carmichael(n))
    }

    public static func abundance(_ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_abundance(n))
    }

    public static func dra(_ n: Int64, _ b: Int64 = 10) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_dra(n, b))
    }

    public static func drm(_ n: Int64, _ b: Int64 = 10) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_drm(n, b))
    }

    // MARK: - Residues, congruences, modular arithmetic

    public static func symmetricResidue(_ a: Int64, _ m: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_symmetric_residue(a, m))
    }

    public static func crt(_ moduli: [Int64], _ residues: [Int64],
                           symmetric: Bool = false, check: Bool = true) throws -> CrtResult {
        guard moduli.count == residues.count else {
            throw SymError(status: .invalidArgument,
                           message: "moduli and residues must have the same length")
        }
        var residue: Int64 = 0
        var modulus: Int64 = 0
        let rc = moduli.withUnsafeBufferPointer { m in
            residues.withUnsafeBufferPointer { r in
                sym_ntheory_crt(m.baseAddress, r.baseAddress, m.count,
                                CSupport.flag(symmetric), CSupport.flag(check),
                                &residue, &modulus)
            }
        }
        try CSupport.checkStatus()
        if rc == 0 { return CrtResult(found: false) }
        if rc == 1 { return CrtResult(found: true, residue: residue, modulus: modulus) }
        throw SymError(status: .internalError, message: "unexpected crt result: \(rc)")
    }

    public static func solveCongruence(_ residues: [Int64], _ moduli: [Int64],
                                       symmetric: Bool = false) throws -> CrtResult {
        guard moduli.count == residues.count else {
            throw SymError(status: .invalidArgument,
                           message: "residues and moduli must have the same length")
        }
        var residue: Int64 = 0
        var modulus: Int64 = 0
        let rc = residues.withUnsafeBufferPointer { r in
            moduli.withUnsafeBufferPointer { m in
                sym_ntheory_solve_congruence(r.baseAddress, m.baseAddress, m.count,
                                             CSupport.flag(symmetric),
                                             &residue, &modulus)
            }
        }
        try CSupport.checkStatus()
        if rc == 0 { return CrtResult(found: false) }
        if rc == 1 { return CrtResult(found: true, residue: residue, modulus: modulus) }
        throw SymError(status: .internalError, message: "unexpected congruence result: \(rc)")
    }

    public static func nOrder(_ a: Int64, _ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_n_order(a, n))
    }

    public static func primitiveRoot(_ p: Int64) throws -> Int64? {
        var root: Int64 = 0
        let rc = sym_ntheory_primitive_root(p, &root)
        try CSupport.checkStatus()
        if rc == 1 { return root }
        if rc == 0 { return nil }
        throw SymError(status: .internalError, message: "unexpected primitive_root result: \(rc)")
    }

    public static func isPrimitiveRoot(_ a: Int64, _ p: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_primitive_root(a, p))
    }

    public static func legendreSymbol(_ a: Int64, _ p: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_legendre_symbol(a, p))
    }

    public static func jacobiSymbol(_ m: Int64, _ n: Int64) throws -> Int64 {
        try CSupport.numberFromC(sym_ntheory_jacobi_symbol(m, n))
    }

    public static func quadraticResidues(_ p: Int64) throws -> [Int64] {
        try i64Array { out, capacity in sym_ntheory_quadratic_residues(p, out, capacity) }
    }

    public static func isQuadResidue(_ a: Int64, _ p: Int64) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_quad_residue(a, p))
    }

    public static func sqrtMod(_ a: Int64, _ p: Int64) throws -> Int64? {
        var root: Int64 = 0
        let rc = sym_ntheory_sqrt_mod(a, p, &root)
        try CSupport.checkStatus()
        if rc == 1 { return root }
        if rc == 0 { return nil }
        throw SymError(status: .internalError, message: "unexpected sqrt_mod result: \(rc)")
    }

    public static func sqrtModIter(_ a: Int64, _ p: Int64) throws -> [Int64] {
        try i64Array { out, capacity in sym_ntheory_sqrt_mod_iter(a, p, out, capacity) }
    }

    public static func digits(_ n: Int64, base: Int64 = 10) throws -> [Int64] {
        try i64Array { out, capacity in sym_ntheory_digits(n, base, out, capacity) }
    }

    public static func isPalindromic(_ n: Int64, base: Int64 = 10) throws -> Bool {
        try CSupport.boolFromC(sym_ntheory_is_palindromic(n, base))
    }
}
