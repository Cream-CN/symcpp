// SymC++ C ABI implementation (src/capi/symcpp_c.cpp).
#include "symcpp/symcpp.h"

#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/logic/boolalg.hpp"
#include "symcpp/ntheory/ntheory.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/latex.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

struct sym_expr {
    symcpp::ExprPtr expr;
    explicit sym_expr(const symcpp::ExprPtr& e) : expr(e) {}
};

namespace {

thread_local sym_status_t g_last_status = SYM_OK;

void set_status(sym_status_t status) { g_last_status = status; }

sym_status_t map_exception() {
    try {
        throw;
    } catch (const std::bad_alloc&) {
        return SYM_ERR_OUT_OF_MEMORY;
    } catch (const std::length_error&) {
        return SYM_ERR_INVALID_ARGUMENT;
    } catch (const symcpp::BaseCoreError&) {
        return SYM_ERR_DOMAIN;
    } catch (...) {
        return SYM_ERR_INTERNAL;
    }
}

bool collect_expr_args(const sym_expr_t* const* args, size_t nargs,
                       std::vector<symcpp::ExprPtr>& out) {
    if (nargs > 0 && !args) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return false;
    }
    try {
        out.reserve(nargs);
    } catch (const std::bad_alloc&) {
        set_status(SYM_ERR_OUT_OF_MEMORY);
        return false;
    } catch (const std::length_error&) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return false;
    }
    for (size_t i = 0; i < nargs; ++i) {
        if (!args[i]) {
            set_status(SYM_ERR_INVALID_ARGUMENT);
            return false;
        }
        out.push_back(args[i]->expr);
    }
    return true;
}

std::string form_string(const char* form) {
    return form ? std::string(form) : std::string();
}

char* dup_string(const std::string& s) {
    char* buf = static_cast<char*>(std::malloc(s.size() + 1));
    if (!buf) {
        return NULL;
    }
    std::memcpy(buf, s.data(), s.size());
    buf[s.size()] = '\0';
    return buf;
}

long long fill_i64_array(const std::vector<long long>& values,
                         long long* out, size_t capacity) {
    if (capacity > 0 && !out) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    size_t count = values.size() < capacity ? values.size() : capacity;
    for (size_t i = 0; i < count; ++i) out[i] = values[i];
    set_status(SYM_OK);
    return static_cast<long long>(values.size());
}

template <typename Fn>
long long ntheory_number_call(Fn fn) {
    try {
        long long value = fn();
        set_status(SYM_OK);
        return value;
    } catch (...) {
        set_status(map_exception());
        return 0;
    }
}

