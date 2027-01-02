// D bindings for the SymC++ C ABI.
//
// Usage:
//     import symcpp;
//     auto x = symbol("x");
//     auto e = pow(add([x, integer(1)]), integer(2));
//
// Threading: SymC++ assumes a single thread or an external lock around all
// calls; this binding follows the same rule.
module symcpp;

import cabi = symcpp.cabi;
import std.string : fromStringz, toStringz;

static assert(cabi.SymExpandOptionsRaw.sizeof == 72);
static assert(cabi.SymExpandOptionsRaw.modulus.offsetof == 64);

/// Status codes returned by the C ABI.
enum SymStatus : int {
    ok = 0,
    invalidArgument = 1,
    domain = 2,
    outOfMemory = 3,
    notImplemented = 4,
    internal = 5,
}

/// Exception thrown when a C ABI call reports a non-OK status.
class SymError : Exception {
    SymStatus status;

    this(SymStatus status, string message) {
        this.status = status;
        super(message);
    }
}

/// Three-valued result of an assumption query.
enum TriState : int {
    unknown = -1,
    no = 0,
    yes = 1,
}

/// Parse flags for parseExprEx.
enum uint ParseImplicit = cabi.SYM_PARSE_IMPLICIT;
enum uint ParseConvertXor = cabi.SYM_PARSE_CONVERT_XOR;
enum uint ParseRational = cabi.SYM_PARSE_RATIONAL;

/// Options matching sym_expand_options_t.
struct ExpandOptions {
    bool deep = true;
    bool powerBase = true;
    bool powerExp = true;
    bool mul = true;
    bool log = true;
    bool multinomial = true;
    bool basic = true;
    bool func = false;
    bool force = false;
    bool factor = false;
    bool exact = false;
    bool frac = false;
    bool numer = false;
    bool denom = false;
    bool hasModulus = false;
    long modulus = 0;
}

/// One prime factor and its exponent, as returned by factorInt.
struct Factor {
    long prime;
    long exponent;
}

/// Result of crt(); found is false when the system has no solution.
struct CrtResult {
    bool found;
    long residue;
    long modulus;
}

/// Owned expression handle. The destructor frees the C ABI handle; close()
/// can be used for deterministic release. Using a closed expression throws.
final class Expr {
    private void* handle;

    private this(void* handle) {
        this.handle = handle;
    }

    ~this() {
        close();
    }

    /// Release the underlying C expression now. Safe to call more than once.
    void close() {
        if (this.handle !is null) {
            cabi.sym_expr_free(this.handle);
            this.handle = null;
        }
    }

    string str() {
        return exprToString(this);
    }

    string srepr() {
        return toSRepr(this);
    }

    string latex() {
        return toLaTeX(this);
    }

    override string toString() {
        try {
            return exprToString(this);
        } catch (Exception) {
            return "<error>";
        }
    }

    Expr evalf(int digits = 15) {
        return evalfImpl(this, digits);
    }

    Expr expand() {
        return expandImpl(this);
    }

    Expr expandWithOptions(ExpandOptions options = ExpandOptions()) {
        return expandWithOptionsImpl(this, options);
    }

    Expr expandMul(bool deep = true) {
        return expandMulImpl(this, deep);
    }

    Expr expandMultinomial(bool deep = true) {
        return expandMultinomialImpl(this, deep);
    }

    Expr expandLog(bool deep = true, bool force = false, bool factor = false) {
        return expandLogImpl(this, deep, force, factor);
    }

    Expr expandPowerBase(bool deep = true, bool force = false) {
        return expandPowerBaseImpl(this, deep, force);
    }

    Expr expandPowerExp(bool deep = true) {
        return expandPowerExpImpl(this, deep);
    }

    Expr expandFunc(bool deep = true) {
        return expandFuncImpl(this, deep);
    }

    TriState assumption(string fact) {
        return assumptionImpl(this, fact);
    }
}

private string cstr(const(char)* p) {
    if (p is null) {
        return "";
    }
    return fromStringz(p).idup;
}

SymStatus lastStatus() nothrow @nogc {
    return cast(SymStatus) cabi.sym_last_status();
}

string statusMessage(SymStatus status) {
    return cstr(cabi.sym_status_message(cast(int) status));
}

private void checkStatus() {
    auto st = lastStatus();
    if (st != SymStatus.ok) {
        throw new SymError(st, statusMessage(st));
    }
}

