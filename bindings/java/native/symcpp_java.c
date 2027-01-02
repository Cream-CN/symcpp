/*
 * JNI bridge for the SymC++ Java binding.
 *
 * Every entry point forwards to the shared C ABI (symcpp/symcpp.h).  Strings
 * are exchanged as UTF-8 jbyteArray values, never via modified UTF-8, and all
 * returned C strings are copied to Java arrays and released with
 * sym_string_free.  Opaque expression handles travel as jlong values.
 */
#include <jni.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "symcpp/symcpp.h"

static const sym_expr_t* expr_from_handle(jlong handle) {
    return (const sym_expr_t*)(intptr_t)handle;
}

static jlong handle_from_expr(sym_expr_t* expr) {
    return (jlong)(intptr_t)expr;
}

static char* string_from_jbytes(JNIEnv* env, jbyteArray bytes) {
    if (bytes == NULL) {
        return NULL;
    }
    jsize length = (*env)->GetArrayLength(env, bytes);
    char* out = (char*)malloc((size_t)length + 1);
    if (out == NULL) {
        return NULL;
    }
    if (length > 0) {
        (*env)->GetByteArrayRegion(env, bytes, 0, length, (jbyte*)out);
        if ((*env)->ExceptionCheck(env)) {
            free(out);
            return NULL;
        }
    }
    out[length] = '\0';
    return out;
}

static jbyteArray jbytes_from_string(JNIEnv* env, const char* text) {
    if (text == NULL) {
        return NULL;
    }
    size_t length = strlen(text);
    if (length > 0x7fffffffU) {
        return NULL;
    }
    jbyteArray out = (*env)->NewByteArray(env, (jsize)length);
    if (out == NULL) {
        return NULL;
    }
    if (length > 0) {
        (*env)->SetByteArrayRegion(env, out, 0, (jsize)length, (const jbyte*)text);
    }
    return out;
}

static jbyteArray take_owned_string(JNIEnv* env, char* text) {
    if (text == NULL) {
        return NULL;
    }
    jbyteArray out = jbytes_from_string(env, text);
    sym_string_free(text);
    return out;
}

typedef sym_expr_t* (*nary_c_fn)(const sym_expr_t* const*, size_t);

static sym_expr_t* call_nary(JNIEnv* env, jlongArray handles, nary_c_fn fn) {
    if (handles == NULL) {
        return NULL;
    }
    jsize n = (*env)->GetArrayLength(env, handles);
    if (n == 0) {
        return fn(NULL, 0);
    }
    jlong* raw = (jlong*)malloc((size_t)n * sizeof(jlong));
    if (raw == NULL) {
        return NULL;
    }
    (*env)->GetLongArrayRegion(env, handles, 0, n, raw);
    if ((*env)->ExceptionCheck(env)) {
        free(raw);
        return NULL;
    }
    const sym_expr_t** args =
        (const sym_expr_t**)malloc((size_t)n * sizeof(const sym_expr_t*));
    if (args == NULL) {
        free(raw);
        return NULL;
    }
    for (jsize i = 0; i < n; ++i) {
        args[i] = expr_from_handle(raw[i]);
    }
    sym_expr_t* out = fn(args, (size_t)n);
    free(args);
    free(raw);
    return out;
}

/* ---------- status and lifetime ---------- */

JNIEXPORT jint JNICALL Java_symcpp_Native_lastStatus(JNIEnv* env, jclass cls) {
    (void)env;
    (void)cls;
    return (jint)sym_last_status();
}

JNIEXPORT jbyteArray JNICALL Java_symcpp_Native_statusMessage(
    JNIEnv* env, jclass cls, jint status) {
    (void)cls;
    return jbytes_from_string(env, sym_status_message((sym_status_t)status));
}

JNIEXPORT void JNICALL Java_symcpp_Native_exprFree(
    JNIEnv* env, jclass cls, jlong handle) {
    (void)env;
    (void)cls;
    sym_expr_free((sym_expr_t*)(intptr_t)handle);
}

