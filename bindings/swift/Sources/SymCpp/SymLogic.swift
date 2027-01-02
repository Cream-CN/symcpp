import CSymCpp

extension Sym {
    // MARK: - Boolean constants and connectives

    public static func booleanTrue() throws -> Expr {
        try CSupport.wrap(sym_boolean_true())
    }

    public static func booleanFalse() throws -> Expr {
        try CSupport.wrap(sym_boolean_false())
    }

    public static func asBoolean(_ expr: Expr) throws -> Expr {
        try CSupport.wrap(sym_as_boolean(try CSupport.handle(expr)))
    }

    public static func logicalNot(_ expr: Expr) throws -> Expr {
        try CSupport.wrap(sym_not(try CSupport.handle(expr)))
    }

    private typealias NaryLogicFn = (UnsafePointer<OpaquePointer?>?, Int) -> OpaquePointer?

    private static func naryLogic(_ exprs: [Expr], _ fn: NaryLogicFn) throws -> Expr {
        let raw = try rawHandles(exprs)
        return try CSupport.wrap(fn(raw, raw.count))
    }

    public static func logicalAnd(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_and($0, $1) })
    }

    public static func logicalAnd(_ exprs: Expr...) throws -> Expr {
        try logicalAnd(Array(exprs))
    }

    public static func logicalOr(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_or($0, $1) })
    }

    public static func logicalOr(_ exprs: Expr...) throws -> Expr {
        try logicalOr(Array(exprs))
    }

    public static func logicalXor(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_xor($0, $1) })
    }

    public static func logicalXor(_ exprs: Expr...) throws -> Expr {
        try logicalXor(Array(exprs))
    }

    public static func logicalNand(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_nand($0, $1) })
    }

    public static func logicalNand(_ exprs: Expr...) throws -> Expr {
        try logicalNand(Array(exprs))
    }

    public static func logicalNor(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_nor($0, $1) })
    }

    public static func logicalNor(_ exprs: Expr...) throws -> Expr {
        try logicalNor(Array(exprs))
    }

    public static func logicalXnor(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_xnor($0, $1) })
    }

    public static func logicalXnor(_ exprs: Expr...) throws -> Expr {
        try logicalXnor(Array(exprs))
    }

    public static func logicalExclusive(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_exclusive($0, $1) })
    }

    public static func logicalExclusive(_ exprs: Expr...) throws -> Expr {
        try logicalExclusive(Array(exprs))
    }

    public static func implies(_ a: Expr, _ b: Expr) throws -> Expr {
        try CSupport.wrap(sym_implies(try CSupport.handle(a), try CSupport.handle(b)))
    }

    public static func equivalent(_ exprs: [Expr]) throws -> Expr {
        try naryLogic(exprs, { sym_equivalent($0, $1) })
    }

    public static func equivalent(_ exprs: Expr...) throws -> Expr {
        try equivalent(Array(exprs))
    }

    public static func ite(_ condition: Expr, _ trueBranch: Expr, _ falseBranch: Expr) throws -> Expr {
        try CSupport.wrap(sym_ite(try CSupport.handle(condition),
                                  try CSupport.handle(trueBranch),
                                  try CSupport.handle(falseBranch)))
    }

    // MARK: - Predicates

    public static func isLiteral(_ expr: Expr) throws -> Bool {
        try CSupport.boolFromC(sym_is_literal(try CSupport.handle(expr)))
    }

    public static func isNnf(_ expr: Expr, simplify: Bool = true) throws -> Bool {
        try CSupport.boolFromC(sym_is_nnf(try CSupport.handle(expr), CSupport.flag(simplify)))
    }

    public static func isCnf(_ expr: Expr) throws -> Bool {
        try CSupport.boolFromC(sym_is_cnf(try CSupport.handle(expr)))
    }

    public static func isDnf(_ expr: Expr) throws -> Bool {
        try CSupport.boolFromC(sym_is_dnf(try CSupport.handle(expr)))
    }

    public static func isAnf(_ expr: Expr) throws -> Bool {
        try CSupport.boolFromC(sym_is_anf(try CSupport.handle(expr)))
    }

    // MARK: - Conversions

    public static func toNnf(_ expr: Expr, simplify: Bool = true, form: String? = nil) throws -> Expr {
        let ptr = try CSupport.handle(expr)
        return try CSupport.withOptionalCString(form) { formPtr in
            try CSupport.wrap(sym_to_nnf(ptr, CSupport.flag(simplify), formPtr))
        }
    }

    public static func toCnf(_ expr: Expr, simplify: Bool = false, force: Bool = false) throws -> Expr {
        try CSupport.wrap(sym_to_cnf(try CSupport.handle(expr),
                                     CSupport.flag(simplify), CSupport.flag(force)))
    }

    public static func toDnf(_ expr: Expr, simplify: Bool = false, force: Bool = false) throws -> Expr {
        try CSupport.wrap(sym_to_dnf(try CSupport.handle(expr),
                                     CSupport.flag(simplify), CSupport.flag(force)))
    }

    public static func toAnf(_ expr: Expr, deep: Bool = true) throws -> Expr {
        try CSupport.wrap(sym_to_anf(try CSupport.handle(expr), CSupport.flag(deep)))
    }

    public static func eliminateImplications(_ expr: Expr, form: String? = nil) throws -> Expr {
        let ptr = try CSupport.handle(expr)
        return try CSupport.withOptionalCString(form) { formPtr in
            try CSupport.wrap(sym_eliminate_implications(ptr, formPtr))
        }
    }

    public static func simplifyLogic(_ expr: Expr, form: String? = nil, deep: Bool = true,
                                     force: Bool = false, dontcare: Expr? = nil) throws -> Expr {
        let ptr = try CSupport.handle(expr)
        let dontcarePtr: OpaquePointer? = try dontcare.map { try CSupport.handle($0) }
        return try CSupport.withOptionalCString(form) { formPtr in
            try CSupport.wrap(sym_simplify_logic(ptr, formPtr, CSupport.flag(deep),
                                                 CSupport.flag(force), dontcarePtr))
        }
    }

    public static func gateInputCount(_ expr: Expr) throws -> Int64 {
        try CSupport.numberFromC(sym_gateinputcount(try CSupport.handle(expr)))
    }
}
