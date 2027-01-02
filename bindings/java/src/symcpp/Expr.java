package symcpp;

/**
 * Owned expression handle.  {@link #close()} releases the underlying C ABI
 * handle deterministically; a finalizer is kept as a fallback.  Instances are
 * not thread-safe.
 */
public final class Expr implements AutoCloseable {
    private long handle;

    Expr(long handle) {
        this.handle = handle;
        if (this.handle == 0L) {
            throw new SymError(SymStatus.INTERNAL, "SymC++ returned a null expression");
        }
    }

    long requireHandle() {
        long current = handle;
        if (current == 0L) {
            throw new SymError(SymStatus.INVALID_ARGUMENT, "expression is closed");
        }
        return current;
    }

    /** Release the underlying C expression now. Safe to call repeatedly. */
    @Override
    public void close() {
        long current = handle;
        if (current != 0L) {
            handle = 0L;
            Native.exprFree(current);
        }
    }

    @SuppressWarnings("deprecation")
    @Override
    protected void finalize() {
        try {
            close();
        } catch (Throwable ignored) {
            // Finalizers must never propagate exceptions.
        }
    }

    public boolean isClosed() {
        return handle == 0L;
    }

    public String str() {
        return Core.takeString(Native.str(Core.handle(this)));
    }

    public String srepr() {
        return Core.takeString(Native.srepr(Core.handle(this)));
    }

    public String latex() {
        return Core.takeString(Native.latex(Core.handle(this)));
    }

    @Override
    public String toString() {
        try {
            return str();
        } catch (RuntimeException ex) {
            return "<error>";
        }
    }

    public Expr evalf() {
        return evalf(15);
    }

    public Expr evalf(int digits) {
        return Sym.evalf(this, digits);
    }

    public Expr expand() {
        return Sym.expand(this);
    }

    public Expr expandWithOptions() {
        return Sym.expandWithOptions(this);
    }

    public Expr expandWithOptions(ExpandOptions options) {
        return Sym.expandWithOptions(this, options);
    }

    public Expr expandMul(boolean deep) {
        return Sym.expandMul(this, deep);
    }

    public Expr expandMul() {
        return Sym.expandMul(this);
    }

    public Expr expandMultinomial(boolean deep) {
        return Sym.expandMultinomial(this, deep);
    }

    public Expr expandMultinomial() {
        return Sym.expandMultinomial(this);
    }

    public Expr expandLog(boolean deep, boolean force, boolean factor) {
        return Sym.expandLog(this, deep, force, factor);
    }

    public Expr expandLog() {
        return Sym.expandLog(this);
    }

    public Expr expandPowerBase(boolean deep, boolean force) {
        return Sym.expandPowerBase(this, deep, force);
    }

    public Expr expandPowerBase() {
        return Sym.expandPowerBase(this);
    }

    public Expr expandPowerExp(boolean deep) {
        return Sym.expandPowerExp(this, deep);
    }

    public Expr expandPowerExp() {
        return Sym.expandPowerExp(this);
    }

    public Expr expandFunc(boolean deep) {
        return Sym.expandFunc(this, deep);
    }

    public Expr expandFunc() {
        return Sym.expandFunc(this);
    }

    public TriState assumption(String fact) {
        return Sym.assumption(this, fact);
    }
}
