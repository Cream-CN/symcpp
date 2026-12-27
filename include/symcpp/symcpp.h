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

void sym_expr_free(sym_expr_t* expr);

#ifdef __cplusplus
}
#endif

#endif /* SYMCPP_SYMCPP_H */