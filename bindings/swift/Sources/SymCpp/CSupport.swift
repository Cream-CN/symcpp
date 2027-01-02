import CSymCpp

enum CSupport {
    static func status(from raw: sym_status) -> SymStatus {
        switch raw {
        case SYM_OK:
            return .ok
        case SYM_ERR_INVALID_ARGUMENT:
            return .invalidArgument
        case SYM_ERR_DOMAIN:
            return .domain
        case SYM_ERR_OUT_OF_MEMORY:
            return .outOfMemory
        case SYM_ERR_NOT_IMPLEMENTED:
            return .notImplemented
        case SYM_ERR_INTERNAL:
            return .internalError
        default:
            return .internalError
        }
    }

    static func lastError() -> SymError {
        let raw = sym_last_status()
        let status = status(from: raw)
        if let ptr = sym_status_message(raw) {
            return SymError(status: status, message: String(cString: ptr))
        }
        return SymError(status: status, message: "")
    }

    static func checkStatus() throws {
        let raw = sym_last_status()
        if raw != SYM_OK {
            throw lastError()
        }
    }

    static func flag(_ value: Bool) -> Int32 {
        value ? 1 : 0
    }

    static func handle(_ expr: Expr) throws -> OpaquePointer {
        if expr.isClosed {
            throw SymError(status: .invalidArgument, message: "expression is closed")
        }
        guard let ptr = expr.raw else {
            throw SymError(status: .invalidArgument, message: "expression is closed")
        }
        return ptr
    }

    static func wrap(_ ptr: OpaquePointer?) throws -> Expr {
        let raw = sym_last_status()
        if raw != SYM_OK {
            if let ptr = ptr {
                sym_expr_free(ptr)
            }
            throw lastError()
        }
        guard let ptr = ptr else {
            throw SymError(status: .internalError,
                           message: "SymC++ returned a null expression")
        }
        return Expr(ptr: ptr)
    }

    static func takeString(_ ptr: UnsafeMutablePointer<CChar>?) throws -> String {
        if let ptr = ptr {
            defer { sym_string_free(ptr) }
            try checkStatus()
            return String(cString: ptr)
        }
        try checkStatus()
        throw SymError(status: .internalError,
                       message: "SymC++ returned a null string")
    }

    static func boolFromC(_ value: Int32) throws -> Bool {
        try checkStatus()
        if value < 0 {
            throw SymError(status: .invalidArgument,
                           message: "invalid boolean predicate input")
        }
        return value != 0
    }

    static func numberFromC(_ value: Int64) throws -> Int64 {
        try checkStatus()
        return value
    }

    static func withOptionalCString<T>(_ value: String?,
                                       _ body: (UnsafePointer<CChar>?) throws -> T) rethrows -> T {
        if let value = value {
            return try value.withCString { try body($0) }
        }
        return try body(nil)
    }
}