/* ---------- simple wrapper macros ---------- */

#define DEFINE_NULLARY(JavaName, CName)                                        \
    JNIEXPORT jlong JNICALL Java_symcpp_Native_##JavaName(                     \
        JNIEnv* env, jclass cls) {                                             \
        (void)env;                                                             \
        (void)cls;                                                             \
        return handle_from_expr(CName());                                      \
    }

#define DEFINE_UNARY(JavaName, CName)                                          \
    JNIEXPORT jlong JNICALL Java_symcpp_Native_##JavaName(                     \
        JNIEnv* env, jclass cls, jlong expr) {                                 \
        (void)env;                                                             \
        (void)cls;                                                             \
        return handle_from_expr(CName(expr_from_handle(expr)));                \
    }

#define DEFINE_BINARY(JavaName, CName)                                         \
    JNIEXPORT jlong JNICALL Java_symcpp_Native_##JavaName(                     \
        JNIEnv* env, jclass cls, jlong a, jlong b) {                           \
        (void)env;                                                             \
        (void)cls;                                                             \
        return handle_from_expr(                                              \
            CName(expr_from_handle(a), expr_from_handle(b)));                  \
    }

#define DEFINE_TERNARY(JavaName, CName)                                        \
    JNIEXPORT jlong JNICALL Java_symcpp_Native_##JavaName(                     \
        JNIEnv* env, jclass cls, jlong a, jlong b, jlong c) {                  \
        (void)env;                                                             \
        (void)cls;                                                             \
        return handle_from_expr(CName(                                        \
            expr_from_handle(a), expr_from_handle(b), expr_from_handle(c)));   \
    }

#define DEFINE_NARY(JavaName, CName)                                           \
    JNIEXPORT jlong JNICALL Java_symcpp_Native_##JavaName(                     \
        JNIEnv* env, jclass cls, jlongArray handles) {                         \
        (void)cls;                                                             \
        return handle_from_expr(call_nary(env, handles, CName));               \
    }

/* ---------- constructors and arithmetic ---------- */

JNIEXPORT jlong JNICALL Java_symcpp_Native_symbol(
    JNIEnv* env, jclass cls, jbyteArray name) {
    (void)cls;
    char* text = string_from_jbytes(env, name);
    sym_expr_t* out = sym_symbol(text);
    free(text);
    return handle_from_expr(out);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_integer(
    JNIEnv* env, jclass cls, jlong value) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_integer((long long)value));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_rational(
    JNIEnv* env, jclass cls, jlong numerator, jlong denominator) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_rational((long long)numerator, (long long)denominator));
}

DEFINE_NULLARY(imaginaryUnit, sym_imaginary_unit)
DEFINE_NULLARY(exp1, sym_exp1)
DEFINE_NULLARY(pi, sym_pi)
DEFINE_NULLARY(zoo, sym_zoo)
DEFINE_UNARY(exp, sym_exp)
DEFINE_UNARY(log, sym_log)
DEFINE_UNARY(factorial, sym_factorial)
DEFINE_UNARY(subfactorial, sym_subfactorial)
DEFINE_UNARY(factorial2, sym_factorial2)
DEFINE_BINARY(risingFactorial, sym_rising_factorial)
DEFINE_BINARY(fallingFactorial, sym_falling_factorial)
DEFINE_BINARY(binomial, sym_binomial)
DEFINE_NARY(add, sym_add)
DEFINE_NARY(mul, sym_mul)
DEFINE_BINARY(pow, sym_pow)

/* ---------- printing, parsing, evaluation ---------- */

JNIEXPORT jlong JNICALL Java_symcpp_Native_evalf(
    JNIEnv* env, jclass cls, jlong expr, jint digits) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_evalf(expr_from_handle(expr), (int)digits));
}

#define DEFINE_EXPR_STRING(JavaName, CName)                                    \
    JNIEXPORT jbyteArray JNICALL Java_symcpp_Native_##JavaName(                \
        JNIEnv* env, jclass cls, jlong expr) {                                 \
        (void)cls;                                                             \
        return take_owned_string(env, CName(expr_from_handle(expr)));          \
    }

