package symcpp;

/**
 * JNI bridge to the SymC++ C ABI (libsymcpp_c).  All methods are implemented
 * by the {@code symcpp_java} native library built from
 * {@code native/symcpp_java.c}.  Strings cross the boundary as raw UTF-8 byte
 * arrays so the Java side controls encoding and decoding.
 */
final class Native {
    static {
        String explicitPath = System.getProperty("symcpp.java.library");
        if (explicitPath != null && !explicitPath.isEmpty()) {
            System.load(explicitPath);
        } else {
            System.loadLibrary("symcpp_java");
        }
    }

    private Native() {
    }

    static native int lastStatus();

    static native byte[] statusMessage(int status);

    static native void exprFree(long handle);

    static native long symbol(byte[] name);

    static native long integer(long value);

    static native long rational(long numerator, long denominator);

    static native long imaginaryUnit();

    static native long exp1();

    static native long pi();

    static native long zoo();

    static native long exp(long expr);

    static native long log(long expr);

    static native long factorial(long expr);

    static native long subfactorial(long expr);

    static native long factorial2(long expr);

    static native long risingFactorial(long x, long k);

    static native long fallingFactorial(long x, long k);

    static native long binomial(long n, long k);

    static native long add(long[] handles);

    static native long mul(long[] handles);

    static native long pow(long base, long exponent);

    static native long evalf(long expr, int digits);

    static native byte[] str(long expr);

    static native byte[] srepr(long expr);

    static native byte[] latex(long expr);

    static native long sympify(byte[] text);

    static native long parseExpr(byte[] text);

    static native long parseExprEx(byte[] text, int flags);

    static native long expand(long expr);

    static native long expandWithOptions(long expr, int[] flags, long modulus);

    static native long expandMul(long expr, int deep);

    static native long expandMultinomial(long expr, int deep);

    static native long expandLog(long expr, int deep, int force, int factor);

    static native long expandPowerBase(long expr, int deep, int force);

    static native long expandPowerExp(long expr, int deep);

    static native long expandFunc(long expr, int deep);

    static native int assumption(long expr, byte[] fact);

    static native long booleanTrue();

    static native long booleanFalse();

    static native long asBoolean(long expr);

    static native long logicalNot(long expr);

    static native long logicalAnd(long[] handles);

    static native long logicalOr(long[] handles);

    static native long logicalXor(long[] handles);

    static native long logicalNand(long[] handles);

    static native long logicalNor(long[] handles);

    static native long logicalXnor(long[] handles);

    static native long logicalExclusive(long[] handles);

    static native long implies(long a, long b);

    static native long equivalent(long[] handles);

    static native long ite(long condition, long trueBranch, long falseBranch);

    static native int isLiteral(long expr);

    static native int isNnf(long expr, int simplify);

    static native int isCnf(long expr);

    static native int isDnf(long expr);

    static native int isAnf(long expr);

    static native long toNnf(long expr, int simplify, byte[] form);

    static native long toCnf(long expr, int simplify, int force);

    static native long toDnf(long expr, int simplify, int force);

    static native long toAnf(long expr, int deep);

    static native long eliminateImplications(long expr, byte[] form);

    static native long simplifyLogic(long expr, byte[] form, int deep, int force, long dontcare);

    static native long gateInputCount(long expr);

    static native long prime(long n);

    static native long primePi(long n);

    static native long nextPrime(long n, long ith);

    static native long prevPrime(long n);

    static native long primorial(long n, int nth);

    static native int isPrime(long n);

    static native long[] factorInt(long n);

    static native long[] divisors(long n);

    static native long totient(long n);

    static native long mobius(long n);

    static native long symmetricResidue(long a, long m);

    static native long[] crt(long[] moduli, long[] residues, int symmetric, int check);

    static native long legendreSymbol(long a, long p);

    static native long jacobiSymbol(long m, long n);
}