private void* rawHandle(Expr expr) {
    if (expr is null) {
        throw new SymError(SymStatus.invalidArgument, "expression is null");
    }
    if (expr.handle is null) {
        throw new SymError(SymStatus.invalidArgument, "expression is closed");
    }
    return expr.handle;
}

private void*[] handles(Expr[] exprs) {
    auto result = new void*[exprs.length];
    foreach (i, expr; exprs) {
        result[i] = rawHandle(expr);
    }
    return result;
}

private Expr wrapExpr(void* p) {
    auto st = lastStatus();
    if (st != SymStatus.ok) {
        if (p !is null) {
            cabi.sym_expr_free(p);
        }
        throw new SymError(st, statusMessage(st));
    }
    if (p is null) {
        throw new SymError(SymStatus.internal, "SymC++ returned a null expression");
    }
    return new Expr(p);
}

private string takeString(char* p) {
    scope(exit) {
        if (p !is null) {
            cabi.sym_string_free(p);
        }
    }
    checkStatus();
    if (p is null) {
        throw new SymError(SymStatus.internal, "SymC++ returned a null string");
    }
    return cstr(p);
}

private int flag(bool value) {
    return value ? 1 : 0;
}

private bool boolFromC(int value) {
    checkStatus();
    if (value < 0) {
        throw new SymError(SymStatus.invalidArgument, "invalid boolean predicate input");
    }
    return value != 0;
}

private long numberFromC(long value) {
    checkStatus();
    return value;
}

private Expr unary(alias fn)(Expr expr) {
    auto h = rawHandle(expr);
    return wrapExpr(fn(h));
}

private Expr binary(alias fn)(Expr a, Expr b) {
    auto ah = rawHandle(a);
    auto bh = rawHandle(b);
    return wrapExpr(fn(ah, bh));
}

private Expr ternary(alias fn)(Expr a, Expr b, Expr c) {
    auto ah = rawHandle(a);
    auto bh = rawHandle(b);
    auto ch = rawHandle(c);
    return wrapExpr(fn(ah, bh, ch));
}

/* ------------------------------------------------------------------ */
/* Construction and arithmetic                                        */
/* ------------------------------------------------------------------ */

Expr symbol(string name) {
    auto cname = toStringz(name);
    return wrapExpr(cabi.sym_symbol(cname));
}

Expr integer(long value) {
    return wrapExpr(cabi.sym_integer(value));
}

Expr rational(long p, long q) {
    return wrapExpr(cabi.sym_rational(p, q));
}

Expr imaginaryUnit() {
    return wrapExpr(cabi.sym_imaginary_unit());
}

Expr exp1() {
    return wrapExpr(cabi.sym_exp1());
}

Expr pi() {
    return wrapExpr(cabi.sym_pi());
}

Expr zoo() {
    return wrapExpr(cabi.sym_zoo());
}

Expr exp(Expr arg) {
    return unary!(cabi.sym_exp)(arg);
}

Expr log(Expr arg) {
    return unary!(cabi.sym_log)(arg);
}

Expr factorial(Expr n) {
    return unary!(cabi.sym_factorial)(n);
}

Expr subfactorial(Expr n) {
    return unary!(cabi.sym_subfactorial)(n);
}

Expr factorial2(Expr n) {
    return unary!(cabi.sym_factorial2)(n);
}

Expr risingFactorial(Expr x, Expr k) {
    return binary!(cabi.sym_rising_factorial)(x, k);
}

Expr fallingFactorial(Expr x, Expr k) {
    return binary!(cabi.sym_falling_factorial)(x, k);
}

Expr binomial(Expr n, Expr k) {
    return binary!(cabi.sym_binomial)(n, k);
}

Expr add(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_add(hs.ptr, hs.length));
}

Expr mul(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_mul(hs.ptr, hs.length));
}

Expr pow(Expr base, Expr exponent) {
    return binary!(cabi.sym_pow)(base, exponent);
}

Expr neg(Expr expr) {
    // The C ABI does not consume its input handles; release the temporary
    // integer(-1) deterministically instead of waiting for the GC finalizer.
    auto minusOne = integer(-1);
    scope(exit) minusOne.close();
    return mul([minusOne, expr]);
}

Expr sub(Expr a, Expr b) {
    auto minusOne = integer(-1);
    scope(exit) minusOne.close();
    auto negB = mul([minusOne, b]);
    scope(exit) negB.close();
    return add([a, negB]);
}

