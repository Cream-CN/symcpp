package symcpp;

/**
 * Java wrapper around the SymC++ C ABI ({@code libsymcpp_c}).  All static
 * methods are safe to call from a single thread; SymC++ itself does not
 * provide internal synchronization.
 */
public final class Sym {
    private Sym() {
    }

    private interface NaryCall {
        long call(long[] handles);
    }

    private static Expr nary(Expr[] exprs, NaryCall call) {
        if (exprs == null) {
            throw new SymError(SymStatus.INVALID_ARGUMENT, "argument array is null");
        }
        long[] handles = new long[exprs.length];
        for (int i = 0; i < exprs.length; ++i) {
            handles[i] = Core.handle(exprs[i]);
        }
        return Core.wrap(call.call(handles));
    }

    // ---------- constructors and arithmetic ----------

    public static Expr symbol(String name) {
        return Core.wrap(Native.symbol(Core.utf8(name)));
    }

    public static Expr integer(long value) {
        return Core.wrap(Native.integer(value));
    }

    public static Expr rational(long numerator, long denominator) {
        return Core.wrap(Native.rational(numerator, denominator));
    }

    public static Expr imaginaryUnit() {
        return Core.wrap(Native.imaginaryUnit());
    }

    public static Expr exp1() {
        return Core.wrap(Native.exp1());
    }

    public static Expr pi() {
        return Core.wrap(Native.pi());
    }

    public static Expr zoo() {
        return Core.wrap(Native.zoo());
    }

    public static Expr exp(Expr arg) {
        return Core.wrap(Native.exp(Core.handle(arg)));
    }

    public static Expr log(Expr arg) {
        return Core.wrap(Native.log(Core.handle(arg)));
    }

    public static Expr factorial(Expr n) {
        return Core.wrap(Native.factorial(Core.handle(n)));
    }

    public static Expr subfactorial(Expr arg) {
        return Core.wrap(Native.subfactorial(Core.handle(arg)));
    }

    public static Expr factorial2(Expr arg) {
        return Core.wrap(Native.factorial2(Core.handle(arg)));
    }

    public static Expr risingFactorial(Expr x, Expr k) {
        return Core.wrap(Native.risingFactorial(Core.handle(x), Core.handle(k)));
    }

    public static Expr fallingFactorial(Expr x, Expr k) {
        return Core.wrap(Native.fallingFactorial(Core.handle(x), Core.handle(k)));
    }

    public static Expr binomial(Expr n, Expr k) {
        return Core.wrap(Native.binomial(Core.handle(n), Core.handle(k)));
    }