DEFINE_EXPR_STRING(str, sym_str)
DEFINE_EXPR_STRING(srepr, sym_srepr)
DEFINE_EXPR_STRING(latex, sym_latex)
#undef DEFINE_EXPR_STRING

JNIEXPORT jlong JNICALL Java_symcpp_Native_sympify(
    JNIEnv* env, jclass cls, jbyteArray text) {
    (void)cls;
    char* ctext = string_from_jbytes(env, text);
    sym_expr_t* out = sym_sympify(ctext);
    free(ctext);
    return handle_from_expr(out);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_parseExpr(
    JNIEnv* env, jclass cls, jbyteArray text) {
    (void)cls;
    char* ctext = string_from_jbytes(env, text);
    sym_expr_t* out = sym_parse_expr(ctext);
    free(ctext);
    return handle_from_expr(out);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_parseExprEx(
    JNIEnv* env, jclass cls, jbyteArray text, jint flags) {
    (void)cls;
    char* ctext = string_from_jbytes(env, text);
    sym_expr_t* out = sym_parse_expr_ex(ctext, (unsigned int)flags);
    free(ctext);
    return handle_from_expr(out);
}

/* ---------- expansion ---------- */

JNIEXPORT jlong JNICALL Java_symcpp_Native_expand(
    JNIEnv* env, jclass cls, jlong expr) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_expand(expr_from_handle(expr)));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_expandWithOptions(
    JNIEnv* env, jclass cls, jlong expr, jintArray flags, jlong modulus) {
    (void)cls;
    if (flags == NULL || (*env)->GetArrayLength(env, flags) < 15) {
        jclass iae = (*env)->FindClass(env, "java/lang/IllegalArgumentException");
        if (iae != NULL) {
            (*env)->ThrowNew(env, iae,
                "expand options flags array must contain at least 15 entries");
        }
        return 0;
    }
    jint values[15];
    (*env)->GetIntArrayRegion(env, flags, 0, 15, values);
    if ((*env)->ExceptionCheck(env)) {
        return 0;
    }
    sym_expand_options_t options;
    memset(&options, 0, sizeof(options));
    options.deep = values[0];
    options.power_base = values[1];
    options.power_exp = values[2];
    options.mul = values[3];
    options.log = values[4];
    options.multinomial = values[5];
    options.basic = values[6];
    options.func = values[7];
    options.force = values[8];
    options.factor = values[9];
    options.exact = values[10];
    options.frac = values[11];
    options.numer = values[12];
    options.denom = values[13];
    options.has_modulus = values[14];
    options.modulus = (long long)modulus;
    return handle_from_expr(sym_expand_with_options(expr_from_handle(expr), &options));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_expandMul(
    JNIEnv* env, jclass cls, jlong expr, jint deep) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_expand_mul(expr_from_handle(expr), (int)deep));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_expandMultinomial(
    JNIEnv* env, jclass cls, jlong expr, jint deep) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_expand_multinomial(expr_from_handle(expr), (int)deep));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_expandLog(
    JNIEnv* env, jclass cls, jlong expr, jint deep, jint force, jint factor) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_expand_log(
        expr_from_handle(expr), (int)deep, (int)force, (int)factor));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_expandPowerBase(
    JNIEnv* env, jclass cls, jlong expr, jint deep, jint force) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_expand_power_base(
        expr_from_handle(expr), (int)deep, (int)force));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_expandPowerExp(
    JNIEnv* env, jclass cls, jlong expr, jint deep) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_expand_power_exp(expr_from_handle(expr), (int)deep));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_expandFunc(
    JNIEnv* env, jclass cls, jlong expr, jint deep) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_expand_func(expr_from_handle(expr), (int)deep));
}

/* ---------- assumptions ---------- */