Expr divide(Expr a, Expr b) {
    auto minusOne = integer(-1);
    scope(exit) minusOne.close();
    auto inv = pow(b, minusOne);
    scope(exit) inv.close();
    return mul([a, inv]);
}

/* ------------------------------------------------------------------ */
/* Printing, parsing, and evaluation                                  */
/* ------------------------------------------------------------------ */

string exprToString(Expr expr) {
    auto h = rawHandle(expr);
    return takeString(cabi.sym_str(h));
}

string toString(Expr expr) {
    return exprToString(expr);
}

string toSRepr(Expr expr) {
    auto h = rawHandle(expr);
    return takeString(cabi.sym_srepr(h));
}

string toLaTeX(Expr expr) {
    auto h = rawHandle(expr);
    return takeString(cabi.sym_latex(h));
}

Expr sympify(string text) {
    auto ctext = toStringz(text);
    return wrapExpr(cabi.sym_sympify(ctext));
}

Expr parseExpr(string text) {
    auto ctext = toStringz(text);
    return wrapExpr(cabi.sym_parse_expr(ctext));
}

Expr parseExprEx(string text, uint flags = 0) {
    auto ctext = toStringz(text);
    return wrapExpr(cabi.sym_parse_expr_ex(ctext, flags));
}

private Expr evalfImpl(Expr expr, int digits) {
    if (digits < 1) {
        throw new SymError(SymStatus.invalidArgument, "evalf digits must be >= 1");
    }
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_evalf(h, digits));
}

Expr evalf(Expr expr, int digits = 15) {
    return evalfImpl(expr, digits);
}

/* ------------------------------------------------------------------ */
/* Expansion                                                          */
/* ------------------------------------------------------------------ */

private cabi.SymExpandOptionsRaw toRawOptions(ExpandOptions options) {
    cabi.SymExpandOptionsRaw raw;
    raw.deep = flag(options.deep);
    raw.power_base = flag(options.powerBase);
    raw.power_exp = flag(options.powerExp);
    raw.mul = flag(options.mul);
    raw.log = flag(options.log);
    raw.multinomial = flag(options.multinomial);
    raw.basic = flag(options.basic);
    raw.func = flag(options.func);
    raw.force = flag(options.force);
    raw.factor = flag(options.factor);
    raw.exact = flag(options.exact);
    raw.frac = flag(options.frac);
    raw.numer = flag(options.numer);
    raw.denom = flag(options.denom);
    raw.has_modulus = flag(options.hasModulus);
    raw.modulus = options.modulus;
    return raw;
}

ExpandOptions defaultExpandOptions() {
    return ExpandOptions();
}

ExpandOptions withModulus(ExpandOptions options, long modulus) {
    options.hasModulus = true;
    options.modulus = modulus;
    return options;
}

private Expr expandImpl(Expr expr) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_expand(h));
}

Expr expand(Expr expr) {
    return expandImpl(expr);
}

private Expr expandWithOptionsImpl(Expr expr, ExpandOptions options) {
    auto h = rawHandle(expr);
    auto raw = toRawOptions(options);
    return wrapExpr(cabi.sym_expand_with_options(h, &raw));
}

Expr expandWithOptions(Expr expr, ExpandOptions options = ExpandOptions()) {
    return expandWithOptionsImpl(expr, options);
}

private Expr expandMulImpl(Expr expr, bool deep) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_expand_mul(h, flag(deep)));
}

Expr expandMul(Expr expr, bool deep = true) {
    return expandMulImpl(expr, deep);
}

private Expr expandMultinomialImpl(Expr expr, bool deep) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_expand_multinomial(h, flag(deep)));
}

Expr expandMultinomial(Expr expr, bool deep = true) {
    return expandMultinomialImpl(expr, deep);
}

private Expr expandLogImpl(Expr expr, bool deep, bool force, bool factor) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_expand_log(h, flag(deep), flag(force), flag(factor)));
}

Expr expandLog(Expr expr, bool deep = true, bool force = false, bool factor = false) {
    return expandLogImpl(expr, deep, force, factor);
}

private Expr expandPowerBaseImpl(Expr expr, bool deep, bool force) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_expand_power_base(h, flag(deep), flag(force)));
}

Expr expandPowerBase(Expr expr, bool deep = true, bool force = false) {
    return expandPowerBaseImpl(expr, deep, force);
}