    public static Expr add(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.add(handles);
            }
        });
    }

    public static Expr mul(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.mul(handles);
            }
        });
    }

    public static Expr pow(Expr base, Expr exponent) {
        return Core.wrap(Native.pow(Core.handle(base), Core.handle(exponent)));
    }

    public static Expr neg(Expr expr) {
        // The C ABI does not consume its input handles; release the temporary
        // integer(-1) deterministically instead of relying on the finalizer.
        try (Expr minusOne = integer(-1)) {
            return mul(minusOne, expr);
        }
    }

    public static Expr sub(Expr a, Expr b) {
        try (Expr minusOne = integer(-1);
             Expr negB = mul(minusOne, b)) {
            return add(a, negB);
        }
    }

    public static Expr divide(Expr a, Expr b) {
        try (Expr minusOne = integer(-1);
             Expr inverse = pow(b, minusOne)) {
            return mul(a, inverse);
        }
    }

    // ---------- parsing, printing, evaluation ----------

    public static String str(Expr expr) {
        return Core.takeString(Native.str(Core.handle(expr)));
    }

    public static String srepr(Expr expr) {
        return Core.takeString(Native.srepr(Core.handle(expr)));
    }

    public static String latex(Expr expr) {
        return Core.takeString(Native.latex(Core.handle(expr)));
    }

    public static Expr sympify(String text) {
        return Core.wrap(Native.sympify(Core.utf8(text)));
    }

    public static Expr parseExpr(String text) {
        return Core.wrap(Native.parseExpr(Core.utf8(text)));
    }

    public static Expr parseExprEx(String text) {
        return parseExprEx(text, ParseFlags.NONE);
    }

    public static Expr parseExprEx(String text, int flags) {
        return Core.wrap(Native.parseExprEx(Core.utf8(text), flags));
    }

    public static Expr evalf(Expr expr) {
        return evalf(expr, 15);
    }

    public static Expr evalf(Expr expr, int digits) {
        return Core.wrap(Native.evalf(Core.handle(expr), digits));
    }

    // ---------- expansion ----------

    public static ExpandOptions defaultExpandOptions() {
        return new ExpandOptions();
    }

    public static ExpandOptions withModulus(ExpandOptions options, long modulus) {
        if (options == null) {
            throw new SymError(SymStatus.INVALID_ARGUMENT, "options is null");
        }
        ExpandOptions copy = options.copy();
        copy.setHasModulus(true);
        copy.setModulus(modulus);
        return copy;
    }

    public static Expr expand(Expr expr) {
        return Core.wrap(Native.expand(Core.handle(expr)));
    }

    public static Expr expandWithOptions(Expr expr) {
        return expandWithOptions(expr, new ExpandOptions());
    }

    public static Expr expandWithOptions(Expr expr, ExpandOptions options) {
        if (options == null) {
            options = new ExpandOptions();
        }
        return Core.wrap(Native.expandWithOptions(
            Core.handle(expr), options.toFlags(), options.getModulus()));
    }

    public static Expr expandMul(Expr expr) {
        return expandMul(expr, true);
    }

    public static Expr expandMul(Expr expr, boolean deep) {
        return Core.wrap(Native.expandMul(Core.handle(expr), Core.flag(deep)));
    }

    public static Expr expandMultinomial(Expr expr) {
        return expandMultinomial(expr, true);
    }

    public static Expr expandMultinomial(Expr expr, boolean deep) {
        return Core.wrap(Native.expandMultinomial(Core.handle(expr), Core.flag(deep)));
    }

    public static Expr expandLog(Expr expr) {
        return expandLog(expr, true, false, false);
    }

    public static Expr expandLog(Expr expr, boolean deep, boolean force, boolean factor) {
        return Core.wrap(Native.expandLog(
            Core.handle(expr), Core.flag(deep), Core.flag(force), Core.flag(factor)));
    }

    public static Expr expandPowerBase(Expr expr) {
        return expandPowerBase(expr, true, false);
    }

    public static Expr expandPowerBase(Expr expr, boolean deep, boolean force) {
        return Core.wrap(Native.expandPowerBase(
            Core.handle(expr), Core.flag(deep), Core.flag(force)));
    }

    public static Expr expandPowerExp(Expr expr) {
        return expandPowerExp(expr, true);
    }

    public static Expr expandPowerExp(Expr expr, boolean deep) {
        return Core.wrap(Native.expandPowerExp(Core.handle(expr), Core.flag(deep)));
    }

    public static Expr expandFunc(Expr expr) {
        return expandFunc(expr, true);
    }

    public static Expr expandFunc(Expr expr, boolean deep) {
        return Core.wrap(Native.expandFunc(Core.handle(expr), Core.flag(deep)));
    }

    // ---------- assumptions ----------

    public static TriState assumption(Expr expr, String fact) {
        int result = Native.assumption(Core.handle(expr), Core.utf8(fact));
        Core.checkStatus();
        if (result == 1) {
            return TriState.YES;
        }
        if (result == 0) {
            return TriState.NO;
        }
        if (result == -1) {
            return TriState.UNKNOWN;
        }
        throw new SymError(SymStatus.INTERNAL, "unexpected assumption result: " + result);
    }

    // ---------- boolean logic ----------

    public static Expr booleanTrue() {
        return Core.wrap(Native.booleanTrue());
    }

    public static Expr booleanFalse() {
        return Core.wrap(Native.booleanFalse());
    }

    public static Expr asBoolean(Expr expr) {
        return Core.wrap(Native.asBoolean(Core.handle(expr)));
    }

    public static Expr logicalNot(Expr expr) {
        return Core.wrap(Native.logicalNot(Core.handle(expr)));
    }

    public static Expr logicalAnd(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.logicalAnd(handles);
            }
        });
    }

    public static Expr logicalOr(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.logicalOr(handles);
            }
        });
    }

    public static Expr logicalXor(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.logicalXor(handles);
            }
        });
    }

    public static Expr logicalNand(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.logicalNand(handles);
            }
        });
    }

    public static Expr logicalNor(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.logicalNor(handles);
            }
        });
    }

    public static Expr logicalXnor(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.logicalXnor(handles);
            }
        });
    }

    public static Expr logicalExclusive(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.logicalExclusive(handles);
            }
        });
    }

    public static Expr implies(Expr a, Expr b) {
        return Core.wrap(Native.implies(Core.handle(a), Core.handle(b)));
    }

    public static Expr equivalent(Expr... exprs) {
        return nary(exprs, new NaryCall() {
            @Override
            public long call(long[] handles) {
                return Native.equivalent(handles);
            }
        });
    }

    public static Expr ite(Expr condition, Expr trueBranch, Expr falseBranch) {
        return Core.wrap(Native.ite(
            Core.handle(condition), Core.handle(trueBranch), Core.handle(falseBranch)));
    }

    public static boolean isLiteral(Expr expr) {
        return Core.boolFromC(Native.isLiteral(Core.handle(expr)));
    }

    public static boolean isNnf(Expr expr) {
        return isNnf(expr, true);
    }

    public static boolean isNnf(Expr expr, boolean simplify) {
        return Core.boolFromC(Native.isNnf(Core.handle(expr), Core.flag(simplify)));
    }

    public static boolean isCnf(Expr expr) {
        return Core.boolFromC(Native.isCnf(Core.handle(expr)));
    }

    public static boolean isDnf(Expr expr) {
        return Core.boolFromC(Native.isDnf(Core.handle(expr)));
    }

    public static boolean isAnf(Expr expr) {
        return Core.boolFromC(Native.isAnf(Core.handle(expr)));
    }

    public static Expr toNnf(Expr expr) {
        return toNnf(expr, true, null);
    }

    public static Expr toNnf(Expr expr, boolean simplify, String form) {
        return Core.wrap(Native.toNnf(
            Core.handle(expr), Core.flag(simplify), Core.utf8(form)));
    }

    public static Expr toCnf(Expr expr) {
        return toCnf(expr, false, false);
    }

    public static Expr toCnf(Expr expr, boolean simplify, boolean force) {
        return Core.wrap(Native.toCnf(
            Core.handle(expr), Core.flag(simplify), Core.flag(force)));
    }

    public static Expr toDnf(Expr expr) {
        return toDnf(expr, false, false);
    }

    public static Expr toDnf(Expr expr, boolean simplify, boolean force) {
        return Core.wrap(Native.toDnf(
            Core.handle(expr), Core.flag(simplify), Core.flag(force)));
    }

    public static Expr toAnf(Expr expr) {
        return toAnf(expr, true);
    }

    public static Expr toAnf(Expr expr, boolean deep) {
        return Core.wrap(Native.toAnf(Core.handle(expr), Core.flag(deep)));
    }

    public static Expr eliminateImplications(Expr expr) {
        return eliminateImplications(expr, null);
    }

    public static Expr eliminateImplications(Expr expr, String form) {
        return Core.wrap(Native.eliminateImplications(Core.handle(expr), Core.utf8(form)));
    }

    public static Expr simplifyLogic(Expr expr) {
        return simplifyLogic(expr, null, true, false, null);
    }

    public static Expr simplifyLogic(Expr expr, String form, boolean deep, boolean force, Expr dontcare) {
        long dontcareHandle = dontcare == null ? 0L : Core.handle(dontcare);
        return Core.wrap(Native.simplifyLogic(
            Core.handle(expr), Core.utf8(form), Core.flag(deep), Core.flag(force), dontcareHandle));
    }

    public static long gateInputCount(Expr expr) {
        return Core.numberFromC(Native.gateInputCount(Core.handle(expr)));
    }

    // ---------- number theory ----------

    public static long prime(long n) {
        return Core.numberFromC(Native.prime(n));
    }

    public static long primePi(long n) {
        return Core.numberFromC(Native.primePi(n));
    }

    public static long nextPrime(long n) {
        return nextPrime(n, 1);
    }

    public static long nextPrime(long n, long ith) {
        return Core.numberFromC(Native.nextPrime(n, ith));
    }

    public static long prevPrime(long n) {
        return Core.numberFromC(Native.prevPrime(n));
    }

    public static long primorial(long n) {
        return primorial(n, true);
    }

    public static long primorial(long n, boolean nth) {
        return Core.numberFromC(Native.primorial(n, Core.flag(nth)));
    }

    public static boolean isPrime(long n) {
        return Core.boolFromC(Native.isPrime(n));
    }

    public static Factor[] factorInt(long n) {
        long[] flat = Native.factorInt(n);
        Core.checkStatus();
        if (flat == null || flat.length < 1) {
            throw new SymError(SymStatus.INTERNAL, "factorint failed");
        }
        long count = flat[0];
        if (count < 0 || count > Integer.MAX_VALUE || count > (flat.length - 1) / 2) {
            throw new SymError(SymStatus.INTERNAL, "factorint returned an invalid array");
        }
        Factor[] result = new Factor[(int) count];
        for (int i = 0; i < result.length; ++i) {
            result[i] = new Factor(flat[1 + 2 * i], flat[2 + 2 * i]);
        }
        return result;
    }

    public static long[] divisors(long n) {
        long[] result = Native.divisors(n);
        Core.checkStatus();
        if (result == null) {
            throw new SymError(SymStatus.INTERNAL, "divisors failed");
        }
        return result;
    }

    public static long totient(long n) {
        return Core.numberFromC(Native.totient(n));
    }

    public static long mobius(long n) {
        return Core.numberFromC(Native.mobius(n));
    }

    public static long symmetricResidue(long a, long m) {
        return Core.numberFromC(Native.symmetricResidue(a, m));
    }

    public static CrtResult crt(long[] moduli, long[] residues) {
        return crt(moduli, residues, false, true);
    }

    public static CrtResult crt(long[] moduli, long[] residues, boolean symmetric, boolean check) {
        if (moduli == null || residues == null) {
            throw new SymError(SymStatus.INVALID_ARGUMENT, "moduli and residues must not be null");
        }
        if (moduli.length != residues.length) {
            throw new SymError(SymStatus.INVALID_ARGUMENT, "moduli and residues must have the same length");
        }
        long[] raw = Native.crt(moduli, residues, Core.flag(symmetric), Core.flag(check));
        Core.checkStatus();
        if (raw == null || raw.length < 3) {
            throw new SymError(SymStatus.INTERNAL, "crt failed");
        }
        boolean found = raw[0] != 0;
        return new CrtResult(found, found ? raw[1] : 0, found ? raw[2] : 0);
    }

    public static long legendreSymbol(long a, long p) {
        return Core.numberFromC(Native.legendreSymbol(a, p));
    }

    public static long jacobiSymbol(long m, long n) {
        return Core.numberFromC(Native.jacobiSymbol(m, n));
    }
}
