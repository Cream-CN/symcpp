/* SymC++ C ABI smoke test (compiled as C, not C++). */
#include <stdio.h>
#include <string.h>

#include "symcpp/symcpp.h"

int main(void) {
    sym_expr_t* x = sym_symbol("x");
    sym_expr_t* one = sym_integer(1);
    sym_expr_t* two = sym_integer(2);
    if (!x || !one || !two) {
        fprintf(stderr, "constructor failed: %s\n", sym_status_message(sym_last_status()));
        return 1;
    }

    const sym_expr_t* sum_args[2];
    sum_args[0] = x;
    sum_args[1] = one;
    sym_expr_t* sum = sym_add(sum_args, 2);
    if (!sum) {
        fprintf(stderr, "sym_add failed: %s\n", sym_status_message(sym_last_status()));
        return 2;
    }
    char* s = sym_str(sum);
    if (!s || strcmp(s, "x + 1") != 0) {
        fprintf(stderr, "str mismatch: %s\n", s ? s : "(null)");
        return 3;
    }
    char* r = sym_srepr(sum);
    if (!r || strcmp(r, "Add(Integer(1), Symbol('x'))") != 0) {
        fprintf(stderr, "srepr mismatch: %s\n", r ? r : "(null)");
        return 4;
    }
    sym_string_free(s);
    sym_string_free(r);
    sym_expr_free(sum);

    const sym_expr_t* mul_args[2];
    mul_args[0] = two;
    mul_args[1] = x;
    sym_expr_t* prod = sym_mul(mul_args, 2);
    sym_expr_t* square = sym_pow(x, two);
    const sym_expr_t* poly_args[3];
    poly_args[0] = square;
    poly_args[1] = prod;
    poly_args[2] = one;
    sym_expr_t* poly = sym_add(poly_args, 3);
    char* ps = sym_str(poly);
    if (!ps || strcmp(ps, "x**2 + 2*x + 1") != 0) {
        fprintf(stderr, "poly str mismatch: %s\n", ps ? ps : "(null)");
        return 5;
    }
    sym_string_free(ps);
    sym_expr_free(poly);
    sym_expr_free(square);
    sym_expr_free(prod);

    sym_expr_t* iunit = sym_imaginary_unit();
    sym_expr_t* neg4 = sym_integer(-4);
    sym_expr_t* half = sym_rational(1, 2);
    sym_expr_t* root = sym_pow(neg4, half);
    char* is = sym_str(iunit);
    char* rstr = sym_str(root);
    char* rrepr = sym_srepr(root);
    if (!is || strcmp(is, "I") != 0) {
        fprintf(stderr, "I str mismatch: %s\n", is ? is : "(null)");
        return 8;
    }
    if (!rstr || strcmp(rstr, "2*I") != 0) {
        fprintf(stderr, "sqrt(-4) str mismatch: %s\n", rstr ? rstr : "(null)");
        return 9;
    }
    if (!rrepr || strcmp(rrepr, "Mul(Integer(2), I)") != 0) {
        fprintf(stderr, "sqrt(-4) srepr mismatch: %s\n", rrepr ? rrepr : "(null)");
        return 10;
    }
    sym_string_free(is);
    sym_string_free(rstr);
    sym_string_free(rrepr);
    sym_expr_free(root);
    sym_expr_free(half);
    sym_expr_free(neg4);
    sym_expr_free(iunit);

    sym_expr_t* bad = sym_rational(1, 0);
    if (bad != NULL || sym_last_status() != SYM_ERR_DOMAIN) {
        fprintf(stderr, "expected domain error for 1/0\n");
        return 6;
    }
    if (sym_symbol(NULL) != NULL || sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
        fprintf(stderr, "expected invalid argument for NULL name\n");
        return 7;
    }

    /* Assumptions: 2 is a positive even integer, x is a plain symbol. */
    if (sym_assumption(two, "positive") != 1 || sym_assumption(two, "even") != 1 ||
        sym_assumption(two, "integer") != 1 || sym_assumption(two, "zero") != 0) {
        fprintf(stderr, "assumption on Integer(2) mismatch\n");
        return 11;
    }
    if (sym_assumption(x, "commutative") != 1 || sym_assumption(x, "number") != 0 ||
        sym_assumption(x, "positive") != -1 || sym_last_status() != SYM_OK) {
        fprintf(stderr, "assumption on Symbol('x') mismatch\n");
        return 12;
    }
    if (sym_assumption(two, "no_such_fact") != -1 ||
        sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
        fprintf(stderr, "expected invalid argument for unknown fact\n");
        return 13;
    }

    /* evalf: N(2, 15) -> 2.00000000000000, symbols stay symbolic. */
    sym_expr_t* n2 = sym_evalf(two, 15);
    char* n2s = n2 ? sym_str(n2) : NULL;
    char* n2r = n2 ? sym_srepr(n2) : NULL;
    if (!n2s || strcmp(n2s, "2.00000000000000") != 0) {
        fprintf(stderr, "evalf str mismatch: %s\n", n2s ? n2s : "(null)");
        return 14;
    }
    if (!n2r || strcmp(n2r, "Float('2.0', precision=53)") != 0) {
        fprintf(stderr, "evalf srepr mismatch: %s\n", n2r ? n2r : "(null)");
        return 15;
    }
    sym_string_free(n2s);
    sym_string_free(n2r);
    sym_expr_free(n2);
    sym_expr_t* nx = sym_evalf(x, 15);
    char* nxs = nx ? sym_str(nx) : NULL;
    if (!nxs || strcmp(nxs, "x") != 0) {
        fprintf(stderr, "evalf symbol str mismatch: %s\n", nxs ? nxs : "(null)");
        return 16;
    }
    sym_string_free(nxs);
    sym_expr_free(nx);
    if (sym_evalf(NULL, 15) != NULL || sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
        fprintf(stderr, "expected invalid argument for NULL evalf expr\n");
        return 17;
    }
    if (sym_evalf(two, 0) != NULL || sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
        fprintf(stderr, "expected invalid argument for evalf n < 1\n");
        return 18;
    }

    sym_expr_free(two);
    sym_expr_free(one);
    sym_expr_free(x);
    printf("capi smoke: ok\n");
    return 0;
}