private Expr expandPowerExpImpl(Expr expr, bool deep) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_expand_power_exp(h, flag(deep)));
}

Expr expandPowerExp(Expr expr, bool deep = true) {
    return expandPowerExpImpl(expr, deep);
}

private Expr expandFuncImpl(Expr expr, bool deep) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_expand_func(h, flag(deep)));
}

Expr expandFunc(Expr expr, bool deep = true) {
    return expandFuncImpl(expr, deep);
}

/* ------------------------------------------------------------------ */
/* Assumptions                                                        */
/* ------------------------------------------------------------------ */

private TriState assumptionImpl(Expr expr, string fact) {
    auto h = rawHandle(expr);
    auto cfact = toStringz(fact);
    auto value = cabi.sym_assumption(h, cfact);
    checkStatus();
    if (value == 1) {
        return TriState.yes;
    }
    if (value == 0) {
        return TriState.no;
    }
    if (value == -1) {
        return TriState.unknown;
    }
    throw new SymError(SymStatus.internal, "unexpected assumption result");
}

TriState assumption(Expr expr, string fact) {
    return assumptionImpl(expr, fact);
}

/* ------------------------------------------------------------------ */
/* Logic                                                              */
/* ------------------------------------------------------------------ */

Expr booleanTrue() {
    return wrapExpr(cabi.sym_boolean_true());
}

Expr booleanFalse() {
    return wrapExpr(cabi.sym_boolean_false());
}

Expr asBoolean(Expr expr) {
    return unary!(cabi.sym_as_boolean)(expr);
}

Expr logicalNot(Expr expr) {
    return unary!(cabi.sym_not)(expr);
}

Expr logicalAnd(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_and(hs.ptr, hs.length));
}

Expr logicalOr(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_or(hs.ptr, hs.length));
}

Expr logicalXor(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_xor(hs.ptr, hs.length));
}

Expr logicalNand(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_nand(hs.ptr, hs.length));
}

Expr logicalNor(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_nor(hs.ptr, hs.length));
}

Expr logicalXnor(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_xnor(hs.ptr, hs.length));
}

Expr logicalExclusive(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_exclusive(hs.ptr, hs.length));
}

Expr implies(Expr a, Expr b) {
    return binary!(cabi.sym_implies)(a, b);
}

Expr equivalent(Expr[] exprs) {
    auto hs = handles(exprs);
    return wrapExpr(cabi.sym_equivalent(hs.ptr, hs.length));
}

Expr ite(Expr condition, Expr trueBranch, Expr falseBranch) {
    return ternary!(cabi.sym_ite)(condition, trueBranch, falseBranch);
}

bool isLiteral(Expr expr) {
    return boolFromC(cabi.sym_is_literal(rawHandle(expr)));
}

bool isNNF(Expr expr, bool simplify = true) {
    return boolFromC(cabi.sym_is_nnf(rawHandle(expr), flag(simplify)));
}

bool isCNF(Expr expr) {
    return boolFromC(cabi.sym_is_cnf(rawHandle(expr)));
}

bool isDNF(Expr expr) {
    return boolFromC(cabi.sym_is_dnf(rawHandle(expr)));
}

bool isANF(Expr expr) {
    return boolFromC(cabi.sym_is_anf(rawHandle(expr)));
}

Expr toNNF(Expr expr, bool simplify = true, string form = null) {
    auto h = rawHandle(expr);
    auto cform = form.length ? toStringz(form) : null;
    return wrapExpr(cabi.sym_to_nnf(h, flag(simplify), cform));
}

Expr toCNF(Expr expr, bool simplify = false, bool force = false) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_to_cnf(h, flag(simplify), flag(force)));
}

Expr toDNF(Expr expr, bool simplify = false, bool force = false) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_to_dnf(h, flag(simplify), flag(force)));
}

Expr toANF(Expr expr, bool deep = true) {
    auto h = rawHandle(expr);
    return wrapExpr(cabi.sym_to_anf(h, flag(deep)));
}

Expr eliminateImplications(Expr expr, string form = null) {
    auto h = rawHandle(expr);
    auto cform = form.length ? toStringz(form) : null;
    return wrapExpr(cabi.sym_eliminate_implications(h, cform));
}

