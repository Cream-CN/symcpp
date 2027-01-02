package symcpp;

import java.nio.charset.StandardCharsets;

final class Core {
    private Core() {
    }

    static byte[] utf8(String value) {
        if (value == null) {
            return null;
        }
        return value.getBytes(StandardCharsets.UTF_8);
    }

    static String fromUtf8(byte[] value) {
        return new String(value, StandardCharsets.UTF_8);
    }

    static SymStatus lastStatus() {
        return SymStatus.fromCode(Native.lastStatus());
    }

    static String statusMessage(SymStatus status) {
        byte[] message = Native.statusMessage(status.code());
        return message == null ? "" : fromUtf8(message);
    }

    static void checkStatus() {
        SymStatus status = lastStatus();
        if (status != SymStatus.OK) {
            throw new SymError(status, statusMessage(status));
        }
    }

    static long handle(Expr expr) {
        if (expr == null) {
            throw new SymError(SymStatus.INVALID_ARGUMENT, "expression is null");
        }
        return expr.requireHandle();
    }

    static Expr wrap(long handle) {
        SymStatus status = lastStatus();
        if (status != SymStatus.OK) {
            if (handle != 0L) {
                Native.exprFree(handle);
            }
            throw new SymError(status, statusMessage(status));
        }
        if (handle == 0L) {
            throw new SymError(SymStatus.INTERNAL, "SymC++ returned a null expression");
        }
        return new Expr(handle);
    }

    static String takeString(byte[] bytes) {
        checkStatus();
        if (bytes == null) {
            throw new SymError(SymStatus.INTERNAL, "SymC++ returned a null string");
        }
        return fromUtf8(bytes);
    }

    static int flag(boolean value) {
        return value ? 1 : 0;
    }

    static boolean boolFromC(int value) {
        checkStatus();
        if (value < 0) {
            throw new SymError(SymStatus.INVALID_ARGUMENT, "invalid boolean predicate input");
        }
        return value != 0;
    }

    static long numberFromC(long value) {
        checkStatus();
        return value;
    }
}
