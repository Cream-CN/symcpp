import CSymCpp

/// Owned immutable SymC++ expression handle.
///
/// `close()` releases the underlying C ABI handle immediately and is
/// idempotent; `deinit` provides a deterministic ARC fallback. Instances are
/// not thread-safe.
public final class Expr: CustomStringConvertible {
    internal var raw: OpaquePointer?

    internal init(ptr: OpaquePointer) {
        self.raw = ptr
    }

    deinit {
        close()
    }

    /// Release the underlying expression handle now. Safe to call repeatedly.
    public func close() {
        if let ptr = raw {
            raw = nil
            sym_expr_free(ptr)
        }
    }

    public var isClosed: Bool {
        raw == nil
    }

    /// The C++ `str()` printer.
    public func str() throws -> String {
        try Sym.str(self)
    }

    /// The C++ `srepr()` printer.
    public func srepr() throws -> String {
        try Sym.srepr(self)
    }

    /// The C++ LaTeX printer.
    public func latex() throws -> String {
        try Sym.latex(self)
    }

    /// Numeric evaluation to `digits` decimal digits.
    public func evalf(_ digits: Int = 15) throws -> Expr {
        try Sym.evalf(self, digits: digits)
    }

    public func expand() throws -> Expr {
        try Sym.expand(self)
    }

    public func expandWithOptions(_ options: ExpandOptions? = nil) throws -> Expr {
        try Sym.expandWithOptions(self, options)
    }

    public func expandMul(_ deep: Bool = true) throws -> Expr {
        try Sym.expandMul(self, deep: deep)
    }

    public func expandMultinomial(_ deep: Bool = true) throws -> Expr {
        try Sym.expandMultinomial(self, deep: deep)
    }

    public func expandLog(_ deep: Bool = true, force: Bool = false, factor: Bool = false) throws -> Expr {
        try Sym.expandLog(self, deep: deep, force: force, factor: factor)
    }

    public func expandPowerBase(_ deep: Bool = true, force: Bool = false) throws -> Expr {
        try Sym.expandPowerBase(self, deep: deep, force: force)
    }

    public func expandPowerExp(_ deep: Bool = true) throws -> Expr {
        try Sym.expandPowerExp(self, deep: deep)
    }

    public func expandFunc(_ deep: Bool = true) throws -> Expr {
        try Sym.expandFunc(self, deep: deep)
    }

    public func assumption(_ fact: String?) throws -> TriState {
        try Sym.assumption(self, fact: fact)
    }

    /// Matches Java's `toString()`: `<error>` after the handle is closed.
    public var description: String {
        (try? str()) ?? "<error>"
    }
}