Expr simplifyLogic(Expr expr, string form = null, bool deep = true,
                   bool force = false, Expr dontcare = null) {
    auto h = rawHandle(expr);
    auto cform = form.length ? toStringz(form) : null;
    void* dontcareHandle = dontcare is null ? null : rawHandle(dontcare);
    return wrapExpr(cabi.sym_simplify_logic(h, cform, flag(deep), flag(force),
                                            dontcareHandle));
}

long gateInputCount(Expr expr) {
    auto h = rawHandle(expr);
    auto result = cabi.sym_gateinputcount(h);
    checkStatus();
    if (result < 0) {
        throw new SymError(SymStatus.invalidArgument, "invalid gateinputcount input");
    }
    return result;
}

/* ------------------------------------------------------------------ */
/* Number theory                                                      */
/* ------------------------------------------------------------------ */

long prime(long n) {
    return numberFromC(cabi.sym_ntheory_prime(n));
}

long primePi(long n) {
    return numberFromC(cabi.sym_ntheory_primepi(n));
}

long nextPrime(long n, long ith = 1) {
    return numberFromC(cabi.sym_ntheory_nextprime(n, ith));
}

long prevPrime(long n) {
    return numberFromC(cabi.sym_ntheory_prevprime(n));
}

long primorial(long n, bool nth = true) {
    return numberFromC(cabi.sym_ntheory_primorial(n, flag(nth)));
}

bool isPrime(long n) {
    return boolFromC(cabi.sym_ntheory_isprime(n));
}

Factor[] factorInt(long n) {
    auto count = cabi.sym_ntheory_factorint(n, null, null, 0);
    checkStatus();
    if (count < 0) {
        throw new SymError(SymStatus.invalidArgument, "factorint failed");
    }
    if (count == 0) {
        return [];
    }
    auto primes = new long[cast(size_t) count];
    auto exponents = new long[cast(size_t) count];
    auto got = cabi.sym_ntheory_factorint(n, primes.ptr, exponents.ptr,
                                          cast(size_t) count);
    checkStatus();
    if (got < 0) {
        throw new SymError(SymStatus.invalidArgument, "factorint failed");
    }
    auto result = new Factor[cast(size_t) got];
    foreach (i; 0 .. cast(size_t) got) {
        result[i].prime = primes[i];
        result[i].exponent = exponents[i];
    }
    return result;
}

long[] divisors(long n) {
    auto count = cabi.sym_ntheory_divisors(n, null, 0);
    checkStatus();
    if (count < 0) {
        throw new SymError(SymStatus.invalidArgument, "divisors failed");
    }
    if (count == 0) {
        return [];
    }
    auto buffer = new long[cast(size_t) count];
    auto got = cabi.sym_ntheory_divisors(n, buffer.ptr, cast(size_t) count);
    checkStatus();
    if (got < 0) {
        throw new SymError(SymStatus.invalidArgument, "divisors failed");
    }
    auto result = new long[cast(size_t) got];
    foreach (i; 0 .. cast(size_t) got) {
        result[i] = buffer[i];
    }
    return result;
}

long totient(long n) {
    return numberFromC(cabi.sym_ntheory_totient(n));
}

long mobius(long n) {
    return numberFromC(cabi.sym_ntheory_mobius(n));
}

long symmetricResidue(long a, long m) {
    return numberFromC(cabi.sym_ntheory_symmetric_residue(a, m));
}

CrtResult crt(long[] moduli, long[] residues, bool symmetric = false,
              bool check = true) {
    if (moduli.length != residues.length) {
        throw new SymError(SymStatus.invalidArgument,
                           "moduli and residues must have the same length");
    }
    long residue = 0;
    long modulus = 0;
    auto status = cabi.sym_ntheory_crt(moduli.ptr, residues.ptr,
                                       moduli.length, flag(symmetric),
                                       flag(check), &residue, &modulus);
    checkStatus();
    if (status < 0) {
        throw new SymError(SymStatus.invalidArgument, "crt failed");
    }
    CrtResult result;
    if (status == 0) {
        result.found = false;
        result.residue = 0;
        result.modulus = 0;
        return result;
    }
    result.found = true;
    result.residue = residue;
    result.modulus = modulus;
    return result;
}

long legendreSymbol(long a, long p) {
    return numberFromC(cabi.sym_ntheory_legendre_symbol(a, p));
}

long jacobiSymbol(long m, long n) {
    return numberFromC(cabi.sym_ntheory_jacobi_symbol(m, n));
}
