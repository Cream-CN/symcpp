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
sym_expr_t* sym_add(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_mul(const sym_expr_t* const* args, size_t nargs);
sym_expr_t* sym_pow(const sym_expr_t* base, const sym_expr_t* exp);

/*
 * Numerical evaluation: equivalent to Expr.evalf(n) with default options.
 * `n` is the requested number of decimal digits (n >= 1).
 */
sym_expr_t* sym_evalf(const sym_expr_t* expr, int n);

/* Printers. Returned strings are owned by the caller: free with sym_string_free. */
char* sym_str(const sym_expr_t* expr);
char* sym_srepr(const sym_expr_t* expr);
void sym_string_free(char* s);

/*
 * Three-valued assumption query, mirroring `expr.is_<fact>`:
 *   1 = True, 0 = False, -1 = unknown.
 * `fact` is one of the names accepted by SymPy (`positive`, `integer`,
 * `commutative`, ...). An unknown name returns -1 with
 * SYM_ERR_INVALID_ARGUMENT in sym_last_status().
 */
int sym_assumption(const sym_expr_t* expr, const char* fact);

void sym_expr_free(sym_expr_t* expr);

#ifdef __cplusplus
}
#endif

#endif /* SYMCPP_SYMCPP_H */