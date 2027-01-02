import CSymCpp

/// Namespace for the SymC++ Swift binding.
///
/// All entry points forward to the C ABI in `include/symcpp/symcpp.h`.
/// SymC++ caches and singletons are not internally synchronized; callers must
/// be single-threaded or provide their own lock around all SymC++ calls.
public enum Sym {
    // MARK: - Constructors

    public static func symbol(_ name: String?) throws -> Expr {
        guard let name = name else {
            throw SymError(status: .invalidArgument, message: "symbol name is nil")
        }
        return try name.withCString { try CSupport.wrap(sym_symbol($0)) }
    }

    public static func integer(_ value: Int64) throws -> Expr {
        try CSupport.wrap(sym_integer(value))
    }

    public static func rational(_ numerator: Int64, _ denominator: Int64) throws -> Expr {
        try CSupport.wrap(sym_rational(numerator, denominator))
    }

    public static func imaginaryUnit() throws -> Expr {
        try CSupport.wrap(sym_imaginary_unit())
    }

    public static func exp1() throws -> Expr {
        try CSupport.wrap(sym_exp1())
    }

    public static func pi() throws -> Expr {
        try CSupport.wrap(sym_pi())
    }

    public static func zoo() throws -> Expr {
        try CSupport.wrap(sym_zoo())
    }

    public static func exp(_ arg: Expr) throws -> Expr {
        try CSupport.wrap(sym_exp(try CSupport.handle(arg)))
    }

    public static func log(_ arg: Expr) throws -> Expr {
        try CSupport.wrap(sym_log(try CSupport.handle(arg)))
    }

    public static func factorial(_ n: Expr) throws -> Expr {
        try CSupport.wrap(sym_factorial(try CSupport.handle(n)))
    }

    public static func subfactorial(_ arg: Expr) throws -> Expr {
        try CSupport.wrap(sym_subfactorial(try CSupport.handle(arg)))
    }

    public static func factorial2(_ arg: Expr) throws -> Expr {
        try CSupport.wrap(sym_factorial2(try CSupport.handle(arg)))
    }

    public static func risingFactorial(_ x: Expr, _ k: Expr) throws -> Expr {
        try CSupport.wrap(sym_rising_factorial(try CSupport.handle(x), try CSupport.handle(k)))
    }

    public static func fallingFactorial(_ x: Expr, _ k: Expr) throws -> Expr {
        try CSupport.wrap(sym_falling_factorial(try CSupport.handle(x), try CSupport.handle(k)))
    }

    public static func binomial(_ n: Expr, _ k: Expr) throws -> Expr {
        try CSupport.wrap(sym_binomial(try CSupport.handle(n), try CSupport.handle(k)))
    }

    // MARK: - Arithmetic

    static func rawHandles(_ exprs: [Expr]) throws -> [OpaquePointer?] {
        var result: [OpaquePointer?] = []
        result.reserveCapacity(exprs.count)
        for expr in exprs {
            result.append(try CSupport.handle(expr))
        }
        return result
    }

    public static func add(_ exprs: [Expr]) throws -> Expr {
        let raw = try rawHandles(exprs)
        return try CSupport.wrap(sym_add(raw, raw.count))
    }

    public static func add(_ exprs: Expr...) throws -> Expr {
        try add(Array(exprs))
    }

    public static func mul(_ exprs: [Expr]) throws -> Expr {
        let raw = try rawHandles(exprs)
        return try CSupport.wrap(sym_mul(raw, raw.count))
    }

    public static func mul(_ exprs: Expr...) throws -> Expr {
        try mul(Array(exprs))
    }

    public static func pow(_ base: Expr, _ exponent: Expr) throws -> Expr {
        try CSupport.wrap(sym_pow(try CSupport.handle(base), try CSupport.handle(exponent)))
    }

    public static func neg(_ expr: Expr) throws -> Expr {
        try mul(try integer(-1), expr)
    }

    public static func sub(_ a: Expr, _ b: Expr) throws -> Expr {
        try add(a, try neg(b))
    }

    public static func divide(_ a: Expr, _ b: Expr) throws -> Expr {
        try mul(a, try pow(b, try integer(-1)))
    }

    // MARK: - Printing, parsing, and evaluation

    public static func str(_ expr: Expr) throws -> String {
        try CSupport.takeString(sym_str(try CSupport.handle(expr)))
    }

    public static func srepr(_ expr: Expr) throws -> String {
        try CSupport.takeString(sym_srepr(try CSupport.handle(expr)))
    }

    public static func latex(_ expr: Expr) throws -> String {
        try CSupport.takeString(sym_latex(try CSupport.handle(expr)))
    }

    public static func sympify(_ text: String?) throws -> Expr {
        guard let text = text else {
            throw SymError(status: .invalidArgument, message: "text is nil")
        }
        return try text.withCString { try CSupport.wrap(sym_sympify($0)) }
    }

    public static func parseExpr(_ text: String?) throws -> Expr {
        guard let text = text else {
            throw SymError(status: .invalidArgument, message: "text is nil")
        }
        return try text.withCString { try CSupport.wrap(sym_parse_expr($0)) }
    }

    public static func parseExprEx(_ text: String?, flags: ParseFlags = .none) throws -> Expr {
        guard let text = text else {
            throw SymError(status: .invalidArgument, message: "text is nil")
        }
        return try text.withCString {
            try CSupport.wrap(sym_parse_expr_ex($0, flags.rawValue))
        }
    }

