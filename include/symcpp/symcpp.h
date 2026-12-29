/*
 * SymC++ public C ABI (symcpp/symcpp.h)
 * Frozen upstream reference: Cream-CN/symcpp @ 0e98924aa6e5aee612cbe94dcce0f2af10583a86
 *
 * Opaque handles, no C++ or Boost types in this header. Every function is
 * safe to call from C; failures are reported with NULL and a thread-local
 * sym_last_status().
 */
#ifndef SYMCPP_SYMCPP_H
#define SYMCPP_SYMCPP_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sym_expr sym_expr_t;

typedef enum sym_status {
    SYM_OK = 0,
    SYM_ERR_INVALID_ARGUMENT = 1,
    SYM_ERR_DOMAIN = 2,
    SYM_ERR_OUT_OF_MEMORY = 3,
    SYM_ERR_NOT_IMPLEMENTED = 4,
    SYM_ERR_INTERNAL = 5
} sym_status_t;

sym_status_t sym_last_status(void);
const char* sym_status_message(sym_status_t status);

/* Constructors. Return NULL on failure. */
sym_expr_t* sym_symbol(const char* name);
sym_expr_t* sym_integer(long long value);
sym_expr_t* sym_rational(long long p, long long q);
sym_expr_t* sym_imaginary_unit(void);
sym_expr_t* sym_exp1(void);
sym_expr_t* sym_pi(void);
sym_expr_t* sym_zoo(void);
sym_expr_t* sym_exp(const sym_expr_t* arg);
sym_expr_t* sym_log(const sym_expr_t* arg);
/* Combinatorial functions (sympy.functions.combinatorial.factorials). */
sym_expr_t* sym_factorial(const sym_expr_t* n);
sym_expr_t* sym_subfactorial(const sym_expr_t* arg);
sym_expr_t* sym_factorial2(const sym_expr_t* arg);
sym_expr_t* sym_rising_factorial(const sym_expr_t* x, const sym_expr_t* k);
sym_expr_t* sym_falling_factorial(const sym_expr_t* x, const sym_expr_t* k);
sym_expr_t* sym_binomial(const sym_expr_t* n, const sym_expr_t* k);
sym_expr_t* sym_add(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_mul(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_pow(const sym_expr_t* base, const sym_expr_t* exp);

/*
 * Numerical evaluation: equivalent to Expr.evalf(n) with default options.
 * `n` is the requested number of decimal digits (n >= 1).
 */
sym_expr_t* sym_evalf(const sym_expr_t* expr, int n);

/*
 * Expression expansion (core.expand slice: Expr.expand and the expand_*
 * wrappers).  Zero-valued flags mean false; non-zero mean true.
 * sym_expand() uses SymPy's default options (all hints except func/force/
 * factor/exact/frac/numer/denom enabled).  sym_expand_with_options() reads a
 * full option struct; modulus is only applied when has_modulus is non-zero.
 * Failures return NULL with sym_last_status() != SYM_OK.
 */
typedef struct sym_expand_options {
    int deep;
    int power_base;
    int power_exp;
    int mul;
    int log;
    int multinomial;
    int basic;
    int func;
    int force;
    int factor;
    int exact;
    int frac;
    int numer;
    int denom;
    int has_modulus;
    long long modulus;
} sym_expand_options_t;

sym_expr_t* sym_expand(const sym_expr_t* expr);
sym_expr_t* sym_expand_with_options(const sym_expr_t* expr,
                                    const sym_expand_options_t* options);
sym_expr_t* sym_expand_mul(const sym_expr_t* expr, int deep);
sym_expr_t* sym_expand_multinomial(const sym_expr_t* expr, int deep);
sym_expr_t* sym_expand_log(const sym_expr_t* expr, int deep, int force,
                           int factor);
sym_expr_t* sym_expand_power_base(const sym_expr_t* expr, int deep, int force);
sym_expr_t* sym_expand_power_exp(const sym_expr_t* expr, int deep);
sym_expr_t* sym_expand_func(const sym_expr_t* expr, int deep);

/*
 * Propositional logic (sympy.logic.boolalg slice).
 * All functions report failures through NULL / -1 and sym_last_status().
 */
sym_expr_t* sym_boolean_true(void);
sym_expr_t* sym_boolean_false(void);
sym_expr_t* sym_as_boolean(const sym_expr_t* expr);
sym_expr_t* sym_not(const sym_expr_t* expr);
sym_expr_t* sym_and(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_or(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_xor(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_nand(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_nor(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_xnor(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_exclusive(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_implies(const sym_expr_t* a, const sym_expr_t* b);
sym_expr_t* sym_equivalent(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_ite(const sym_expr_t* condition, const sym_expr_t* true_branch,
                    const sym_expr_t* false_branch);

/* Predicates return 1 (true), 0 (false), or -1 on invalid input. */
int sym_is_literal(const sym_expr_t* expr);
int sym_is_nnf(const sym_expr_t* expr, int simplify);
int sym_is_cnf(const sym_expr_t* expr);
int sym_is_dnf(const sym_expr_t* expr);
int sym_is_anf(const sym_expr_t* expr);

/*
 * Conversions. `form` may be NULL/"" (None), "cnf" or "dnf".
 * Boolean flags are 0/1.
 */
sym_expr_t* sym_to_nnf(const sym_expr_t* expr, int simplify, const char* form);
sym_expr_t* sym_to_cnf(const sym_expr_t* expr, int simplify, int force);
sym_expr_t* sym_to_dnf(const sym_expr_t* expr, int simplify, int force);
sym_expr_t* sym_to_anf(const sym_expr_t* expr, int deep);
sym_expr_t* sym_eliminate_implications(const sym_expr_t* expr, const char* form);
sym_expr_t* sym_simplify_logic(const sym_expr_t* expr, const char* form, int deep,
                               int force, const sym_expr_t* dontcare_or_null);

/* conjuncts / disjuncts: caller frees the array with sym_expr_array_free. */
sym_expr_t** sym_conjuncts(const sym_expr_t* expr, size_t* out_count);
sym_expr_t** sym_disjuncts(const sym_expr_t* expr, size_t* out_count);
void sym_expr_array_free(sym_expr_t** items, size_t count);

/* gateinputcount; returns -1 on invalid input. */
long long sym_gateinputcount(const sym_expr_t* expr);

/* term_to_integer / integer_to_term.  integer_to_term result: sym_ints_free. */
long long sym_term_to_integer(const char* bits);
int* sym_integer_to_term(long long value, size_t bits, size_t* out_len);
void sym_ints_free(int* values);

/*
 * Truth tables. `variables` carries the requested variable order (which may
 * omit symbols found in `expr`). When with_inputs is 0, inputs is NULL and
 * ninputs is 0. Free rows with sym_truth_table_free.
 */
typedef struct sym_truth_table_row {
    int* inputs;
    size_t ninputs;
    sym_expr_t* value;
} sym_truth_table_row_t;

sym_truth_table_row_t* sym_truth_table(const sym_expr_t* expr,
                                       const sym_expr_t* const* variables,
                                       size_t nvariables, int with_inputs,
                                       size_t* out_rows);
void sym_truth_table_free(sym_truth_table_row_t* rows, size_t nrows);

/*
 * Quine-McCluskey forms with integer minterm/dontcare indices, and ANF forms.
 * The C++ BoolInput bit-list/partial-dict variants are not exposed here.
 */
sym_expr_t* sym_sop_form(const sym_expr_t* const* variables, size_t nvariables,
                         const int* minterms, size_t nminterms,
                         const int* dontcares, size_t ndontcares);
sym_expr_t* sym_pos_form(const sym_expr_t* const* variables, size_t nvariables,
                         const int* minterms, size_t nminterms,
                         const int* dontcares, size_t ndontcares);
sym_expr_t* sym_anf_form(const sym_expr_t* const* variables, size_t nvariables,
                         const int* truthvalues, size_t ntruthvalues);
int* sym_anf_coeffs(const int* truthvalues, size_t ntruthvalues, size_t* out_len);
sym_expr_t* sym_bool_minterm(long long value, const sym_expr_t* const* variables,
                             size_t nvariables);
sym_expr_t* sym_bool_maxterm(long long value, const sym_expr_t* const* variables,
                             size_t nvariables);
sym_expr_t* sym_bool_monomial(long long value, const sym_expr_t* const* variables,
                              size_t nvariables);

/* Printers. Returned strings are owned by the caller: free with sym_string_free. */
char* sym_str(const sym_expr_t* expr);
char* sym_srepr(const sym_expr_t* expr);
char* sym_latex(const sym_expr_t* expr);
void sym_string_free(char* s);

/*
 * Parsing (sympy.parsing.sympy_parser + sympy.core.sympify).
 * sym_sympify mirrors sympify(str): standard transformations plus convert_xor.
 * sym_parse_expr mirrors parse_expr(str) with standard transformations.
 * sym_parse_expr_ex appends the requested transformations in this order:
 * ImplicitMultiplicationApplication (SYM_PARSE_IMPLICIT), ConvertXor
 * (SYM_PARSE_CONVERT_XOR), Rationalize (SYM_PARSE_RATIONAL).
 * Null input or unknown flag bits -> NULL with SYM_ERR_INVALID_ARGUMENT;
 * parse/evaluation failures -> NULL with SYM_ERR_DOMAIN.
 */
#define SYM_PARSE_IMPLICIT 1u
#define SYM_PARSE_CONVERT_XOR 2u
#define SYM_PARSE_RATIONAL 4u
sym_expr_t* sym_sympify(const char* text);
sym_expr_t* sym_parse_expr(const char* text);
sym_expr_t* sym_parse_expr_ex(const char* text, unsigned int flags);

/*
 * Three-valued assumption query, mirroring `expr.is_<fact>`:
 *   1 = True, 0 = False, -1 = unknown.
 * `fact` is one of the names accepted by SymPy (`positive`, `integer`,
 * `commutative`, ...). An unknown name returns -1 with
 * SYM_ERR_INVALID_ARGUMENT in sym_last_status().
 */
int sym_assumption(const sym_expr_t* expr, const char* fact);

/*
 * Number theory (sympy.ntheory slice).
 * Integer APIs use signed 64-bit values and mirror the C++ headers:
 * failures return 0/-1 and set sym_last_status() != SYM_OK.  Boolean calls
 * return 1 (true), 0 (false) or -1 (error).  Optional-result calls return 1
 * (found), 0 (no solution/root, SymPy None) or -1 (error).  Array-returning
 * calls take a caller buffer/capacity, fill the first min(capacity, count)
 * entries and return the total count (or -1 on error); capacity 0 queries
 * the count with out == NULL allowed.
 */
long long sym_ntheory_prime(long long n);
long long sym_ntheory_primepi(long long n);
long long sym_ntheory_nextprime(long long n, long long ith);
long long sym_ntheory_prevprime(long long n);
long long sym_ntheory_primorial(long long n, int nth);
long long sym_ntheory_composite(long long nth);
long long sym_ntheory_compositepi(long long n);
int sym_ntheory_isprime(long long n);
int sym_ntheory_is_square(long long n);
int sym_ntheory_is_mersenne_prime(long long n);

/* factorint: fills prime/exponent arrays in canonical ascending key order;
 * returns the total factor count. */
long long sym_ntheory_factorint(long long n, long long* out_primes,
                                long long* out_exponents, size_t capacity);
long long sym_ntheory_primefactors(long long n, long long* out,
                                   size_t capacity);
long long sym_ntheory_divisors(long long n, long long* out, size_t capacity);
long long sym_ntheory_proper_divisors(long long n, long long* out,
                                      size_t capacity);
long long sym_ntheory_divisor_count(long long n, long long modulus,
                                    int proper);
long long sym_ntheory_divisor_sigma(long long n, long long k);
long long sym_ntheory_multiplicity(long long p, long long n);
long long sym_ntheory_multiplicity_in_factorial(long long p, long long n);
long long sym_ntheory_totient(long long n);
long long sym_ntheory_reduced_totient(long long n);
long long sym_ntheory_primenu(long long n);
long long sym_ntheory_primeomega(long long n);
long long sym_ntheory_mobius(long long n);
long long sym_ntheory_core(long long n, long long t);
int sym_ntheory_is_perfect(long long n);
int sym_ntheory_is_abundant(long long n);
int sym_ntheory_is_deficient(long long n);
int sym_ntheory_is_amicable(long long m, long long n);
int sym_ntheory_is_carmichael(long long n);
long long sym_ntheory_abundance(long long n);
long long sym_ntheory_dra(long long n, long long b);
long long sym_ntheory_drm(long long n, long long b);

long long sym_ntheory_symmetric_residue(long long a, long long m);
int sym_ntheory_crt(const long long* moduli, const long long* residues,
                    size_t n, int symmetric, int check,
                    long long* out_residue, long long* out_modulus);
int sym_ntheory_solve_congruence(const long long* residues,
                                 const long long* moduli, size_t n,
                                 int symmetric, long long* out_residue,
                                 long long* out_modulus);

long long sym_ntheory_n_order(long long a, long long n);
int sym_ntheory_primitive_root(long long p, long long* out_root);
int sym_ntheory_is_primitive_root(long long a, long long p);
long long sym_ntheory_legendre_symbol(long long a, long long p);
long long sym_ntheory_jacobi_symbol(long long m, long long n);
long long sym_ntheory_quadratic_residues(long long p, long long* out,
                                         size_t capacity);
int sym_ntheory_is_quad_residue(long long a, long long p);
int sym_ntheory_sqrt_mod(long long a, long long p, long long* out_root);
long long sym_ntheory_sqrt_mod_iter(long long a, long long p, long long* out,
                                    size_t capacity);
long long sym_ntheory_digits(long long n, long long base, long long* out,
                             size_t capacity);
int sym_ntheory_is_palindromic(long long n, long long base);

/*
 * Polynomial domains (sympy.polys.domains slice: ZZ, QQ).
 *
 * `sym_domain_t` handles are library-owned singletons; do not free them.
 * QQ values are normalized numerator/denominator pairs (denominator > 0).
 * Functions returning `int` use 1 = success/found/true, 0 = coercion
 * failure, no result or false, and -1 = error with sym_last_status() set.
 * Numeric-returning functions return 0 and set sym_last_status() != SYM_OK
 * on failure (boolean predicates return -1 instead).
 */
typedef struct sym_domain sym_domain_t;
typedef struct sym_poly_qq {
    long long numerator;
    long long denominator;
} sym_poly_qq_t;

const sym_domain_t* sym_domain_zz(void);
const sym_domain_t* sym_domain_qq(void);
const char* sym_domain_rep(const sym_domain_t* dom);
const char* sym_domain_class_name(const sym_domain_t* dom);
const char* sym_domain_alias(const sym_domain_t* dom);
int sym_domain_is_ring(const sym_domain_t* dom);
int sym_domain_is_field(const sym_domain_t* dom);
int sym_domain_is_zz(const sym_domain_t* dom);
int sym_domain_is_qq(const sym_domain_t* dom);
int sym_domain_is_simple(const sym_domain_t* dom);
int sym_domain_is_pid(const sym_domain_t* dom);
int sym_domain_is_numerical(const sym_domain_t* dom);
int sym_domain_is_conjugate(const sym_domain_t* dom);
int sym_domain_is_exact(const sym_domain_t* dom);
int sym_domain_has_assoc_ring(const sym_domain_t* dom);
int sym_domain_has_assoc_field(const sym_domain_t* dom);
int sym_domain_has_characteristic_zero(const sym_domain_t* dom);
long long sym_domain_characteristic(const sym_domain_t* dom);
const sym_domain_t* sym_domain_get_ring(const sym_domain_t* dom);
const sym_domain_t* sym_domain_get_field(const sym_domain_t* dom);
const sym_domain_t* sym_domain_unify(const sym_domain_t* a,
                                     const sym_domain_t* b);
int sym_domain_equal(const sym_domain_t* a, const sym_domain_t* b);

/* from_expr: 1 = success, 0 = CoercionFailed, -1 = error. */
int sym_domain_zz_from_expr(const sym_expr_t* expr, long long* out_value);
sym_expr_t* sym_domain_zz_to_expr(long long value);
int sym_domain_qq_from_expr(const sym_expr_t* expr,
                            sym_poly_qq_t* out_value);
sym_expr_t* sym_domain_qq_to_expr(const sym_poly_qq_t* value);

/* ZZ arithmetic. */
long long sym_domain_zz_add(long long a, long long b);
long long sym_domain_zz_sub(long long a, long long b);
long long sym_domain_zz_mul(long long a, long long b);
long long sym_domain_zz_pow(long long a, long long exponent);
long long sym_domain_zz_neg(long long a);
long long sym_domain_zz_abs(long long a);
long long sym_domain_zz_quo(long long a, long long b);
long long sym_domain_zz_rem(long long a, long long b);
long long sym_domain_zz_exquo(long long a, long long b);
long long sym_domain_zz_invert(long long a, long long mod);
long long sym_domain_zz_revert(long long a);
long long sym_domain_zz_gcd(long long a, long long b);
long long sym_domain_zz_lcm(long long a, long long b);
long long sym_domain_zz_sqrt(long long a);
long long sym_domain_zz_factorial(long long n);
long long sym_domain_zz_canonical_unit(long long a);
int sym_domain_zz_is_unit(long long a);
int sym_domain_zz_is_square(long long a);
int sym_domain_zz_exsqrt(long long a, long long* out_root);
int sym_domain_zz_is_zero(long long a);
int sym_domain_zz_is_one(long long a);
int sym_domain_zz_is_positive(long long a);
int sym_domain_zz_is_negative(long long a);
int sym_domain_zz_is_nonpositive(long long a);
int sym_domain_zz_is_nonnegative(long long a);
int sym_domain_zz_div(long long a, long long b, long long* out_q,
                      long long* out_r);
int sym_domain_zz_gcdex(long long a, long long b, long long* out_s,
                        long long* out_t, long long* out_g);
int sym_domain_zz_half_gcdex(long long a, long long b, long long* out_s,
                             long long* out_h);
int sym_domain_zz_cofactors(long long a, long long b, long long* out_g,
                            long long* out_ca, long long* out_cb);
/* convert_from: 1 = success, 0 = CoercionFailed, -1 = error. */
int sym_domain_zz_convert_from_qq(const sym_poly_qq_t* value,
                                  long long* out_value);

/* QQ arithmetic.  `out_*` may not alias inputs. */
int sym_domain_qq_make(long long numerator, long long denominator,
                       sym_poly_qq_t* out_value);
int sym_domain_qq_add(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_sub(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_mul(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_pow(const sym_poly_qq_t* a, long long exponent,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_neg(const sym_poly_qq_t* a, sym_poly_qq_t* out_value);
int sym_domain_qq_abs(const sym_poly_qq_t* a, sym_poly_qq_t* out_value);
int sym_domain_qq_quo(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_rem(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_exquo(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                        sym_poly_qq_t* out_value);
int sym_domain_qq_div(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_q, sym_poly_qq_t* out_r);
int sym_domain_qq_invert(const sym_poly_qq_t* a, const sym_poly_qq_t* mod,
                         sym_poly_qq_t* out_value);
int sym_domain_qq_revert(const sym_poly_qq_t* a, sym_poly_qq_t* out_value);
int sym_domain_qq_is_unit(const sym_poly_qq_t* a);
int sym_domain_qq_gcd(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_lcm(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value);
int sym_domain_qq_gcdex(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                        sym_poly_qq_t* out_s, sym_poly_qq_t* out_t,
                        sym_poly_qq_t* out_g);
int sym_domain_qq_canonical_unit(const sym_poly_qq_t* a,
                                 sym_poly_qq_t* out_value);
int sym_domain_qq_conjugate(const sym_poly_qq_t* a,
                            sym_poly_qq_t* out_value);
int sym_domain_qq_is_square(const sym_poly_qq_t* a);
int sym_domain_qq_exsqrt(const sym_poly_qq_t* a, sym_poly_qq_t* out_root);
int sym_domain_qq_is_zero(const sym_poly_qq_t* a);
int sym_domain_qq_is_one(const sym_poly_qq_t* a);
int sym_domain_qq_is_positive(const sym_poly_qq_t* a);
int sym_domain_qq_is_negative(const sym_poly_qq_t* a);
int sym_domain_qq_is_nonpositive(const sym_poly_qq_t* a);
int sym_domain_qq_is_nonnegative(const sym_poly_qq_t* a);
int sym_domain_qq_convert_from_zz(long long value, sym_poly_qq_t* out_value);

/*
 * Polynomials (sympy.polys.polytools slice: sparse multivariate Poly over
 * ZZ/QQ).  `sym_poly_t` is an opaque handle freed with sym_poly_free.
 * `gens` is an array of ngens C strings (NULL/ngens==0 means auto-detect);
 * `domain` is NULL/"" (auto), "ZZ"/"Z", or "QQ"/"Q".
 * Boolean/int functions use 1 = true/success, 0 = false/no-result, -1 = error.
 * Functions returning handles return NULL on failure with sym_last_status().
 */
typedef struct sym_poly sym_poly_t;

sym_poly_t* sym_poly_from_expr(const sym_expr_t* expr,
                               const char* const* gens, size_t ngens,
                               const char* domain);
/* exponents has nterms*ngens entries in row-major order. */
sym_poly_t* sym_poly_from_dict(const char* const* gens, size_t ngens,
                               const int* exponents,
                               const long long* numerators,
                               const long long* denominators,
                               size_t nterms, const char* domain);
sym_poly_t* sym_poly_zero(const char* const* gens, size_t ngens,
                          const char* domain);
sym_poly_t* sym_poly_one(const char* const* gens, size_t ngens,
                         const char* domain);
void sym_poly_free(sym_poly_t* poly);

char* sym_poly_str(const sym_poly_t* poly);
sym_expr_t* sym_poly_as_expr(const sym_poly_t* poly);
char* sym_poly_domain_name(const sym_poly_t* poly);
sym_expr_t* sym_poly_lc(const sym_poly_t* poly);
sym_expr_t* sym_poly_tc(const sym_poly_t* poly);
sym_expr_t* sym_poly_content(const sym_poly_t* poly);
long long sym_poly_length(const sym_poly_t* poly);
long long sym_poly_degree(const sym_poly_t* poly, int gen);
long long sym_poly_total_degree(const sym_poly_t* poly);
/* Returns 1 and sets *out_order, 0 when homogeneous_order is None, else -1. */
int sym_poly_homogeneous_order(const sym_poly_t* poly, long long* out_order);
int sym_poly_eq(const sym_poly_t* a, const sym_poly_t* b, int strict);

int sym_poly_is_zero(const sym_poly_t* poly);
int sym_poly_is_one(const sym_poly_t* poly);
int sym_poly_is_monic(const sym_poly_t* poly);
int sym_poly_is_primitive(const sym_poly_t* poly);
int sym_poly_is_ground(const sym_poly_t* poly);
int sym_poly_is_linear(const sym_poly_t* poly);
int sym_poly_is_quadratic(const sym_poly_t* poly);
int sym_poly_is_monomial(const sym_poly_t* poly);
int sym_poly_is_homogeneous(const sym_poly_t* poly);
int sym_poly_is_univariate(const sym_poly_t* poly);
int sym_poly_is_multivariate(const sym_poly_t* poly);
int sym_poly_is_sqf(const sym_poly_t* poly);

sym_poly_t* sym_poly_add(const sym_poly_t* a, const sym_poly_t* b);
sym_poly_t* sym_poly_sub(const sym_poly_t* a, const sym_poly_t* b);
sym_poly_t* sym_poly_mul(const sym_poly_t* a, const sym_poly_t* b);
sym_poly_t* sym_poly_neg(const sym_poly_t* poly);
sym_poly_t* sym_poly_abs(const sym_poly_t* poly);
sym_poly_t* sym_poly_sqr(const sym_poly_t* poly);
sym_poly_t* sym_poly_pow(const sym_poly_t* poly, int exponent);
sym_poly_t* sym_poly_add_ground(const sym_poly_t* poly, const sym_expr_t* ground);
sym_poly_t* sym_poly_sub_ground(const sym_poly_t* poly, const sym_expr_t* ground);
sym_poly_t* sym_poly_mul_ground(const sym_poly_t* poly, const sym_expr_t* ground);

/* Division: 1 = success, -1 = error (outputs set to NULL on failure). */
int sym_poly_div(const sym_poly_t* f, const sym_poly_t* g, int auto_flag,
                 sym_poly_t** out_q, sym_poly_t** out_r);
sym_poly_t* sym_poly_rem(const sym_poly_t* f, const sym_poly_t* g, int auto_flag);
sym_poly_t* sym_poly_quo(const sym_poly_t* f, const sym_poly_t* g, int auto_flag);
sym_poly_t* sym_poly_exquo(const sym_poly_t* f, const sym_poly_t* g, int auto_flag);
sym_poly_t* sym_poly_gcd(const sym_poly_t* a, const sym_poly_t* b);
sym_poly_t* sym_poly_lcm(const sym_poly_t* a, const sym_poly_t* b);
/* Returns cofactors (cff, cfg) with h = gcd(f, g) and h*cff = f, h*cfg = g. */
int sym_poly_cofactors(const sym_poly_t* f, const sym_poly_t* g,
                       sym_poly_t** out_cff, sym_poly_t** out_cfg);
/* Returns primitive content and primitive part via out parameters. */
int sym_poly_primitive(const sym_poly_t* poly, sym_expr_t** out_content,
                       sym_poly_t** out_primitive);
sym_poly_t* sym_poly_monic(const sym_poly_t* poly, int auto_flag);
sym_poly_t* sym_poly_diff(const sym_poly_t* poly, int gen, int times);
/* Exactly one of out_poly/out_expr becomes non-NULL on success. */
int sym_poly_eval(const sym_poly_t* poly, const char* gen,
                  const sym_expr_t* value, int auto_flag,
                  sym_poly_t** out_poly, sym_expr_t** out_expr);
sym_poly_t* sym_poly_homogenize(const sym_poly_t* poly, const char* s);
sym_poly_t* sym_poly_sqf_part(const sym_poly_t* poly);
sym_expr_t* sym_poly_resultant(const sym_poly_t* a, const sym_poly_t* b);
sym_expr_t* sym_poly_discriminant(const sym_poly_t* poly);

void sym_expr_free(sym_expr_t* expr);

#ifdef __cplusplus
}
#endif

#endif /* SYMCPP_SYMCPP_H */