JNIEXPORT jint JNICALL Java_symcpp_Native_assumption(
    JNIEnv* env, jclass cls, jlong expr, jbyteArray fact) {
    (void)cls;
    char* cfact = string_from_jbytes(env, fact);
    int result = sym_assumption(expr_from_handle(expr), cfact);
    free(cfact);
    return (jint)result;
}

/* ---------- boolean logic ---------- */

DEFINE_NULLARY(booleanTrue, sym_boolean_true)
DEFINE_NULLARY(booleanFalse, sym_boolean_false)
DEFINE_UNARY(asBoolean, sym_as_boolean)
DEFINE_UNARY(logicalNot, sym_not)
DEFINE_NARY(logicalAnd, sym_and)
DEFINE_NARY(logicalOr, sym_or)
DEFINE_NARY(logicalXor, sym_xor)
DEFINE_NARY(logicalNand, sym_nand)
DEFINE_NARY(logicalNor, sym_nor)
DEFINE_NARY(logicalXnor, sym_xnor)
DEFINE_NARY(logicalExclusive, sym_exclusive)
DEFINE_BINARY(implies, sym_implies)
DEFINE_NARY(equivalent, sym_equivalent)
DEFINE_TERNARY(ite, sym_ite)

JNIEXPORT jint JNICALL Java_symcpp_Native_isLiteral(
    JNIEnv* env, jclass cls, jlong expr) {
    (void)env;
    (void)cls;
    return (jint)sym_is_literal(expr_from_handle(expr));
}

JNIEXPORT jint JNICALL Java_symcpp_Native_isNnf(
    JNIEnv* env, jclass cls, jlong expr, jint simplify) {
    (void)env;
    (void)cls;
    return (jint)sym_is_nnf(expr_from_handle(expr), (int)simplify);
}

JNIEXPORT jint JNICALL Java_symcpp_Native_isCnf(
    JNIEnv* env, jclass cls, jlong expr) {
    (void)env;
    (void)cls;
    return (jint)sym_is_cnf(expr_from_handle(expr));
}

JNIEXPORT jint JNICALL Java_symcpp_Native_isDnf(
    JNIEnv* env, jclass cls, jlong expr) {
    (void)env;
    (void)cls;
    return (jint)sym_is_dnf(expr_from_handle(expr));
}