    public static func evalf(_ expr: Expr, digits: Int = 15) throws -> Expr {
        guard let n = Int32(exactly: digits) else {
            throw SymError(status: .invalidArgument, message: "digits out of range")
        }
        return try CSupport.wrap(sym_evalf(try CSupport.handle(expr), n))
    }

    // MARK: - Expansion

    public static func defaultExpandOptions() -> ExpandOptions {
        ExpandOptions()
    }

    public static func withModulus(_ options: ExpandOptions, _ modulus: Int64) -> ExpandOptions {
        options.withModulus(modulus)
    }

    public static func expand(_ expr: Expr) throws -> Expr {
        try CSupport.wrap(sym_expand(try CSupport.handle(expr)))
    }

    public static func expandWithOptions(_ expr: Expr, _ options: ExpandOptions? = nil) throws -> Expr {
        let ptr = try CSupport.handle(expr)
        var cOptions = (options ?? ExpandOptions()).toC()
        return try CSupport.wrap(sym_expand_with_options(ptr, &cOptions))
    }

    public static func expandMul(_ expr: Expr, deep: Bool = true) throws -> Expr {
        try CSupport.wrap(sym_expand_mul(try CSupport.handle(expr), CSupport.flag(deep)))
    }

    public static func expandMultinomial(_ expr: Expr, deep: Bool = true) throws -> Expr {
        try CSupport.wrap(sym_expand_multinomial(try CSupport.handle(expr), CSupport.flag(deep)))
    }

    public static func expandLog(_ expr: Expr, deep: Bool = true, force: Bool = false,
                                 factor: Bool = false) throws -> Expr {
        try CSupport.wrap(sym_expand_log(try CSupport.handle(expr), CSupport.flag(deep),
                                         CSupport.flag(force), CSupport.flag(factor)))
    }

    public static func expandPowerBase(_ expr: Expr, deep: Bool = true,
                                       force: Bool = false) throws -> Expr {
        try CSupport.wrap(sym_expand_power_base(try CSupport.handle(expr),
                                                CSupport.flag(deep), CSupport.flag(force)))
    }

    public static func expandPowerExp(_ expr: Expr, deep: Bool = true) throws -> Expr {
        try CSupport.wrap(sym_expand_power_exp(try CSupport.handle(expr), CSupport.flag(deep)))
    }

    public static func expandFunc(_ expr: Expr, deep: Bool = true) throws -> Expr {
        try CSupport.wrap(sym_expand_func(try CSupport.handle(expr), CSupport.flag(deep)))
    }

    // MARK: - Assumptions

    public static func assumption(_ expr: Expr, fact: String?) throws -> TriState {
        guard let fact = fact else {
            throw SymError(status: .invalidArgument, message: "assumption fact is nil")
        }
        let ptr = try CSupport.handle(expr)
        let result: Int32 = try fact.withCString { name in
            let value = sym_assumption(ptr, name)
            try CSupport.checkStatus()
            return value
        }
        switch result {
        case 1:
            return .yes
        case 0:
            return .no
        case -1:
            return .unknown
        default:
            throw SymError(status: .internalError,
                           message: "unexpected assumption result: \(result)")
        }
    }

    // MARK: - Boolean logic helpers

    public static func conjuncts(_ expr: Expr) throws -> [Expr] {
        let ptr = try CSupport.handle(expr)
        var count = 0
        let items = sym_conjuncts(ptr, &count)
        try CSupport.checkStatus()
        guard let items = items else {
            throw SymError(status: .internalError,
                           message: "SymC++ returned a null conjuncts array")
        }
        defer { symcpp_swift_expr_array_free_shell(items) }
        var result: [Expr] = []
        result.reserveCapacity(count)
        for index in 0..<count {
            guard let item = items[index] else {
                throw SymError(status: .internalError,
                               message: "SymC++ returned a null conjunct handle")
            }
            result.append(Expr(ptr: item))
        }
        return result
    }

    public static func disjuncts(_ expr: Expr) throws -> [Expr] {
        let ptr = try CSupport.handle(expr)
        var count = 0
        let items = sym_disjuncts(ptr, &count)
        try CSupport.checkStatus()
        guard let items = items else {
            throw SymError(status: .internalError,
                           message: "SymC++ returned a null disjuncts array")
        }
        defer { symcpp_swift_expr_array_free_shell(items) }
        var result: [Expr] = []
        result.reserveCapacity(count)
        for index in 0..<count {
            guard let item = items[index] else {
                throw SymError(status: .internalError,
                               message: "SymC++ returned a null disjunct handle")
            }
            result.append(Expr(ptr: item))
        }
        return result
    }

    public static func termToInteger(_ bits: String?) throws -> Int64 {
        guard let bits = bits else {
            throw SymError(status: .invalidArgument, message: "bits is nil")
        }
        let value = bits.withCString { sym_term_to_integer($0) }
        return try CSupport.numberFromC(value)
    }

    public static func integerToTerm(_ value: Int64, bits: Int) throws -> [Int] {
        guard bits >= 0, let count = Int(exactly: bits) else {
            throw SymError(status: .invalidArgument, message: "invalid bit count")
        }
        var length = 0
        guard let raw = sym_integer_to_term(value, count, &length) else {
            try CSupport.checkStatus()
            throw SymError(status: .internalError,
                           message: "SymC++ returned a null integer_to_term array")
        }
        defer { sym_ints_free(raw) }
        try CSupport.checkStatus()
        return Array(UnsafeBufferPointer(start: raw, count: length)).map { Int($0) }
    }
}
