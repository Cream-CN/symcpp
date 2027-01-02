import CSymCpp
import Foundation

/// Status code reported by the SymC++ C ABI (`sym_status_t`).
public enum SymStatus: Int32, Sendable, Equatable {
    case ok = 0
    case invalidArgument = 1
    case domain = 2
    case outOfMemory = 3
    case notImplemented = 4
    case internalError = 5
}

/// Error thrown when a SymC++ C ABI call fails.
public struct SymError: Error, Equatable, CustomStringConvertible, LocalizedError, Sendable {
    public let status: SymStatus
    public let message: String

    public init(status: SymStatus, message: String) {
        self.status = status
        self.message = message
    }

    public var description: String {
        "SymError(status: \(status), message: \(message))"
    }

    public var errorDescription: String? {
        "SymC++ error \(status.rawValue): \(message)"
    }
}

/// Three-valued result of an assumption query.
public enum TriState: Int32, Sendable, Equatable {
    case unknown = -1
    case no = 0
    case yes = 1
}

/// Bit flags accepted by `Sym.parseExprEx(_:flags:)`.
public struct ParseFlags: OptionSet, Sendable, Equatable {
    public let rawValue: UInt32

    public init(rawValue: UInt32) {
        self.rawValue = rawValue
    }

    public static let none = ParseFlags([])
    public static let implicit = ParseFlags(rawValue: 1)
    public static let convertXor = ParseFlags(rawValue: 2)
    public static let rational = ParseFlags(rawValue: 4)
}

/// One prime factor and its exponent, as returned by `Sym.factorInt(_:)`.
public struct Factor: Equatable, Hashable, CustomStringConvertible, Sendable {
    public let prime: Int64
    public let exponent: Int64

    public init(prime: Int64, exponent: Int64) {
        self.prime = prime
        self.exponent = exponent
    }

    public var description: String {
        "\(prime)^\(exponent)"
    }
}

/// Result of `Sym.crt(...)` / `Sym.solveCongruence(...)`.
public struct CrtResult: Equatable, CustomStringConvertible, Sendable {
    public let found: Bool
    public let residue: Int64
    public let modulus: Int64

    public init(found: Bool, residue: Int64 = 0, modulus: Int64 = 0) {
        self.found = found
        self.residue = found ? residue : 0
        self.modulus = found ? modulus : 0
    }

    public var description: String {
        found ? "CrtResult[\(residue) mod \(modulus)]" : "CrtResult[none]"
    }
}

/// Swift counterpart of `sym_expand_options_t`.
///
/// Defaults mirror SymPy's `expand()` hints: `deep`, `powerBase`, `powerExp`,
/// `mul`, `log`, `multinomial` and `basic` are enabled; the remaining hints
/// and modulus are disabled.
public struct ExpandOptions: Equatable, Sendable {
    public var deep = true
    public var powerBase = true
    public var powerExp = true
    public var mul = true
    public var log = true
    public var multinomial = true
    public var basic = true
    public var function = false
    public var force = false
    public var factor = false
    public var exact = false
    public var frac = false
    public var numer = false
    public var denom = false
    public var hasModulus = false
    public var modulus: Int64 = 0

    public init() {}

    /// Return a copy with modulus expansion enabled.
    public func withModulus(_ value: Int64) -> ExpandOptions {
        var copy = self
        copy.hasModulus = true
        copy.modulus = value
        return copy
    }

    internal func toC() -> sym_expand_options_t {
        var options = sym_expand_options_t()
        options.deep = deep ? 1 : 0
        options.power_base = powerBase ? 1 : 0
        options.power_exp = powerExp ? 1 : 0
        options.mul = mul ? 1 : 0
        options.log = log ? 1 : 0
        options.multinomial = multinomial ? 1 : 0
        options.basic = basic ? 1 : 0
        options.func = function ? 1 : 0
        options.force = force ? 1 : 0
        options.factor = factor ? 1 : 0
        options.exact = exact ? 1 : 0
        options.frac = frac ? 1 : 0
        options.numer = numer ? 1 : 0
        options.denom = denom ? 1 : 0
        options.has_modulus = hasModulus ? 1 : 0
        options.modulus = modulus
        return options
    }
}