JNIEXPORT jint JNICALL Java_symcpp_Native_isAnf(
    JNIEnv* env, jclass cls, jlong expr) {
    (void)env;
    (void)cls;
    return (jint)sym_is_anf(expr_from_handle(expr));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_toNnf(
    JNIEnv* env, jclass cls, jlong expr, jint simplify, jbyteArray form) {
    (void)cls;
    char* cform = string_from_jbytes(env, form);
    sym_expr_t* out = sym_to_nnf(expr_from_handle(expr), (int)simplify, cform);
    free(cform);
    return handle_from_expr(out);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_toCnf(
    JNIEnv* env, jclass cls, jlong expr, jint simplify, jint force) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_to_cnf(
        expr_from_handle(expr), (int)simplify, (int)force));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_toDnf(
    JNIEnv* env, jclass cls, jlong expr, jint simplify, jint force) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_to_dnf(
        expr_from_handle(expr), (int)simplify, (int)force));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_toAnf(
    JNIEnv* env, jclass cls, jlong expr, jint deep) {
    (void)env;
    (void)cls;
    return handle_from_expr(sym_to_anf(expr_from_handle(expr), (int)deep));
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_eliminateImplications(
    JNIEnv* env, jclass cls, jlong expr, jbyteArray form) {
    (void)cls;
    char* cform = string_from_jbytes(env, form);
    sym_expr_t* out = sym_eliminate_implications(expr_from_handle(expr), cform);
    free(cform);
    return handle_from_expr(out);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_simplifyLogic(
    JNIEnv* env, jclass cls, jlong expr, jbyteArray form, jint deep, jint force, jlong dontcare) {
    (void)cls;
    char* cform = string_from_jbytes(env, form);
    sym_expr_t* out = sym_simplify_logic(
        expr_from_handle(expr), cform, (int)deep, (int)force, expr_from_handle(dontcare));
    free(cform);
    return handle_from_expr(out);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_gateInputCount(
    JNIEnv* env, jclass cls, jlong expr) {
    (void)env;
    (void)cls;
    return (jlong)sym_gateinputcount(expr_from_handle(expr));
}

/* ---------- number theory ---------- */

JNIEXPORT jlong JNICALL Java_symcpp_Native_prime(
    JNIEnv* env, jclass cls, jlong n) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_prime((long long)n);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_primePi(
    JNIEnv* env, jclass cls, jlong n) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_primepi((long long)n);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_nextPrime(
    JNIEnv* env, jclass cls, jlong n, jlong ith) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_nextprime((long long)n, (long long)ith);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_prevPrime(
    JNIEnv* env, jclass cls, jlong n) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_prevprime((long long)n);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_primorial(
    JNIEnv* env, jclass cls, jlong n, jint nth) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_primorial((long long)n, (int)nth);
}

JNIEXPORT jint JNICALL Java_symcpp_Native_isPrime(
    JNIEnv* env, jclass cls, jlong n) {
    (void)env;
    (void)cls;
    return (jint)sym_ntheory_isprime((long long)n);
}

JNIEXPORT jlongArray JNICALL Java_symcpp_Native_factorInt(
    JNIEnv* env, jclass cls, jlong n) {
    (void)cls;
    long long total = sym_ntheory_factorint((long long)n, NULL, NULL, 0);
    if (total < 0 || total > 0x3fffffffLL) {
        return NULL;
    }
    if (total == 0) {
        jlongArray empty = (*env)->NewLongArray(env, 1);
        if (empty == NULL) {
            return NULL;
        }
        jlong zero = 0;
        (*env)->SetLongArrayRegion(env, empty, 0, 1, &zero);
        return empty;
    }
    jsize capacity = (jsize)total;
    long long* primes = (long long*)malloc((size_t)capacity * sizeof(long long));
    long long* exponents = (long long*)malloc((size_t)capacity * sizeof(long long));
    if (primes == NULL || exponents == NULL) {
        free(primes);
        free(exponents);
        return NULL;
    }
    long long written = sym_ntheory_factorint(
        (long long)n, primes, exponents, (size_t)capacity);
    if (written < 0) {
        free(primes);
        free(exponents);
        return NULL;
    }
    if (written > total) {
        written = total;
    }
    jsize count = (jsize)written;
    jsize length = 1 + 2 * count;
    jlongArray result = (*env)->NewLongArray(env, length);
    if (result == NULL) {
        free(primes);
        free(exponents);
        return NULL;
    }
    jlong* flat = (jlong*)malloc((size_t)length * sizeof(jlong));
    if (flat == NULL) {
        free(primes);
        free(exponents);
        return NULL;
    }
    flat[0] = (jlong)count;
    for (jsize i = 0; i < count; ++i) {
        flat[1 + 2 * i] = (jlong)primes[i];
        flat[2 + 2 * i] = (jlong)exponents[i];
    }
    (*env)->SetLongArrayRegion(env, result, 0, length, flat);
    free(flat);
    free(primes);
    free(exponents);
    return result;
}

JNIEXPORT jlongArray JNICALL Java_symcpp_Native_divisors(
    JNIEnv* env, jclass cls, jlong n) {
    (void)cls;
    long long total = sym_ntheory_divisors((long long)n, NULL, 0);
    if (total < 0 || total > 0x3fffffffLL) {
        return NULL;
    }
    if (total == 0) {
        return (*env)->NewLongArray(env, 0);
    }
    jsize capacity = (jsize)total;
    long long* values = (long long*)malloc((size_t)capacity * sizeof(long long));
    if (values == NULL) {
        return NULL;
    }
    long long written = sym_ntheory_divisors((long long)n, values, (size_t)capacity);
    if (written < 0) {
        free(values);
        return NULL;
    }
    if (written > total) {
        written = total;
    }
    jsize length = (jsize)written;
    jlongArray result = (*env)->NewLongArray(env, length);
    if (result == NULL) {
        free(values);
        return NULL;
    }
    jlong* copy = (jlong*)malloc((size_t)length * sizeof(jlong));
    if (copy == NULL) {
        free(values);
        return NULL;
    }
    for (jsize i = 0; i < length; ++i) {
        copy[i] = (jlong)values[i];
    }
    (*env)->SetLongArrayRegion(env, result, 0, length, copy);
    free(copy);
    free(values);
    return result;
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_totient(
    JNIEnv* env, jclass cls, jlong n) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_totient((long long)n);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_mobius(
    JNIEnv* env, jclass cls, jlong n) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_mobius((long long)n);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_symmetricResidue(
    JNIEnv* env, jclass cls, jlong a, jlong m) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_symmetric_residue((long long)a, (long long)m);
}

JNIEXPORT jlongArray JNICALL Java_symcpp_Native_crt(
    JNIEnv* env, jclass cls, jlongArray moduli, jlongArray residues,
    jint symmetric, jint check) {
    (void)cls;
    if (moduli == NULL || residues == NULL) {
        return NULL;
    }
    jsize n = (*env)->GetArrayLength(env, moduli);
    if ((*env)->GetArrayLength(env, residues) != n) {
        return NULL;
    }
    long long* c_moduli = NULL;
    long long* c_residues = NULL;
    if (n > 0) {
        jlong* raw_moduli = (*env)->GetLongArrayElements(env, moduli, NULL);
        if (raw_moduli == NULL) {
            return NULL;
        }
        jlong* raw_residues = (*env)->GetLongArrayElements(env, residues, NULL);
        if (raw_residues == NULL) {
            (*env)->ReleaseLongArrayElements(env, moduli, raw_moduli, JNI_ABORT);
            return NULL;
        }
        c_moduli = (long long*)malloc((size_t)n * sizeof(long long));
        c_residues = (long long*)malloc((size_t)n * sizeof(long long));
        if (c_moduli == NULL || c_residues == NULL) {
            free(c_moduli);
            free(c_residues);
            (*env)->ReleaseLongArrayElements(env, moduli, raw_moduli, JNI_ABORT);
            (*env)->ReleaseLongArrayElements(env, residues, raw_residues, JNI_ABORT);
            return NULL;
        }
        for (jsize i = 0; i < n; ++i) {
            c_moduli[i] = (long long)raw_moduli[i];
            c_residues[i] = (long long)raw_residues[i];
        }
        (*env)->ReleaseLongArrayElements(env, moduli, raw_moduli, JNI_ABORT);
        (*env)->ReleaseLongArrayElements(env, residues, raw_residues, JNI_ABORT);
    }
    long long out_residue = 0;
    long long out_modulus = 0;
    int found = sym_ntheory_crt(
        c_moduli, c_residues, (size_t)n, (int)symmetric, (int)check,
        &out_residue, &out_modulus);
    free(c_moduli);
    free(c_residues);
    if (found < 0) {
        return NULL;
    }
    jlong values[3];
    values[0] = found ? 1 : 0;
    values[1] = found ? (jlong)out_residue : 0;
    values[2] = found ? (jlong)out_modulus : 0;
    jlongArray result = (*env)->NewLongArray(env, 3);
    if (result == NULL) {
        return NULL;
    }
    (*env)->SetLongArrayRegion(env, result, 0, 3, values);
    return result;
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_legendreSymbol(
    JNIEnv* env, jclass cls, jlong a, jlong p) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_legendre_symbol((long long)a, (long long)p);
}

JNIEXPORT jlong JNICALL Java_symcpp_Native_jacobiSymbol(
    JNIEnv* env, jclass cls, jlong m, jlong n) {
    (void)env;
    (void)cls;
    return (jlong)sym_ntheory_jacobi_symbol((long long)m, (long long)n);
}