template <typename Fn>
int ntheory_bool_call(Fn fn) {
    try {
        int value = fn() ? 1 : 0;
        set_status(SYM_OK);
        return value;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

}  // namespace

extern "C" {

sym_status_t sym_last_status(void) { return g_last_status; }

const char* sym_status_message(sym_status_t status) {
    switch (status) {
        case SYM_OK: return "ok";
        case SYM_ERR_INVALID_ARGUMENT: return "invalid argument";
        case SYM_ERR_DOMAIN: return "domain error";
        case SYM_ERR_OUT_OF_MEMORY: return "out of memory";
        case SYM_ERR_NOT_IMPLEMENTED: return "not implemented";
        case SYM_ERR_INTERNAL: return "internal error";
    }
    return "unknown status";
}

sym_expr_t* sym_symbol(const char* name) {
    if (!name) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::Symbol::make(std::string(name)));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_integer(long long value) {
    try {
        sym_expr_t* result = new sym_expr(symcpp::Integer::make(value));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_rational(long long p, long long q) {
    if (q == 0) {
        set_status(SYM_ERR_DOMAIN);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::Rational::make(p, q));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_imaginary_unit(void) {
    try {
        sym_expr_t* result = new sym_expr(symcpp::imaginary_unit());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_exp1(void) {
    try {
        sym_expr_t* result = new sym_expr(symcpp::exp1());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_pi(void) {
    try {
        sym_expr_t* result = new sym_expr(symcpp::pi());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_zoo(void) {
    try {
        sym_expr_t* result = new sym_expr(symcpp::zoo());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_exp(const sym_expr_t* arg) {
    if (!arg) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::exp::make(arg->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_log(const sym_expr_t* arg) {
    if (!arg) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::log::make(arg->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_factorial(const sym_expr_t* n) {
    if (!n) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::factorial::make(n->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_subfactorial(const sym_expr_t* arg) {
    if (!arg) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::subfactorial::make(arg->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_factorial2(const sym_expr_t* arg) {
    if (!arg) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::factorial2::make(arg->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_rising_factorial(const sym_expr_t* x, const sym_expr_t* k) {
    if (!x || !k) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result =
            new sym_expr(symcpp::RisingFactorial::make(x->expr, k->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_falling_factorial(const sym_expr_t* x, const sym_expr_t* k) {
    if (!x || !k) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result =
            new sym_expr(symcpp::FallingFactorial::make(x->expr, k->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_binomial(const sym_expr_t* n, const sym_expr_t* k) {
    if (!n || !k) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result =
            new sym_expr(symcpp::binomial::make(n->expr, k->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

static sym_expr_t* collect_and_call(const sym_expr_t* const* args, size_t nargs, bool is_add) {
    std::vector<symcpp::ExprPtr> exprs;
    if (!collect_expr_args(args, nargs, exprs)) return NULL;
    try {
        symcpp::ExprPtr result = is_add ? symcpp::add(exprs) : symcpp::mul(exprs);
        set_status(SYM_OK);
        return new sym_expr(result);
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_add(const sym_expr_t* const* args, size_t nargs) {
    return collect_and_call(args, nargs, true);
}

sym_expr_t* sym_mul(const sym_expr_t* const* args, size_t nargs) {
    return collect_and_call(args, nargs, false);
}

sym_expr_t* sym_pow(const sym_expr_t* base, const sym_expr_t* exp) {
    if (!base || !exp) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::pow(base->expr, exp->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_evalf(const sym_expr_t* expr, int n) {
    if (!expr || n < 1) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::evalf(expr->expr, n));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

char* sym_str(const sym_expr_t* expr) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        char* out = dup_string(symcpp::printing::sstr(expr->expr));
        set_status(out ? SYM_OK : SYM_ERR_OUT_OF_MEMORY);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

char* sym_srepr(const sym_expr_t* expr) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        char* out = dup_string(symcpp::printing::srepr(expr->expr));
        set_status(out ? SYM_OK : SYM_ERR_OUT_OF_MEMORY);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

char* sym_latex(const sym_expr_t* expr) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        char* out = dup_string(symcpp::printing::latex(expr->expr));
        set_status(out ? SYM_OK : SYM_ERR_OUT_OF_MEMORY);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

int sym_assumption(const sym_expr_t* expr, const char* fact) {
    if (!expr || !fact) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    if (!symcpp::is_known_fact(fact)) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        const symcpp::Tri value = symcpp::ask(expr->expr, fact);
        set_status(SYM_OK);
        if (value == symcpp::Tri_True) return 1;
        if (value == symcpp::Tri_False) return 0;
        return -1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

sym_expr_t* sym_boolean_true(void) {
    try {
        sym_expr_t* result = new sym_expr(symcpp::boolean_true());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_boolean_false(void) {
    try {
        sym_expr_t* result = new sym_expr(symcpp::boolean_false());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_as_boolean(const sym_expr_t* expr) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::as_Boolean(expr->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_not(const sym_expr_t* expr) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::Not::make(expr->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

static sym_expr_t* bool_nary(const sym_expr_t* const* args, size_t nargs, int op) {
    std::vector<symcpp::ExprPtr> exprs;
    if (!collect_expr_args(args, nargs, exprs)) return NULL;
    try {
        symcpp::ExprPtr r;
        switch (op) {
            case 0: r = symcpp::And::make(exprs); break;
            case 1: r = symcpp::Or::make(exprs); break;
            case 2: r = symcpp::Xor::make(exprs); break;
            case 3: r = symcpp::Nand::make(exprs); break;
            case 4: r = symcpp::Nor::make(exprs); break;
            case 5: r = symcpp::Xnor::make(exprs); break;
            case 6: r = symcpp::Exclusive::make(exprs); break;
            default: r = symcpp::Equivalent::make(exprs); break;
        }
        sym_expr_t* result = new sym_expr(r);
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_and(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 0);
}
sym_expr_t* sym_or(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 1);
}
sym_expr_t* sym_xor(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 2);
}
sym_expr_t* sym_nand(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 3);
}
sym_expr_t* sym_nor(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 4);
}
sym_expr_t* sym_xnor(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 5);
}
sym_expr_t* sym_exclusive(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 6);
}
sym_expr_t* sym_equivalent(const sym_expr_t* const* args, size_t nargs) {
    return bool_nary(args, nargs, 7);
}

sym_expr_t* sym_implies(const sym_expr_t* a, const sym_expr_t* b) {
    if (!a || !b) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::Implies::make(a->expr, b->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_ite(const sym_expr_t* condition, const sym_expr_t* true_branch,
                    const sym_expr_t* false_branch) {
    if (!condition || !true_branch || !false_branch) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(
            symcpp::ITE::make(condition->expr, true_branch->expr, false_branch->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

static int bool_result(bool value) {
    set_status(SYM_OK);
    return value ? 1 : 0;
}

int sym_is_literal(const sym_expr_t* expr) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return -1; }
    try {
        return bool_result(symcpp::is_literal(expr->expr));
    } catch (...) { set_status(map_exception()); return -1; }
}

int sym_is_nnf(const sym_expr_t* expr, int simplify) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return -1; }
    try {
        return bool_result(symcpp::is_nnf(expr->expr, simplify != 0));
    } catch (...) { set_status(map_exception()); return -1; }
}

int sym_is_cnf(const sym_expr_t* expr) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return -1; }
    try { return bool_result(symcpp::is_cnf(expr->expr)); }
    catch (...) { set_status(map_exception()); return -1; }
}

int sym_is_dnf(const sym_expr_t* expr) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return -1; }
    try { return bool_result(symcpp::is_dnf(expr->expr)); }
    catch (...) { set_status(map_exception()); return -1; }
}

int sym_is_anf(const sym_expr_t* expr) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return -1; }
    try { return bool_result(symcpp::is_anf(expr->expr)); }
    catch (...) { set_status(map_exception()); return -1; }
}

sym_expr_t* sym_to_nnf(const sym_expr_t* expr, int simplify, const char* form) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    try {
        sym_expr_t* result = new sym_expr(
            symcpp::to_nnf(expr->expr, simplify != 0, form_string(form)));
        set_status(SYM_OK);
        return result;
    } catch (...) { set_status(map_exception()); return NULL; }
}

sym_expr_t* sym_to_cnf(const sym_expr_t* expr, int simplify, int force) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    try {
        sym_expr_t* result = new sym_expr(
            symcpp::to_cnf(expr->expr, simplify != 0, force != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) { set_status(map_exception()); return NULL; }
}

sym_expr_t* sym_to_dnf(const sym_expr_t* expr, int simplify, int force) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    try {
        sym_expr_t* result = new sym_expr(
            symcpp::to_dnf(expr->expr, simplify != 0, force != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) { set_status(map_exception()); return NULL; }
}

sym_expr_t* sym_to_anf(const sym_expr_t* expr, int deep) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    try {
        sym_expr_t* result = new sym_expr(symcpp::to_anf(expr->expr, deep != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) { set_status(map_exception()); return NULL; }
}

sym_expr_t* sym_eliminate_implications(const sym_expr_t* expr, const char* form) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    try {
        sym_expr_t* result = new sym_expr(
            symcpp::eliminate_implications(expr->expr, form_string(form)));
        set_status(SYM_OK);
        return result;
    } catch (...) { set_status(map_exception()); return NULL; }
}

sym_expr_t* sym_simplify_logic(const sym_expr_t* expr, const char* form, int deep,
                               int force, const sym_expr_t* dontcare_or_null) {
    if (!expr) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    try {
        symcpp::ExprPtr dontcare =
            dontcare_or_null ? dontcare_or_null->expr : symcpp::ExprPtr();
        sym_expr_t* result = new sym_expr(symcpp::simplify_logic(
            expr->expr, form_string(form), deep != 0, force != 0, dontcare));
        set_status(SYM_OK);
        return result;
    } catch (...) { set_status(map_exception()); return NULL; }
}

static sym_expr_t** wrap_expr_vector(const std::vector<symcpp::ExprPtr>& exprs,
                                     size_t* out_count) {
    if (!out_count) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    *out_count = 0;
    const size_t n = exprs.size();
    sym_expr_t** items = static_cast<sym_expr_t**>(
        std::malloc((n ? n : 1) * sizeof(sym_expr_t*)));
    if (!items) {
        set_status(SYM_ERR_OUT_OF_MEMORY);
        return NULL;
    }
    size_t built = 0;
    try {
        for (; built < n; ++built) items[built] = new sym_expr(exprs[built]);
    } catch (...) {
        for (size_t i = 0; i < built; ++i) delete items[i];
        std::free(items);
        set_status(map_exception());
        return NULL;
    }
    *out_count = n;
    set_status(SYM_OK);
    return items;
}

sym_expr_t** sym_conjuncts(const sym_expr_t* expr, size_t* out_count) {
    if (!expr || !out_count) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        return wrap_expr_vector(symcpp::conjuncts(expr->expr), out_count);
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t** sym_disjuncts(const sym_expr_t* expr, size_t* out_count) {
    if (!expr || !out_count) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        return wrap_expr_vector(symcpp::disjuncts(expr->expr), out_count);
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

void sym_expr_array_free(sym_expr_t** items, size_t count) {
    if (!items) return;
    for (size_t i = 0; i < count; ++i) delete items[i];
    std::free(items);
}

long long sym_gateinputcount(const sym_expr_t* expr) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        const int count = symcpp::gateinputcount(expr->expr);
        set_status(SYM_OK);
        return static_cast<long long>(count);
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_term_to_integer(const char* bits) {
    if (!bits) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        const long long value = symcpp::term_to_integer(std::string(bits));
        set_status(SYM_OK);
        return value;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int* sym_integer_to_term(long long value, size_t bits, size_t* out_len) {
    if (!out_len || bits > static_cast<size_t>(std::numeric_limits<int>::max())) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    *out_len = 0;
    try {
        const std::vector<int> term =
            symcpp::integer_to_term(value, static_cast<int>(bits));
        int* out = static_cast<int*>(std::malloc(term.size() * sizeof(int)));
        if (!out) {
            set_status(SYM_ERR_OUT_OF_MEMORY);
            return NULL;
        }
        for (size_t i = 0; i < term.size(); ++i) out[i] = term[i];
        *out_len = term.size();
        set_status(SYM_OK);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

void sym_ints_free(int* values) { std::free(values); }

sym_truth_table_row_t* sym_truth_table(const sym_expr_t* expr,
                                       const sym_expr_t* const* variables,
                                       size_t nvariables, int with_inputs,
                                       size_t* out_rows) {
    if (!expr || !out_rows) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    *out_rows = 0;
    std::vector<symcpp::ExprPtr> vars;
    if (!collect_expr_args(variables, nvariables, vars)) return NULL;
    try {
        const std::vector<symcpp::TruthTableRow> rows =
            symcpp::truth_table(expr->expr, vars, with_inputs != 0);
        const size_t n = rows.size();
        sym_truth_table_row_t* out = static_cast<sym_truth_table_row_t*>(
            std::calloc(n ? n : 1, sizeof(sym_truth_table_row_t)));
        if (!out) {
            set_status(SYM_ERR_OUT_OF_MEMORY);
            return NULL;
        }
        size_t built = 0;
        try {
            for (; built < n; ++built) {
                const std::vector<int>& inputs = rows[built].inputs;
                if (!inputs.empty()) {
                    out[built].inputs =
                        static_cast<int*>(std::malloc(inputs.size() * sizeof(int)));
                    if (!out[built].inputs) {
                        set_status(SYM_ERR_OUT_OF_MEMORY);
                        sym_truth_table_free(out, built + 1);
                        return NULL;
                    }
                    for (size_t j = 0; j < inputs.size(); ++j)
                        out[built].inputs[j] = inputs[j];
                    out[built].ninputs = inputs.size();
                }
                out[built].value = new sym_expr(rows[built].value);
            }
        } catch (...) {
            sym_truth_table_free(out, built + 1);
            set_status(map_exception());
            return NULL;
        }
        *out_rows = n;
        set_status(SYM_OK);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

void sym_truth_table_free(sym_truth_table_row_t* rows, size_t nrows) {
    if (!rows) return;
    for (size_t i = 0; i < nrows; ++i) {
        std::free(rows[i].inputs);
        delete rows[i].value;
    }
    std::free(rows);
}

sym_expr_t* sym_sop_form(const sym_expr_t* const* variables, size_t nvariables,
                         const int* minterms, size_t nminterms,
                         const int* dontcares, size_t ndontcares) {
    if ((nminterms > 0 && !minterms) || (ndontcares > 0 && !dontcares)) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    std::vector<symcpp::ExprPtr> vars;
    if (!collect_expr_args(variables, nvariables, vars)) return NULL;
    try {
        std::vector<symcpp::BoolInput> mt;
        mt.reserve(nminterms);
        for (size_t i = 0; i < nminterms; ++i)
            mt.push_back(symcpp::BoolInput(static_cast<long long>(minterms[i])));
        std::vector<symcpp::BoolInput> dc;
        dc.reserve(ndontcares);
        for (size_t i = 0; i < ndontcares; ++i)
            dc.push_back(symcpp::BoolInput(static_cast<long long>(dontcares[i])));
        sym_expr_t* result = new sym_expr(symcpp::SOPform(vars, mt, dc));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_pos_form(const sym_expr_t* const* variables, size_t nvariables,
                         const int* minterms, size_t nminterms,
                         const int* dontcares, size_t ndontcares) {
    if ((nminterms > 0 && !minterms) || (ndontcares > 0 && !dontcares)) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    std::vector<symcpp::ExprPtr> vars;
    if (!collect_expr_args(variables, nvariables, vars)) return NULL;
    try {
        std::vector<symcpp::BoolInput> mt;
        mt.reserve(nminterms);
        for (size_t i = 0; i < nminterms; ++i)
            mt.push_back(symcpp::BoolInput(static_cast<long long>(minterms[i])));
        std::vector<symcpp::BoolInput> dc;
        dc.reserve(ndontcares);
        for (size_t i = 0; i < ndontcares; ++i)
            dc.push_back(symcpp::BoolInput(static_cast<long long>(dontcares[i])));
        sym_expr_t* result = new sym_expr(symcpp::POSform(vars, mt, dc));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_anf_form(const sym_expr_t* const* variables, size_t nvariables,
                         const int* truthvalues, size_t ntruthvalues) {
    if (ntruthvalues > 0 && !truthvalues) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    std::vector<symcpp::ExprPtr> vars;
    if (!collect_expr_args(variables, nvariables, vars)) return NULL;
    try {
        std::vector<int> tv;
        if (ntruthvalues > 0)
            tv.assign(truthvalues, truthvalues + ntruthvalues);
        sym_expr_t* result = new sym_expr(symcpp::ANFform(vars, tv));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

int* sym_anf_coeffs(const int* truthvalues, size_t ntruthvalues, size_t* out_len) {
    if (!out_len || (ntruthvalues > 0 && !truthvalues)) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    *out_len = 0;
    try {
        std::vector<int> tv;
        if (ntruthvalues > 0)
            tv.assign(truthvalues, truthvalues + ntruthvalues);
        const std::vector<int> coeffs = symcpp::anf_coeffs(tv);
        int* out = static_cast<int*>(std::malloc(coeffs.size() * sizeof(int)));
        if (!out) {
            set_status(SYM_ERR_OUT_OF_MEMORY);
            return NULL;
        }
        for (size_t i = 0; i < coeffs.size(); ++i) out[i] = coeffs[i];
        *out_len = coeffs.size();
        set_status(SYM_OK);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

static sym_expr_t* bool_term_expr(const sym_expr_t* const* variables,
                                  size_t nvariables, long long value, int which) {
    std::vector<symcpp::ExprPtr> vars;
    if (!collect_expr_args(variables, nvariables, vars)) return NULL;
    try {
        symcpp::ExprPtr r;
        if (which == 0) r = symcpp::bool_minterm(value, vars);
        else if (which == 1) r = symcpp::bool_maxterm(value, vars);
        else r = symcpp::bool_monomial(value, vars);
        sym_expr_t* result = new sym_expr(r);
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_bool_minterm(long long value, const sym_expr_t* const* variables,
                             size_t nvariables) {
    return bool_term_expr(variables, nvariables, value, 0);
}

sym_expr_t* sym_bool_maxterm(long long value, const sym_expr_t* const* variables,
                             size_t nvariables) {
    return bool_term_expr(variables, nvariables, value, 1);
}

sym_expr_t* sym_bool_monomial(long long value, const sym_expr_t* const* variables,
                              size_t nvariables) {
    return bool_term_expr(variables, nvariables, value, 2);
}

void sym_string_free(char* s) { std::free(s); }

static sym_expr_t* wrap_parsed_expr(const symcpp::ExprPtr& expr) {
    if (!expr) {
        set_status(SYM_ERR_DOMAIN);
        return NULL;
    }
    sym_expr_t* result = new sym_expr(expr);
    set_status(SYM_OK);
    return result;
}

sym_expr_t* sym_sympify(const char* text) {
    if (!text) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        return wrap_parsed_expr(symcpp::parsing::sympify(std::string(text)));
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_parse_expr(const char* text) {
    if (!text) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        return wrap_parsed_expr(symcpp::parsing::parse_expr(std::string(text)));
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_parse_expr_ex(const char* text, unsigned int flags) {
    if (!text || (flags & ~7u) != 0) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        symcpp::parsing::ParseOptions options;
        options.transformations = symcpp::parsing::standard_transformations();
        if (flags & SYM_PARSE_IMPLICIT) {
            options.transformations.push_back(
                symcpp::parsing::Transformation::ImplicitMultiplicationApplication);
        }
        if (flags & SYM_PARSE_CONVERT_XOR) {
            options.transformations.push_back(symcpp::parsing::Transformation::ConvertXor);
        }
        if (flags & SYM_PARSE_RATIONAL) {
            options.transformations.push_back(symcpp::parsing::Transformation::Rationalize);
        }
        return wrap_parsed_expr(symcpp::parsing::parse_expr(std::string(text), options));
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

/* ------------------------------------------------------------------ */
/* Number theory (sympy.ntheory.slice)                                  */
/* ------------------------------------------------------------------ */

long long sym_ntheory_prime(long long n) {
    return ntheory_number_call([n]() { return symcpp::prime(n); });
}

long long sym_ntheory_primepi(long long n) {
    return ntheory_number_call([n]() { return symcpp::primepi(n); });
}

long long sym_ntheory_nextprime(long long n, long long ith) {
    return ntheory_number_call(
        [n, ith]() { return symcpp::nextprime(n, ith); });
}

long long sym_ntheory_prevprime(long long n) {
    return ntheory_number_call([n]() { return symcpp::prevprime(n); });
}

long long sym_ntheory_primorial(long long n, int nth) {
    return ntheory_number_call(
        [n, nth]() { return symcpp::primorial(n, nth != 0); });
}

long long sym_ntheory_composite(long long nth) {
    return ntheory_number_call([nth]() { return symcpp::composite(nth); });
}

long long sym_ntheory_compositepi(long long n) {
    return ntheory_number_call([n]() { return symcpp::compositepi(n); });
}

int sym_ntheory_isprime(long long n) {
    return ntheory_bool_call([n]() { return symcpp::isprime(n); });
}

int sym_ntheory_is_square(long long n) {
    return ntheory_bool_call([n]() { return symcpp::is_square(n); });
}

int sym_ntheory_is_mersenne_prime(long long n) {
    return ntheory_bool_call(
        [n]() { return symcpp::is_mersenne_prime(n); });
}

long long sym_ntheory_factorint(long long n, long long* out_primes,
                                long long* out_exponents, size_t capacity) {
    if (capacity > 0 && (!out_primes || !out_exponents)) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::Factorization factors = symcpp::factorint(n);
        size_t count = factors.size() < capacity ? factors.size() : capacity;
        size_t idx = 0;
        for (symcpp::Factorization::const_iterator it = factors.begin();
             it != factors.end() && idx < count; ++it, ++idx) {
            out_primes[idx] = it->first;
            out_exponents[idx] = it->second;
        }
        set_status(SYM_OK);
        return static_cast<long long>(factors.size());
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_ntheory_primefactors(long long n, long long* out,
                                   size_t capacity) {
    try {
        return fill_i64_array(symcpp::primefactors(n), out, capacity);
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_ntheory_divisors(long long n, long long* out, size_t capacity) {
    try {
        return fill_i64_array(symcpp::divisors(n), out, capacity);
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_ntheory_proper_divisors(long long n, long long* out,
                                      size_t capacity) {
    try {
        return fill_i64_array(symcpp::proper_divisors(n), out, capacity);
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_ntheory_divisor_count(long long n, long long modulus,
                                    int proper) {
    return ntheory_number_call([n, modulus, proper]() {
        return symcpp::divisor_count(n, modulus, proper != 0);
    });
}

long long sym_ntheory_divisor_sigma(long long n, long long k) {
    return ntheory_number_call([n, k]() { return symcpp::divisor_sigma(n, k); });
}

long long sym_ntheory_multiplicity(long long p, long long n) {
    return ntheory_number_call(
        [p, n]() { return symcpp::multiplicity(p, n); });
}

long long sym_ntheory_multiplicity_in_factorial(long long p, long long n) {
    return ntheory_number_call(
        [p, n]() { return symcpp::multiplicity_in_factorial(p, n); });
}

long long sym_ntheory_totient(long long n) {
    return ntheory_number_call([n]() { return symcpp::totient(n); });
}

long long sym_ntheory_reduced_totient(long long n) {
    return ntheory_number_call([n]() { return symcpp::reduced_totient(n); });
}

long long sym_ntheory_primenu(long long n) {
    return ntheory_number_call([n]() { return symcpp::primenu(n); });
}

long long sym_ntheory_primeomega(long long n) {
    return ntheory_number_call([n]() { return symcpp::primeomega(n); });
}

long long sym_ntheory_mobius(long long n) {
    return ntheory_number_call([n]() { return symcpp::mobius(n); });
}

long long sym_ntheory_core(long long n, long long t) {
    return ntheory_number_call([n, t]() { return symcpp::core(n, t); });
}

int sym_ntheory_is_perfect(long long n) {
    return ntheory_bool_call([n]() { return symcpp::is_perfect(n); });
}

int sym_ntheory_is_abundant(long long n) {
    return ntheory_bool_call([n]() { return symcpp::is_abundant(n); });
}

int sym_ntheory_is_deficient(long long n) {
    return ntheory_bool_call([n]() { return symcpp::is_deficient(n); });
}

int sym_ntheory_is_amicable(long long m, long long n) {
    return ntheory_bool_call([m, n]() { return symcpp::is_amicable(m, n); });
}

int sym_ntheory_is_carmichael(long long n) {
    return ntheory_bool_call([n]() { return symcpp::is_carmichael(n); });
}

long long sym_ntheory_abundance(long long n) {
    return ntheory_number_call([n]() { return symcpp::abundance(n); });
}

long long sym_ntheory_dra(long long n, long long b) {
    return ntheory_number_call([n, b]() { return symcpp::dra(n, b); });
}

long long sym_ntheory_drm(long long n, long long b) {
    return ntheory_number_call([n, b]() { return symcpp::drm(n, b); });
}

long long sym_ntheory_symmetric_residue(long long a, long long m) {
    return ntheory_number_call(
        [a, m]() { return symcpp::symmetric_residue(a, m); });
}

int sym_ntheory_crt(const long long* moduli, const long long* residues,
                    size_t n, int symmetric, int check,
                    long long* out_residue, long long* out_modulus) {
    if (!out_residue || !out_modulus || (n > 0 && (!moduli || !residues))) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        std::vector<long long> m;
        std::vector<long long> r;
        if (n > 0) {
            m.assign(moduli, moduli + n);
            r.assign(residues, residues + n);
        }
        symcpp::Congruence out;
        bool ok = symcpp::crt(m, r, out, symmetric != 0, check != 0);
        if (ok) {
            *out_residue = out.first;
            *out_modulus = out.second;
        }
        set_status(SYM_OK);
        return ok ? 1 : 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_ntheory_solve_congruence(const long long* residues,
                                 const long long* moduli, size_t n,
                                 int symmetric, long long* out_residue,
                                 long long* out_modulus) {
    if (!out_residue || !out_modulus || (n > 0 && (!residues || !moduli))) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        std::vector<symcpp::Congruence> congruences;
        congruences.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            congruences.push_back(symcpp::Congruence(residues[i], moduli[i]));
        }
        symcpp::Congruence out;
        bool ok = symcpp::solve_congruence(congruences, out, symmetric != 0);
        if (ok) {
            *out_residue = out.first;
            *out_modulus = out.second;
        }
        set_status(SYM_OK);
        return ok ? 1 : 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_ntheory_n_order(long long a, long long n) {
    return ntheory_number_call([a, n]() { return symcpp::n_order(a, n); });
}

int sym_ntheory_primitive_root(long long p, long long* out_root) {
    if (!out_root) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        long long root = 0;
        bool ok = symcpp::primitive_root(p, root);
        if (ok) *out_root = root;
        set_status(SYM_OK);
        return ok ? 1 : 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_ntheory_is_primitive_root(long long a, long long p) {
    return ntheory_bool_call(
        [a, p]() { return symcpp::is_primitive_root(a, p); });
}

long long sym_ntheory_legendre_symbol(long long a, long long p) {
    return ntheory_number_call(
        [a, p]() { return static_cast<long long>(symcpp::legendre_symbol(a, p)); });
}

long long sym_ntheory_jacobi_symbol(long long m, long long n) {
    return ntheory_number_call(
        [m, n]() { return static_cast<long long>(symcpp::jacobi_symbol(m, n)); });
}

long long sym_ntheory_quadratic_residues(long long p, long long* out,
                                         size_t capacity) {
    try {
        return fill_i64_array(symcpp::quadratic_residues(p), out, capacity);
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_ntheory_is_quad_residue(long long a, long long p) {
    return ntheory_bool_call([a, p]() { return symcpp::is_quad_residue(a, p); });
}

int sym_ntheory_sqrt_mod(long long a, long long p, long long* out_root) {
    if (!out_root) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        long long root = 0;
        bool ok = symcpp::sqrt_mod(a, p, root);
        if (ok) *out_root = root;
        set_status(SYM_OK);
        return ok ? 1 : 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_ntheory_sqrt_mod_iter(long long a, long long p, long long* out,
                                    size_t capacity) {
    try {
        return fill_i64_array(symcpp::sqrt_mod_iter(a, p), out, capacity);
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

long long sym_ntheory_digits(long long n, long long base, long long* out,
                             size_t capacity) {
    try {
        return fill_i64_array(symcpp::digits(n, base), out, capacity);
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_ntheory_is_palindromic(long long n, long long base) {
    return ntheory_bool_call(
        [n, base]() { return symcpp::is_palindromic(n, base); });
}

void sym_expr_free(sym_expr_t* expr) { delete expr; }

}  // extern "C"