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
    char* rlatex = sym_latex(root);
    if (!rlatex || strcmp(rlatex, "2 i") != 0) {
        fprintf(stderr, "sqrt(-4) latex mismatch: %s\n", rlatex ? rlatex : "(null)");
        return 71;
    }
    sym_string_free(rlatex);
    if (sym_latex(NULL) != NULL || sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
        fprintf(stderr, "expected invalid argument for sym_latex(NULL)\n");
        return 72;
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

    /* logic.boolalg C ABI. */
    {
        sym_expr_t* y = sym_symbol("y");
        sym_expr_t* z = sym_symbol("z");
        sym_expr_t* bt = sym_boolean_true();
        sym_expr_t* bf = sym_boolean_false();
        sym_expr_t* not_x = sym_not(x);
        sym_expr_t* not_y = sym_not(y);
        const sym_expr_t* xy[2] = {x, y};
        const sym_expr_t* x_ny[2];
        const sym_expr_t* xyz[3] = {x, y, z};
        sym_expr_t* and_xy = sym_and(xy, 2);
        sym_expr_t* or_xy = sym_or(xy, 2);
        sym_expr_t* or_xny;
        sym_expr_t* xor_xy = sym_xor(xy, 2);
        sym_expr_t* nand_xy = sym_nand(xy, 2);
        sym_expr_t* nor_xy = sym_nor(xy, 2);
        sym_expr_t* xnor_xy = sym_xnor(xy, 2);
        sym_expr_t* equiv_xy = sym_equivalent(xy, 2);
        sym_expr_t* impl_xy = sym_implies(x, y);
        sym_expr_t* ite_xyf = sym_ite(x, y, bf);
        sym_expr_t* cnf_impl;
        sym_expr_t* dnf_impl;
        sym_expr_t* nnf_impl;
        sym_expr_t* anf_not;
        sym_expr_t* asx;
        sym_expr_t* simp;
        char* s;
        if (!y || !z || !bt || !bf || !not_x || !not_y || !and_xy || !or_xy ||
            !xor_xy || !nand_xy || !nor_xy || !xnor_xy || !equiv_xy || !impl_xy ||
            !ite_xyf) {
            fprintf(stderr, "bool constructors failed\n");
            return 19;
        }
        s = sym_str(bt);
        if (!s || strcmp(s, "True") != 0) {
            fprintf(stderr, "BooleanTrue str mismatch: %s\n", s ? s : "(null)");
            return 20;
        }
        sym_string_free(s);
        s = sym_str(bf);
        if (!s || strcmp(s, "False") != 0) {
            fprintf(stderr, "BooleanFalse str mismatch: %s\n", s ? s : "(null)");
            return 21;
        }
        sym_string_free(s);
        if (sym_assumption(bt, "zero") != -1 || sym_last_status() != SYM_OK) {
            fprintf(stderr, "BooleanTrue.is_zero should be unknown\n");
            return 22;
        }
        s = sym_str(not_x);
        if (!s || strcmp(s, "~x") != 0) {
            fprintf(stderr, "sym_not str mismatch: %s\n", s ? s : "(null)");
            return 23;
        }
        sym_string_free(s);
        s = sym_str(and_xy);
        if (!s || strcmp(s, "x & y") != 0) {
            fprintf(stderr, "sym_and str mismatch: %s\n", s ? s : "(null)");
            return 24;
        }
        sym_string_free(s);
        x_ny[0] = x;
        x_ny[1] = not_y;
        or_xny = sym_or(x_ny, 2);
        if (!or_xny) {
            fprintf(stderr, "sym_or failed\n");
            return 25;
        }
        s = sym_str(or_xny);
        if (!s || strcmp(s, "x | ~y") != 0) {
            fprintf(stderr, "sym_or str mismatch: %s\n", s ? s : "(null)");
            return 26;
        }
        sym_string_free(s);
        s = sym_str(xor_xy);
        if (!s || strcmp(s, "x ^ y") != 0) {
            fprintf(stderr, "sym_xor str mismatch: %s\n", s ? s : "(null)");
            return 27;
        }
        sym_string_free(s);
        s = sym_str(nand_xy);
        if (!s || strcmp(s, "~(x & y)") != 0) {
            fprintf(stderr, "sym_nand str mismatch: %s\n", s ? s : "(null)");
            return 28;
        }
        sym_string_free(s);
        s = sym_str(nor_xy);
        if (!s || strcmp(s, "~(x | y)") != 0) {
            fprintf(stderr, "sym_nor str mismatch: %s\n", s ? s : "(null)");
            return 29;
        }
        sym_string_free(s);
        s = sym_str(xnor_xy);
        if (!s || strcmp(s, "~(x ^ y)") != 0) {
            fprintf(stderr, "sym_xnor str mismatch: %s\n", s ? s : "(null)");
            return 30;
        }
        sym_string_free(s);
        s = sym_str(equiv_xy);
        if (!s || strcmp(s, "Equivalent(x, y)") != 0) {
            fprintf(stderr, "sym_equivalent str mismatch: %s\n", s ? s : "(null)");
            return 31;
        }
        sym_string_free(s);
        s = sym_str(impl_xy);
        if (!s || strcmp(s, "Implies(x, y)") != 0) {
            fprintf(stderr, "sym_implies str mismatch: %s\n", s ? s : "(null)");
            return 32;
        }
        sym_string_free(s);
        s = sym_str(ite_xyf);
        if (!s || strcmp(s, "ITE(x, y, False)") != 0) {
            fprintf(stderr, "sym_ite str mismatch: %s\n", s ? s : "(null)");
            return 33;
        }
        sym_string_free(s);

        if (sym_is_literal(not_x) != 1 || sym_is_literal(and_xy) != 0 ||
            sym_is_cnf(and_xy) != 1 || sym_is_dnf(or_xy) != 1 ||
            sym_is_cnf(xor_xy) != 0 || sym_is_dnf(xor_xy) != 0 ||
            sym_is_anf(xor_xy) != 1 || sym_is_nnf(xor_xy, 1) != 0 ||
            sym_is_nnf(not_x, 1) != 1) {
            fprintf(stderr, "predicate mismatch\n");
            return 34;
        }
        cnf_impl = sym_to_cnf(impl_xy, 0, 0);
        dnf_impl = sym_to_dnf(impl_xy, 0, 0);
        nnf_impl = sym_to_nnf(impl_xy, 1, NULL);
        anf_not = sym_to_anf(not_x, 1);
        s = sym_str(cnf_impl);
        if (!cnf_impl || !s || strcmp(s, "y | ~x") != 0) {
            fprintf(stderr, "sym_to_cnf str mismatch: %s\n", s ? s : "(null)");
            return 35;
        }
        sym_string_free(s);
        s = sym_str(dnf_impl);
        if (!dnf_impl || !s || strcmp(s, "y | ~x") != 0) {
            fprintf(stderr, "sym_to_dnf str mismatch: %s\n", s ? s : "(null)");
            return 36;
        }
        sym_string_free(s);
        s = sym_str(nnf_impl);
        if (!nnf_impl || !s || strcmp(s, "y | ~x") != 0) {
            fprintf(stderr, "sym_to_nnf str mismatch: %s\n", s ? s : "(null)");
            return 37;
        }
        sym_string_free(s);
        s = sym_str(anf_not);
        if (!anf_not || !s || strcmp(s, "x ^ True") != 0) {
            fprintf(stderr, "sym_to_anf str mismatch: %s\n", s ? s : "(null)");
            return 38;
        }
        sym_string_free(s);

        asx = sym_as_boolean(x);
        s = sym_str(asx);
        if (!asx || !s || strcmp(s, "x") != 0) {
            fprintf(stderr, "sym_as_boolean mismatch: %s\n", s ? s : "(null)");
            return 39;
        }
        sym_string_free(s);
        if (sym_as_boolean(two) != NULL || sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "sym_as_boolean(2) should fail with domain error\n");
            return 40;
        }
        if (sym_gateinputcount(xor_xy) != 2 ||
            sym_gateinputcount(two) != -1 ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "sym_gateinputcount mismatch\n");
            return 41;
        }

        {
            size_t n = 0;
            sym_expr_t** parts = sym_conjuncts(and_xy, &n);
            if (!parts || n != 2) {
                fprintf(stderr, "sym_conjuncts mismatch\n");
                return 42;
            }
            sym_expr_array_free(parts, n);
            parts = sym_disjuncts(or_xy, &n);
            if (!parts || n != 2) {
                fprintf(stderr, "sym_disjuncts mismatch\n");
                return 43;
            }
            sym_expr_array_free(parts, n);
        }

        {
            const sym_expr_t* or_args[2];
            sym_expr_t* expr;
            or_args[0] = or_xy;
            or_args[1] = or_xny;
            expr = sym_and(or_args, 2);
            simp = sym_simplify_logic(expr, "", 1, 0, NULL);
            s = sym_str(simp);
            if (!s || strcmp(s, "x") != 0) {
                fprintf(stderr, "sym_simplify_logic mismatch: %s\n", s ? s : "(null)");
                return 44;
            }
            sym_string_free(s);
            sym_expr_free(simp);
            sym_expr_free(expr);
        }

        {
            size_t nrows = 0;
            size_t i;
            sym_truth_table_row_t* rows =
                sym_truth_table(or_xy, xy, 2, 1, &nrows);
            if (!rows || nrows != 4) {
                fprintf(stderr, "sym_truth_table size mismatch\n");
                return 45;
            }
            for (i = 0; i < 4; ++i) {
                const char* want = (i == 0) ? "False" : "True";
                char* vs = sym_str(rows[i].value);
                int b0 = (int)(i >> 1) & 1;
                int b1 = (int)i & 1;
                if (!vs || strcmp(vs, want) != 0 ||
                    rows[i].ninputs != 2 || rows[i].inputs[0] != b0 ||
                    rows[i].inputs[1] != b1) {
                    fprintf(stderr, "sym_truth_table row %u mismatch\n", (unsigned)i);
                    return 46;
                }
                sym_string_free(vs);
            }
            sym_truth_table_free(rows, nrows);
            rows = sym_truth_table(or_xy, xy, 2, 0, &nrows);
            if (!rows || nrows != 4 || rows[0].inputs != NULL ||
                rows[0].ninputs != 0) {
                fprintf(stderr, "sym_truth_table no-input mismatch\n");
                return 47;
            }
            sym_truth_table_free(rows, nrows);
        }

        if (sym_term_to_integer("1010") != 10 ||
            sym_term_to_integer("") != -1 ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "sym_term_to_integer mismatch\n");
            return 48;
        }
        {
            size_t len = 0;
            int* term = sym_integer_to_term(5, 4, &len);
            if (!term || len != 4 || term[0] != 0 || term[1] != 1 ||
                term[2] != 0 || term[3] != 1) {
                fprintf(stderr, "sym_integer_to_term mismatch\n");
                return 49;
            }
            sym_ints_free(term);
        }

        {
            const int mins[2] = {1, 3};
            const int tv[4] = {0, 1, 1, 0};
            sym_expr_t* sop = sym_sop_form(xy, 2, mins, 2, NULL, 0);
            sym_expr_t* pos = sym_pos_form(xy, 2, mins, 2, NULL, 0);
            sym_expr_t* anf = sym_anf_form(xy, 2, tv, 4);
            sym_expr_t* mt = sym_bool_minterm(6, xyz, 3);
            size_t coeff_len = 0;
            int* coeffs = sym_anf_coeffs(tv, 4, &coeff_len);
            s = sym_str(sop);
            if (!sop || !s || strcmp(s, "y") != 0) {
                fprintf(stderr, "sym_sop_form mismatch: %s\n", s ? s : "(null)");
                return 50;
            }
            sym_string_free(s);
            s = sym_str(pos);
            if (!pos || !s || strcmp(s, "y") != 0) {
                fprintf(stderr, "sym_pos_form mismatch: %s\n", s ? s : "(null)");
                return 51;
            }
            sym_string_free(s);
            s = sym_str(anf);
            if (!anf || !s || strcmp(s, "x ^ y") != 0) {
                fprintf(stderr, "sym_anf_form mismatch: %s\n", s ? s : "(null)");
                return 52;
            }
            sym_string_free(s);
            s = sym_str(mt);
            if (!mt || !s || strcmp(s, "x & y & ~z") != 0) {
                fprintf(stderr, "sym_bool_minterm mismatch: %s\n", s ? s : "(null)");
                return 53;
            }
            sym_string_free(s);
            if (!coeffs || coeff_len != 4 || coeffs[0] != 0 || coeffs[1] != 1 ||
                coeffs[2] != 1 || coeffs[3] != 0) {
                fprintf(stderr, "sym_anf_coeffs mismatch\n");
                return 54;
            }
            sym_ints_free(coeffs);
            sym_expr_free(sop);
            sym_expr_free(pos);
            sym_expr_free(anf);
            sym_expr_free(mt);
        }

        {
            const sym_expr_t* bad_args[2];
            bad_args[0] = x;
            bad_args[1] = NULL;
            if (sym_and(bad_args, 2) != NULL ||
                sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
                fprintf(stderr, "sym_and NULL arg should be invalid\n");
                return 56;
            }
        }

        {
            sym_expr_t* e = sym_exp1();
            sym_expr_t* p = sym_pi();
            sym_expr_t* iunit = sym_imaginary_unit();
            const sym_expr_t* pi_i_args[2];
            sym_expr_t* pi_i;
            sym_expr_t* ex;
            sym_expr_t* lg;
            sym_expr_t* eval_e;
            char* es;
            pi_i_args[0] = p;
            pi_i_args[1] = iunit;
            pi_i = sym_mul(pi_i_args, 2);
            ex = sym_exp(pi_i);
            lg = sym_log(e);
            eval_e = sym_evalf(e, 15);
            es = ex ? sym_str(ex) : NULL;
            if (!e || !p || !pi_i || !ex || !es || strcmp(es, "-1") != 0) {
                fprintf(stderr, "sym_exp(I*pi) mismatch: %s\n", es ? es : "(null)");
                return 57;
            }
            sym_string_free(es);
            es = lg ? sym_str(lg) : NULL;
            if (!lg || !es || strcmp(es, "1") != 0) {
                fprintf(stderr, "sym_log(E) mismatch: %s\n", es ? es : "(null)");
                return 58;
            }
            sym_string_free(es);
            es = eval_e ? sym_str(eval_e) : NULL;
            if (!eval_e || !es || strcmp(es, "2.71828182845905") != 0) {
                fprintf(stderr, "sym_evalf(E) mismatch: %s\n", es ? es : "(null)");
                return 59;
            }
            sym_string_free(es);
            if (sym_log(NULL) != NULL ||
                sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
                fprintf(stderr, "sym_log(NULL) should be invalid\n");
                return 60;
            }
            sym_expr_free(eval_e);
            sym_expr_free(lg);
            sym_expr_free(ex);
            sym_expr_free(pi_i);
            sym_expr_free(iunit);
            sym_expr_free(p);
            sym_expr_free(e);
        }

        /* functions.combinatorial factorials slice C ABI. */
        {
            sym_expr_t* z = sym_zoo();
            sym_expr_t* three = sym_integer(3);
            sym_expr_t* four = sym_integer(4);
            sym_expr_t* five = sym_integer(5);
            sym_expr_t* half = sym_rational(1, 2);
            sym_expr_t* f5 = sym_factorial(five);
            sym_expr_t* sf4 = sym_subfactorial(four);
            sym_expr_t* df5 = sym_factorial2(five);
            sym_expr_t* rf_x3 = sym_rising_factorial(x, three);
            sym_expr_t* ff_2x = sym_falling_factorial(two, x);
            sym_expr_t* bin52 = sym_binomial(five, two);
            char* cs;
            if (!z || !three || !four || !five || !half || !f5 || !sf4 ||
                !df5 || !rf_x3 || !ff_2x || !bin52) {
                fprintf(stderr, "combinatorial constructors failed\n");
                return 61;
            }
            cs = sym_str(z);
            if (!cs || strcmp(cs, "zoo") != 0) {
                fprintf(stderr, "sym_zoo str mismatch: %s\n", cs ? cs : "(null)");
                return 62;
            }
            sym_string_free(cs);
            if (sym_assumption(z, "infinite") != 1 ||
                sym_assumption(z, "finite") != 0) {
                fprintf(stderr, "sym_zoo assumption mismatch\n");
                return 63;
            }
            cs = sym_str(f5);
            if (!cs || strcmp(cs, "120") != 0) {
                fprintf(stderr, "sym_factorial(5) mismatch: %s\n", cs ? cs : "(null)");
                return 64;
            }
            sym_string_free(cs);
            cs = sym_str(sf4);
            if (!cs || strcmp(cs, "9") != 0) {
                fprintf(stderr, "sym_subfactorial(4) mismatch: %s\n", cs ? cs : "(null)");
                return 65;
            }
            sym_string_free(cs);
            cs = sym_str(df5);
            if (!cs || strcmp(cs, "15") != 0) {
                fprintf(stderr, "sym_factorial2(5) mismatch: %s\n", cs ? cs : "(null)");
                return 66;
            }
            sym_string_free(cs);
            cs = sym_str(rf_x3);
            if (!cs || strcmp(cs, "x*(x + 1)*(x + 2)") != 0) {
                fprintf(stderr, "sym_rising_factorial mismatch: %s\n", cs ? cs : "(null)");
                return 67;
            }
            sym_string_free(cs);
            cs = sym_str(ff_2x);
            if (!cs || strcmp(cs, "FallingFactorial(2, x)") != 0) {
                fprintf(stderr, "sym_falling_factorial mismatch: %s\n", cs ? cs : "(null)");
                return 68;
            }
            sym_string_free(cs);
            cs = sym_str(bin52);
            if (!cs || strcmp(cs, "10") != 0) {
                fprintf(stderr, "sym_binomial mismatch: %s\n", cs ? cs : "(null)");
                return 69;
            }
            sym_string_free(cs);
            if (sym_factorial2(half) != NULL ||
                sym_last_status() != SYM_ERR_DOMAIN) {
                fprintf(stderr, "sym_factorial2(1/2) should fail with domain error\n");
                return 70;
            }
            sym_expr_free(bin52);
            sym_expr_free(ff_2x);
            sym_expr_free(rf_x3);
            sym_expr_free(df5);
            sym_expr_free(sf4);
            sym_expr_free(f5);
            sym_expr_free(half);
            sym_expr_free(five);
            sym_expr_free(four);
            sym_expr_free(three);
            sym_expr_free(z);
        }
        sym_expr_free(asx);
        sym_expr_free(anf_not);
        sym_expr_free(nnf_impl);
        sym_expr_free(dnf_impl);
        sym_expr_free(cnf_impl);
        sym_expr_free(ite_xyf);
        sym_expr_free(impl_xy);
        sym_expr_free(equiv_xy);
        sym_expr_free(xnor_xy);
        sym_expr_free(nor_xy);
        sym_expr_free(nand_xy);
        sym_expr_free(xor_xy);
        sym_expr_free(or_xny);
        sym_expr_free(or_xy);
        sym_expr_free(and_xy);
        sym_expr_free(not_y);
        sym_expr_free(not_x);
        sym_expr_free(bf);
        sym_expr_free(bt);
        sym_expr_free(z);
        sym_expr_free(y);
    }
    /* parsing.sympify / parse_expr C ABI. */
    {
        sym_expr_t* p1 = sym_sympify("x^2 + 2*x + 1");
        sym_expr_t* p2 = sym_parse_expr("2*x + 1");
        sym_expr_t* p3 = sym_parse_expr_ex("2x+1", SYM_PARSE_IMPLICIT);
        sym_expr_t* p4 = sym_parse_expr_ex("0.1", SYM_PARSE_RATIONAL);
        sym_expr_t* p5 = sym_parse_expr_ex("2x^2",
            SYM_PARSE_IMPLICIT | SYM_PARSE_CONVERT_XOR);
        char* ps = NULL;
        ps = p1 ? sym_str(p1) : NULL;
        if (!p1 || !ps || strcmp(ps, "x**2 + 2*x + 1") != 0) {
            fprintf(stderr, "sym_sympify mismatch: %s\n", ps ? ps : "(null)");
            return 73;
        }
        sym_string_free(ps);
        ps = p2 ? sym_str(p2) : NULL;
        if (!p2 || !ps || strcmp(ps, "2*x + 1") != 0) {
            fprintf(stderr, "sym_parse_expr mismatch: %s\n", ps ? ps : "(null)");
            return 74;
        }
        sym_string_free(ps);
        ps = p3 ? sym_str(p3) : NULL;
        if (!p3 || !ps || strcmp(ps, "2*x + 1") != 0) {
            fprintf(stderr, "sym_parse_expr_ex implicit mismatch: %s\n",
                    ps ? ps : "(null)");
            return 75;
        }
        sym_string_free(ps);
        ps = p4 ? sym_str(p4) : NULL;
        if (!p4 || !ps || strcmp(ps, "1/10") != 0) {
            fprintf(stderr, "sym_parse_expr_ex rational mismatch: %s\n",
                    ps ? ps : "(null)");
            return 76;
        }
        sym_string_free(ps);
        ps = p5 ? sym_str(p5) : NULL;
        if (!p5 || !ps || strcmp(ps, "2*x**2") != 0) {
            fprintf(stderr, "sym_parse_expr_ex flags mismatch: %s\n",
                    ps ? ps : "(null)");
            return 77;
        }
        sym_string_free(ps);
        if (sym_sympify("1+") != NULL || sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "sym_sympify bad input should fail with domain error\n");
            return 78;
        }
        if (sym_sympify(NULL) != NULL ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT ||
            sym_parse_expr(NULL) != NULL ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT ||
            sym_parse_expr_ex("x", 8u) != NULL ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
            fprintf(stderr, "parsing NULL/flags should be invalid argument\n");
            return 79;
        }
        sym_expr_free(p5);
        sym_expr_free(p4);
        sym_expr_free(p3);
        sym_expr_free(p2);
        sym_expr_free(p1);
    }

    /* ntheory C ABI. */
    {
        long long primes[8] = {0};
        long long exps[8] = {0};
        long long roots[8] = {0};
        long long root = 0;
        long long out_r = 0;
        long long out_m = 0;
        const long long moduli[2] = {6, 10};
        const long long residues[2] = {4, 6};
        const long long bad_residues[2] = {3, 4};
        const long long bad_moduli[2] = {12, 6};
        const long long eq_res[3] = {2, 3, 2};
        const long long eq_mod[3] = {3, 5, 7};
        if (sym_ntheory_prime(10) != 29 || sym_last_status() != SYM_OK) {
            fprintf(stderr, "sym_ntheory_prime mismatch\n");
            return 80;
        }
        if (sym_ntheory_isprime(97) != 1 || sym_ntheory_isprime(91) != 0 ||
            sym_ntheory_is_square(16) != 1) {
            fprintf(stderr, "ntheory predicates mismatch\n");
            return 81;
        }
        if (sym_ntheory_factorint(360, primes, exps, 8) != 3 ||
            primes[0] != 2 || exps[0] != 3 || primes[1] != 3 ||
            exps[1] != 2 || primes[2] != 5 || exps[2] != 1) {
            fprintf(stderr, "sym_ntheory_factorint mismatch\n");
            return 82;
        }
        if (sym_ntheory_factorint(360, NULL, NULL, 0) != 3 ||
            sym_ntheory_divisors(12, roots, 8) != 6 || roots[5] != 12 ||
            sym_ntheory_totient(12) != 4 || sym_ntheory_mobius(30) != -1) {
            fprintf(stderr, "ntheory arrays/totient mismatch\n");
            return 83;
        }
        if (sym_ntheory_symmetric_residue(4, 6) != -2 ||
            sym_ntheory_crt(moduli, residues, 2, 0, 1, &out_r, &out_m) != 1 ||
            out_r != 16 || out_m != 30) {
            fprintf(stderr, "ntheory crt mismatch\n");
            return 84;
        }
        if (sym_ntheory_crt(bad_moduli, bad_residues, 2, 0, 1, &out_r, &out_m) != 0 ||
            sym_last_status() != SYM_OK) {
            fprintf(stderr, "ntheory inconsistent crt mismatch\n");
            return 85;
        }
        if (sym_ntheory_solve_congruence(eq_res, eq_mod, 3, 0, &out_r, &out_m) != 1 ||
            out_r != 23 || out_m != 105) {
            fprintf(stderr, "ntheory solve_congruence mismatch\n");
            return 86;
        }
        if (sym_ntheory_primitive_root(7, &root) != 1 || root != 3 ||
            sym_ntheory_primitive_root(8, &root) != 0 ||
            sym_ntheory_legendre_symbol(3, 7) != -1 ||
            sym_ntheory_jacobi_symbol(2, 15) != 1) {
            fprintf(stderr, "ntheory residue symbols mismatch\n");
            return 87;
        }
        if (sym_ntheory_sqrt_mod(4, 12, &root) != 1 || root != 4 ||
            sym_ntheory_sqrt_mod(3, 7, &root) != 0 ||
            sym_ntheory_sqrt_mod_iter(4, 12, roots, 8) != 4 ||
            roots[0] != 2 || roots[3] != 10) {
            fprintf(stderr, "ntheory sqrt_mod mismatch\n");
            return 88;
        }
        if (sym_ntheory_digits(123, 10, roots, 8) != 4 ||
            roots[0] != 10 || roots[3] != 3 ||
            sym_ntheory_is_palindromic(12321, 10) != 1) {
            fprintf(stderr, "ntheory digits mismatch\n");
            return 89;
        }
        if (sym_ntheory_factorint(360, roots, NULL, 1) != -1 ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT ||
            sym_ntheory_crt(moduli, residues, 2, 0, 1, NULL, &out_m) != -1 ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT ||
            sym_ntheory_prime(0) != 0 ||
            sym_last_status() != SYM_ERR_DOMAIN ||
            sym_ntheory_totient(0) != 0 ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "ntheory error mapping mismatch\n");
            return 90;
        }
    }

    /* Polynomial domains: ZZ and QQ. */
    {
        const sym_domain_t* zz = sym_domain_zz();
        const sym_domain_t* qq = sym_domain_qq();
        long long s = 0, t = 0, g = 0, root = 0, q_val = 0;
        sym_poly_qq_t a, b, c, d;
        if (!zz || !qq || strcmp(sym_domain_rep(zz), "ZZ") != 0 ||
            strcmp(sym_domain_class_name(qq), "RationalField") != 0 ||
            sym_domain_is_ring(zz) != 1 || sym_domain_is_field(zz) != 0 ||
            sym_domain_is_field(qq) != 1 || sym_domain_is_zz(qq) != 0 ||
            sym_domain_is_qq(qq) != 1 ||
            sym_domain_characteristic(zz) != 0) {
            fprintf(stderr, "domain metadata mismatch\n");
            return 91;
        }
        if (sym_domain_get_ring(qq) != zz || sym_domain_get_field(zz) != qq ||
            sym_domain_unify(zz, qq) != qq ||
            sym_domain_equal(zz, qq) != 0 ||
            sym_domain_equal(qq, qq) != 1) {
            fprintf(stderr, "domain links/unify mismatch\n");
            return 92;
        }
        if (sym_domain_zz_add(2, 3) != 5 ||
            sym_domain_zz_quo(-7, 3) != -3 ||
            sym_domain_zz_rem(-7, 3) != 2 ||
            sym_domain_zz_gcdex(2, 3, &s, &t, &g) != 1 ||
            s != -1 || t != 1 || g != 1 ||
            sym_domain_zz_invert(2, 3) != 2 ||
            sym_domain_zz_exsqrt(9, &root) != 1 || root != 3 ||
            sym_domain_zz_is_square(-4) != 0) {
            fprintf(stderr, "ZZ C ABI arithmetic mismatch\n");
            return 93;
        }
        if (sym_domain_zz_exquo(5, 2) != 0 ||
            sym_last_status() != SYM_ERR_DOMAIN ||
            sym_domain_zz_add(9223372036854775807LL, 1) != 0 ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "ZZ C ABI error status mismatch\n");
            return 94;
        }
        if (sym_domain_qq_make(2, 3, &a) != 1 ||
            sym_domain_qq_make(4, 9, &b) != 1 ||
            sym_domain_qq_add(&a, &b, &c) != 1 ||
            c.numerator != 10 || c.denominator != 9 ||
            sym_domain_qq_exquo(&a, &b, &c) != 1 ||
            c.numerator != 3 || c.denominator != 2 ||
            sym_domain_qq_gcd(&a, &b, &c) != 1 ||
            c.numerator != 2 || c.denominator != 9 ||
            sym_domain_qq_make(9, 4, &a) != 1 ||
            sym_domain_qq_exsqrt(&a, &c) != 1 ||
            c.numerator != 3 || c.denominator != 2 ||
            sym_domain_qq_convert_from_zz(-7, &c) != 1 ||
            c.numerator != -7 || c.denominator != 1) {
            fprintf(stderr, "QQ C ABI arithmetic mismatch\n");
            return 95;
        }
        sym_expr_t* rational32 = sym_rational(3, 2);
        if (!rational32 ||
            sym_domain_zz_from_expr(rational32, &q_val) != 0 ||
            sym_domain_qq_from_expr(rational32, &d) != 1 ||
            d.numerator != 3 || d.denominator != 2 ||
            sym_domain_zz_convert_from_qq(&d, &q_val) != 0) {
            fprintf(stderr, "domain expr conversion mismatch\n");
            return 96;
        }
        sym_expr_free(rational32);
        if (sym_domain_qq_make(1, 0, &c) != -1 ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "QQ zero denominator status mismatch\n");
            return 97;
        }
    }

    /* Polynomials: polys.polytools C ABI slice. */
    {
        const char* gens1[1];
        const char* gens2[2];
        int exps_dict[2];
        long long nums_dict[2];
        long long dens_dict[2];
        sym_expr_t* pexpr = NULL;
        sym_poly_t* p = NULL;
        sym_poly_t* p2 = NULL;
        sym_poly_t* pa = NULL;
        sym_poly_t* pb = NULL;
        sym_poly_t* pz = NULL;
        sym_poly_t* pone = NULL;
        sym_poly_t* pr = NULL;
        sym_poly_t* pq = NULL;
        sym_poly_t* phr = NULL;
        sym_poly_t* pdiff = NULL;
        sym_poly_t* pextra = NULL;
        sym_poly_t* pcof_f = NULL;
        sym_poly_t* pcof_g = NULL;
        sym_expr_t* pe = NULL;
        sym_expr_t* pe2 = NULL;
        sym_poly_t* eval_poly = NULL;
        sym_expr_t* eval_expr = NULL;
        char* text = NULL;
        char* text2 = NULL;
        long long order = 0;

        gens1[0] = "x";
        gens2[0] = "x";
        gens2[1] = "y";

        pexpr = sym_parse_expr("x**2 + 2*x + 3");
        if (!pexpr) {
            fprintf(stderr, "polytools parse failed\n");
            return 98;
        }
        p = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        if (!p) {
            fprintf(stderr, "polytools from_expr failed: %s\n",
                    sym_status_message(sym_last_status()));
            return 98;
        }
        sym_expr_free(pexpr);
        pexpr = NULL;
        text = sym_poly_str(p);
        if (!text ||
            strcmp(text, "Poly(x**2 + 2*x + 3, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools str mismatch: %s\n",
                    text ? text : "(null)");
            return 98;
        }
        sym_string_free(text);
        text = sym_poly_domain_name(p);
        if (!text || strcmp(text, "ZZ") != 0) {
            fprintf(stderr, "polytools domain mismatch\n");
            return 98;
        }
        sym_string_free(text);
        if (sym_poly_length(p) != 3 || sym_poly_degree(p, 0) != 2 ||
            sym_poly_total_degree(p) != 2 ||
            sym_poly_is_zero(p) != 0 || sym_poly_is_one(p) != 0 ||
            sym_poly_is_monic(p) != 1 || sym_poly_is_primitive(p) != 1 ||
            sym_poly_is_homogeneous(p) != 0 ||
            sym_poly_homogeneous_order(p, &order) != 0 || order != 0) {
            fprintf(stderr, "polytools basic queries mismatch\n");
            return 99;
        }
        pe = sym_poly_lc(p);
        pe2 = sym_poly_tc(p);
        if (!pe || !pe2) {
            fprintf(stderr, "polytools LC/TC failed\n");
            return 99;
        }
        text = sym_str(pe);
        text2 = sym_str(pe2);
        if (!text || strcmp(text, "1") != 0 || !text2 ||
            strcmp(text2, "3") != 0) {
            fprintf(stderr, "polytools LC/TC mismatch\n");
            return 99;
        }
        sym_string_free(text);
        sym_string_free(text2);
        sym_expr_free(pe);
        sym_expr_free(pe2);
        pe = NULL;
        pe2 = NULL;

        pexpr = sym_parse_expr("3 + 2*x + x**2");
        p2 = sym_poly_from_expr(pexpr, gens1, 1, "ZZ");
        sym_expr_free(pexpr);
        pexpr = NULL;
        if (!p2 || sym_poly_eq(p, p2, 0) != 1) {
            fprintf(stderr, "polytools eq/from_expr ZZ mismatch\n");
            return 99;
        }
        sym_poly_free(p2);
        p2 = NULL;

        exps_dict[0] = 1;
        exps_dict[1] = 0;
        nums_dict[0] = 2;
        nums_dict[1] = 3;
        dens_dict[0] = 1;
        dens_dict[1] = 1;
        p2 = sym_poly_from_dict(gens1, 1, exps_dict, nums_dict, dens_dict, 2,
                                NULL);
        if (!p2) {
            fprintf(stderr, "polytools from_dict failed\n");
            return 100;
        }
        text = sym_poly_str(p2);
        if (!text || strcmp(text, "Poly(2*x + 3, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools from_dict mismatch\n");
            return 100;
        }
        sym_string_free(text);
        sym_poly_free(p2);
        p2 = NULL;

        pz = sym_poly_zero(gens1, 1, NULL);
        pone = sym_poly_one(gens1, 1, NULL);
        if (!pz || !pone || sym_poly_is_zero(pz) != 1 ||
            sym_poly_length(pz) != 0 || sym_poly_degree(pz, 0) != -1 ||
            sym_poly_total_degree(pz) != 0 || sym_poly_is_one(pone) != 1 ||
            sym_poly_homogeneous_order(pz, &order) != 1 || order != -1) {
            fprintf(stderr, "polytools zero/one mismatch\n");
            return 101;
        }
        sym_poly_free(pz);
        sym_poly_free(pone);
        pz = NULL;
        pone = NULL;

        pexpr = sym_parse_expr("x**2 + 1");
        pa = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        sym_expr_free(pexpr);
        pexpr = sym_parse_expr("2*x - 4");
        pb = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        sym_expr_free(pexpr);
        pexpr = NULL;
        if (!pa || !pb) {
            fprintf(stderr, "polytools arithmetic setup failed\n");
            return 102;
        }
        p2 = sym_poly_mul(pa, pa);
        text = sym_poly_str(p2);
        if (!text || strcmp(text, "Poly(x**4 + 2*x**2 + 1, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools mul mismatch\n");
            return 102;
        }
        sym_string_free(text);
        sym_poly_free(p2);
        p2 = NULL;
        if (sym_poly_div(pa, pb, 1, &pq, &pr) != 1 || !pq || !pr) {
            fprintf(stderr, "polytools div failed\n");
            return 102;
        }
        text = sym_poly_str(pq);
        text2 = sym_poly_str(pr);
        if (!text || strcmp(text, "Poly(1/2*x + 1, x, domain='QQ')") != 0 ||
            !text2 || strcmp(text2, "Poly(5, x, domain='QQ')") != 0) {
            fprintf(stderr, "polytools div mismatch: %s ; %s\n",
                    text ? text : "(null)", text2 ? text2 : "(null)");
            return 102;
        }
        sym_string_free(text);
        sym_string_free(text2);
        sym_poly_free(pq);
        sym_poly_free(pr);
        pq = NULL;
        pr = NULL;
        phr = sym_poly_rem(pa, pb, 1);
        text = sym_poly_str(phr);
        if (!phr || !text || strcmp(text, "Poly(5, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools rem mismatch\n");
            return 102;
        }
        sym_string_free(text);
        sym_poly_free(phr);
        phr = NULL;
        if (sym_poly_exquo(pa, pb, 1) != NULL ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "polytools exquo error mismatch\n");
            return 102;
        }
        pone = sym_poly_one(gens1, 1, NULL);
        phr = sym_poly_exquo(pa, pone, 1);
        if (!phr) {
            fprintf(stderr, "polytools exquo self failed\n");
            return 102;
        }
        sym_poly_free(phr);
        sym_poly_free(pone);
        phr = NULL;
        pone = NULL;
        pdiff = sym_poly_diff(p, 0, 1);
        text = sym_poly_str(pdiff);
        if (!pdiff || !text ||
            strcmp(text, "Poly(2*x + 2, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools diff mismatch\n");
            return 103;
        }
        sym_string_free(text);
        sym_poly_free(pdiff);
        pdiff = NULL;
        pe = sym_poly_content(p);
        text = pe ? sym_str(pe) : NULL;
        if (!text || strcmp(text, "1") != 0) {
            fprintf(stderr, "polytools content mismatch\n");
            return 103;
        }
        sym_string_free(text);
        sym_expr_free(pe);
        pe = NULL;
        if (sym_poly_primitive(p, &pe, &phr) != 1 || !pe || !phr) {
            fprintf(stderr, "polytools primitive failed\n");
            return 103;
        }
        text = sym_poly_str(phr);
        if (!text || strcmp(text, "Poly(x**2 + 2*x + 3, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools primitive mismatch\n");
            return 103;
        }
        sym_string_free(text);
        sym_expr_free(pe);
        sym_poly_free(phr);
        pe = NULL;
        phr = NULL;

        sym_poly_free(pa);
        pa = NULL;
        sym_poly_free(pb);
        pb = NULL;
        pexpr = sym_parse_expr("x**2 - 1");
        pa = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        sym_expr_free(pexpr);
        pexpr = sym_parse_expr("x**2 - 3*x + 2");
        pb = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        sym_expr_free(pexpr);
        pexpr = NULL;
        phr = sym_poly_gcd(pa, pb);
        text = sym_poly_str(phr);
        if (!phr || !text || strcmp(text, "Poly(x - 1, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools gcd mismatch\n");
            return 104;
        }
        sym_string_free(text);
        sym_poly_free(phr);
        phr = NULL;
        if (sym_poly_cofactors(pa, pb, &pcof_f, &pcof_g) != 1 || !pcof_f ||
            !pcof_g) {
            fprintf(stderr, "polytools cofactors failed\n");
            return 104;
        }
        text = sym_poly_str(pcof_f);
        text2 = sym_poly_str(pcof_g);
        if (!text || strcmp(text, "Poly(x + 1, x, domain='ZZ')") != 0 ||
            !text2 || strcmp(text2, "Poly(x - 2, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools cofactors mismatch\n");
            return 104;
        }
        sym_string_free(text);
        sym_string_free(text2);
        sym_poly_free(pcof_f);
        sym_poly_free(pcof_g);
        pcof_f = NULL;
        pcof_g = NULL;
        pe = sym_poly_resultant(pa, pb);
        text = pe ? sym_str(pe) : NULL;
        if (!text || strcmp(text, "0") != 0) {
            fprintf(stderr, "polytools resultant mismatch\n");
            return 104;
        }
        sym_string_free(text);
        sym_expr_free(pe);
        pe = NULL;
        pe = sym_poly_discriminant(pa);
        text = pe ? sym_str(pe) : NULL;
        if (!text || strcmp(text, "4") != 0) {
            fprintf(stderr, "polytools discriminant mismatch\n");
            return 104;
        }
        sym_string_free(text);
        sym_expr_free(pe);
        pe = NULL;
        sym_poly_free(pa);
        sym_poly_free(pb);
        pa = NULL;
        pb = NULL;

        pexpr = sym_parse_expr("x**2 + y");
        pextra = sym_poly_from_expr(pexpr, gens2, 2, NULL);
        sym_expr_free(pexpr);
        pexpr = NULL;
        if (!pextra || sym_poly_is_multivariate(pextra) != 1 ||
            sym_poly_is_univariate(pextra) != 0) {
            fprintf(stderr, "polytools multivariate mismatch\n");
            return 105;
        }
        pe = sym_integer(2);
        if (!pe || sym_poly_eval(pextra, "x", pe, 1, &eval_poly, &eval_expr) != 1 ||
            !eval_poly || eval_expr) {
            fprintf(stderr, "polytools eval poly failed\n");
            return 105;
        }
        sym_expr_free(pe);
        pe = NULL;
        text = sym_poly_str(eval_poly);
        if (!text || strcmp(text, "Poly(y + 4, y, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools eval poly mismatch: %s\n",
                    text ? text : "(null)");
            return 105;
        }
        sym_string_free(text);
        sym_poly_free(eval_poly);
        eval_poly = NULL;
        pe = sym_integer(3);
        if (!pe || sym_poly_eval(pextra, "y", pe, 1, &eval_poly, &eval_expr) != 1 ||
            !eval_poly || eval_expr) {
            fprintf(stderr, "polytools eval y poly failed\n");
            return 105;
        }
        sym_expr_free(pe);
        pe = NULL;
        text = sym_poly_str(eval_poly);
        if (!text || strcmp(text, "Poly(x**2 + 3, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools eval y poly mismatch\n");
            return 105;
        }
        sym_string_free(text);
        sym_poly_free(eval_poly);
        eval_poly = NULL;
        pexpr = sym_parse_expr("x**2 + 1");
        pa = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        sym_expr_free(pexpr);
        pexpr = NULL;
        pe = sym_integer(3);
        if (!pa || !pe ||
            sym_poly_eval(pa, "x", pe, 1, &eval_poly, &eval_expr) != 1 ||
            eval_poly || !eval_expr) {
            fprintf(stderr, "polytools eval expr failed\n");
            return 105;
        }
        sym_expr_free(pe);
        pe = NULL;
        text = sym_str(eval_expr);
        if (!text || strcmp(text, "10") != 0) {
            fprintf(stderr, "polytools eval expr mismatch\n");
            return 105;
        }
        sym_string_free(text);
        sym_expr_free(eval_expr);
        eval_expr = NULL;
        sym_poly_free(pa);
        pa = NULL;
        phr = sym_poly_homogenize(pextra, "z");
        text = phr ? sym_poly_str(phr) : NULL;
        if (!text ||
            strcmp(text, "Poly(x**2 + y*z, x, y, z, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools homogenize mismatch\n");
            return 105;
        }
        sym_string_free(text);
        sym_poly_free(phr);
        phr = NULL;
        sym_poly_free(pextra);
        pextra = NULL;

        pexpr = sym_parse_expr("x**2 - 2*x + 1");
        pa = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        sym_expr_free(pexpr);
        pexpr = NULL;
        phr = sym_poly_sqf_part(pa);
        text = phr ? sym_poly_str(phr) : NULL;
        if (!pa || sym_poly_is_sqf(pa) != 0 || !text ||
            strcmp(text, "Poly(x - 1, x, domain='ZZ')") != 0) {
            fprintf(stderr, "polytools sqf mismatch\n");
            return 106;
        }
        sym_string_free(text);
        sym_poly_free(phr);
        phr = NULL;
        sym_poly_free(pa);
        pa = NULL;

        pexpr = sym_parse_expr("x/2 + 1");
        pa = sym_poly_from_expr(pexpr, gens1, 1, NULL);
        sym_expr_free(pexpr);
        pexpr = NULL;
        text = pa ? sym_poly_domain_name(pa) : NULL;
        if (!text || strcmp(text, "QQ") != 0) {
            fprintf(stderr, "polytools auto QQ mismatch\n");
            return 106;
        }
        sym_string_free(text);
        sym_poly_free(pa);
        pa = NULL;
        pexpr = sym_parse_expr("x/2");
        if (sym_poly_from_expr(pexpr, gens1, 1, "ZZ") != NULL ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "polytools ZZ fraction error mismatch\n");
            sym_expr_free(pexpr);
            return 107;
        }
        sym_expr_free(pexpr);
        pexpr = NULL;
        pz = sym_poly_zero(gens1, 1, NULL);
        if (!pz || sym_poly_div(p, pz, 1, &pq, &pr) != -1 ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "polytools div zero error mismatch\n");
            return 108;
        }
        sym_poly_free(pz);
        pz = NULL;
        if (sym_poly_from_expr(NULL, gens1, 1, NULL) != NULL ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT ||
            sym_poly_div(p, pz, 1, &pq, &pr) != -1 ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT ||
            sym_poly_from_dict(NULL, 1, NULL, NULL, NULL, 0, NULL) != NULL ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
            fprintf(stderr, "polytools argument validation mismatch\n");
            return 108;
        }
        if (sym_poly_degree(p, 5) != 0 ||
            sym_last_status() != SYM_ERR_DOMAIN) {
            fprintf(stderr, "polytools degree error mismatch\n");
            return 109;
        }
        sym_poly_free(p);
        p = NULL;
    }

    {
        sym_expr_t* in = sym_parse_expr("(x + y)**2");
        sym_expr_t* out = sym_expand(in);
        char* text = out ? sym_str(out) : NULL;
        if (!in || !out || !text ||
            strcmp(text, "x**2 + 2*x*y + y**2") != 0) {
            fprintf(stderr, "expand square mismatch\n");
            return 110;
        }
        sym_string_free(text);
        sym_expr_free(out);
        sym_expr_free(in);

        in = sym_parse_expr("2**(x + y)");
        out = sym_expand(in);
        text = out ? sym_str(out) : NULL;
        if (!in || !out || !text || strcmp(text, "2**x*2**y") != 0) {
            fprintf(stderr, "expand power_exp mismatch\n");
            return 110;
        }
        sym_string_free(text);
        sym_expr_free(out);
        sym_expr_free(in);

        in = sym_parse_expr("binomial(x, 3)");
        out = sym_expand_func(in, 1);
        text = out ? sym_str(out) : NULL;
        if (!in || !out || !text ||
            strcmp(text, "x*(x - 2)*(x - 1)/6") != 0) {
            fprintf(stderr, "expand_func binomial mismatch\n");
            return 111;
        }
        sym_string_free(text);
        sym_expr_free(out);
        sym_expr_free(in);

        in = sym_parse_expr("(3*x + 1)**2");
        {
            sym_expand_options_t opts;
            memset(&opts, 0, sizeof(opts));
            opts.deep = 1;
            opts.power_base = 1;
            opts.power_exp = 1;
            opts.mul = 1;
            opts.log = 1;
            opts.multinomial = 1;
            opts.basic = 1;
            opts.has_modulus = 1;
            opts.modulus = 5;
            out = sym_expand_with_options(in, &opts);
        }
        text = out ? sym_str(out) : NULL;
        if (!in || !out || !text ||
            strcmp(text, "4*x**2 + x + 1") != 0) {
            fprintf(stderr, "expand modulus mismatch\n");
            return 112;
        }
        sym_string_free(text);
        sym_expr_free(out);
        sym_expr_free(in);

        if (sym_expand(NULL) != NULL ||
            sym_last_status() != SYM_ERR_INVALID_ARGUMENT) {
            fprintf(stderr, "expand null validation mismatch\n");
            return 113;
        }
        in = sym_parse_expr("x");
        {
            sym_expand_options_t opts;
            memset(&opts, 0, sizeof(opts));
            opts.deep = 1;
            opts.multinomial = 1;
            opts.mul = 1;
            opts.has_modulus = 1;
            opts.modulus = 0;
            if (sym_expand_with_options(in, &opts) != NULL ||
                sym_last_status() != SYM_ERR_DOMAIN) {
                fprintf(stderr, "expand modulus error mismatch\n");
                sym_expr_free(in);
                return 113;
            }
        }
        sym_expr_free(in);
    }

    sym_expr_free(two);
    sym_expr_free(one);
    sym_expr_free(x);
    printf("capi smoke: ok\n");
    return 0;
}