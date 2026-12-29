// SymC++ C ABI implementation (src/capi/symcpp_c.cpp).
#include "symcpp/symcpp.h"

#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <new>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/expand.hpp"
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
#include "symcpp/polys/domains.hpp"
#include "symcpp/polys/polytools.hpp"

struct sym_expr {
    symcpp::ExprPtr expr;
    explicit sym_expr(const symcpp::ExprPtr& e) : expr(e) {}
};

struct sym_domain {
    const symcpp::polys::Domain* dom;
    explicit sym_domain(const symcpp::polys::Domain* d) : dom(d) {}
};

struct sym_poly {
    symcpp::polys::Poly poly;
    explicit sym_poly(const symcpp::polys::Poly& p) : poly(p) {}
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
    } catch (const symcpp::polys::BasePolynomialError&) {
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

const sym_domain_t* zz_domain_handle() {
    static const sym_domain handle(&symcpp::polys::ZZ);
    return &handle;
}

const sym_domain_t* qq_domain_handle() {
    static const sym_domain handle(&symcpp::polys::QQ);
    return &handle;
}

const sym_domain_t* domain_handle_from(const symcpp::polys::Domain* dom) {
    if (dom == &symcpp::polys::ZZ) return zz_domain_handle();
    if (dom == &symcpp::polys::QQ) return qq_domain_handle();
    return NULL;
}

template <typename Fn>
long long domain_number_call(Fn fn) {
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
int domain_bool_call(Fn fn) {
    try {
        int value = fn() ? 1 : 0;
        set_status(SYM_OK);
        return value;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

template <typename Fn>
int domain_meta_bool(const sym_domain_t* dom, Fn fn) {
    if (!dom || !dom->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    return domain_bool_call([dom, &fn]() { return fn(*dom->dom); });
}

void store_qq(sym_poly_qq_t* out, const symcpp::polys::PythonRational& value) {
    out->numerator = value.numerator();
    out->denominator = value.denominator();
}

template <typename Fn>
int domain_qq_unary(const sym_poly_qq_t* a, sym_poly_qq_t* out, Fn fn) {
    if (!a || !out) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational x(a->numerator, a->denominator);
        symcpp::polys::PythonRational result = fn(x);
        store_qq(out, result);
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

template <typename Fn>
int domain_qq_binary(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                     sym_poly_qq_t* out, Fn fn) {
    if (!a || !b || !out) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational x(a->numerator, a->denominator);
        symcpp::polys::PythonRational y(b->numerator, b->denominator);
        symcpp::polys::PythonRational result = fn(x, y);
        store_qq(out, result);
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

template <typename Fn>
int domain_qq_bool(const sym_poly_qq_t* a, Fn fn) {
    if (!a) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    return domain_bool_call([a, &fn]() {
        symcpp::polys::PythonRational x(a->numerator, a->denominator);
        return fn(x);
    });
}

bool collect_poly_gens(const char* const* gens, size_t ngens,
                       std::vector<std::string>& out) {
    if (ngens > 0 && !gens) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return false;
    }
    try {
        out.reserve(ngens);
        for (size_t i = 0; i < ngens; ++i) {
            if (!gens[i]) {
                set_status(SYM_ERR_INVALID_ARGUMENT);
                return false;
            }
            out.push_back(std::string(gens[i]));
        }
    } catch (...) {
        set_status(map_exception());
        return false;
    }
    return true;
}

template <typename Fn>
sym_poly_t* poly_new_call(Fn fn) {
    try {
        sym_poly_t* result = new sym_poly(fn());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

template <typename Fn>
sym_expr_t* poly_expr_call(Fn fn) {
    try {
        sym_expr_t* result = new sym_expr(fn());
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

template <typename Fn>
int poly_bool_call(const sym_poly_t* poly, Fn fn) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        int value = fn(poly->poly) ? 1 : 0;
        set_status(SYM_OK);
        return value;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

template <typename Fn>
long long poly_number_call(const sym_poly_t* poly, Fn fn) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return 0;
    }
    try {
        long long value = static_cast<long long>(fn(poly->poly));
        set_status(SYM_OK);
        return value;
    } catch (...) {
        set_status(map_exception());
        return 0;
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

sym_expr_t* sym_expand(const sym_expr_t* expr) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::expand(expr->expr));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_expand_with_options(const sym_expr_t* expr,
                                    const sym_expand_options_t* options) {
    if (!expr || !options) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        symcpp::ExpandOptions o;
        o.deep = options->deep != 0;
        o.power_base = options->power_base != 0;
        o.power_exp = options->power_exp != 0;
        o.mul = options->mul != 0;
        o.log = options->log != 0;
        o.multinomial = options->multinomial != 0;
        o.basic = options->basic != 0;
        o.func = options->func != 0;
        o.force = options->force != 0;
        o.factor = options->factor != 0;
        o.exact = options->exact != 0;
        o.frac = options->frac != 0;
        o.numer = options->numer != 0;
        o.denom = options->denom != 0;
        o.has_modulus = options->has_modulus != 0;
        o.modulus = options->modulus;
        sym_expr_t* result = new sym_expr(symcpp::expand(expr->expr, o));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_expand_mul(const sym_expr_t* expr, int deep) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(symcpp::expand_mul(expr->expr, deep != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_expand_multinomial(const sym_expr_t* expr, int deep) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result =
            new sym_expr(symcpp::expand_multinomial(expr->expr, deep != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_expand_log(const sym_expr_t* expr, int deep, int force,
                           int factor) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(
            symcpp::expand_log(expr->expr, deep != 0, force != 0, factor != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_expand_power_base(const sym_expr_t* expr, int deep, int force) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result = new sym_expr(
            symcpp::expand_power_base(expr->expr, deep != 0, force != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_expand_power_exp(const sym_expr_t* expr, int deep) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result =
            new sym_expr(symcpp::expand_power_exp(expr->expr, deep != 0));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_expand_func(const sym_expr_t* expr, int deep) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        sym_expr_t* result =
            new sym_expr(symcpp::expand_func(expr->expr, deep != 0));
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

const sym_domain_t* sym_domain_zz(void) { return zz_domain_handle(); }

const sym_domain_t* sym_domain_qq(void) { return qq_domain_handle(); }

const char* sym_domain_rep(const sym_domain_t* dom) {
    if (!dom || !dom->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    set_status(SYM_OK);
    return dom->dom->rep();
}

const char* sym_domain_class_name(const sym_domain_t* dom) {
    if (!dom || !dom->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    set_status(SYM_OK);
    return dom->dom->class_name();
}

const char* sym_domain_alias(const sym_domain_t* dom) {
    if (!dom || !dom->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    set_status(SYM_OK);
    return dom->dom->alias();
}

int sym_domain_is_ring(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_Ring();
    });
}

int sym_domain_is_field(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_Field();
    });
}

int sym_domain_is_zz(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_ZZ();
    });
}

int sym_domain_is_qq(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_QQ();
    });
}

int sym_domain_is_simple(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_Simple();
    });
}

int sym_domain_is_pid(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_PID();
    });
}

int sym_domain_is_numerical(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_Numerical();
    });
}

int sym_domain_is_conjugate(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_ConjugateDomain();
    });
}

int sym_domain_is_exact(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.is_Exact();
    });
}

int sym_domain_has_assoc_ring(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.has_assoc_Ring();
    });
}

int sym_domain_has_assoc_field(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.has_assoc_Field();
    });
}

int sym_domain_has_characteristic_zero(const sym_domain_t* dom) {
    return domain_meta_bool(dom, [](const symcpp::polys::Domain& d) {
        return d.has_CharacteristicZero();
    });
}

long long sym_domain_characteristic(const sym_domain_t* dom) {
    if (!dom || !dom->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return 0;
    }
    return domain_number_call([dom]() { return dom->dom->characteristic(); });
}

const sym_domain_t* sym_domain_get_ring(const sym_domain_t* dom) {
    if (!dom || !dom->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        const symcpp::polys::Domain* ring = dom->dom->get_ring();
        const sym_domain_t* handle = domain_handle_from(ring);
        if (!handle) {
            set_status(SYM_ERR_NOT_IMPLEMENTED);
            return NULL;
        }
        set_status(SYM_OK);
        return handle;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

const sym_domain_t* sym_domain_get_field(const sym_domain_t* dom) {
    if (!dom || !dom->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        const symcpp::polys::Domain* field = dom->dom->get_field();
        const sym_domain_t* handle = domain_handle_from(field);
        if (!handle) {
            set_status(SYM_ERR_NOT_IMPLEMENTED);
            return NULL;
        }
        set_status(SYM_OK);
        return handle;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

const sym_domain_t* sym_domain_unify(const sym_domain_t* a,
                                     const sym_domain_t* b) {
    if (!a || !b || !a->dom || !b->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        const symcpp::polys::Domain* result = a->dom->unify(*b->dom);
        const sym_domain_t* handle = domain_handle_from(result);
        if (!handle) {
            set_status(SYM_ERR_NOT_IMPLEMENTED);
            return NULL;
        }
        set_status(SYM_OK);
        return handle;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

int sym_domain_equal(const sym_domain_t* a, const sym_domain_t* b) {
    if (!a || !b || !a->dom || !b->dom) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    set_status(SYM_OK);
    return (*a->dom == *b->dom) ? 1 : 0;
}

int sym_domain_zz_from_expr(const sym_expr_t* expr, long long* out_value) {
    if (!expr || !out_value) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        long long value = symcpp::polys::ZZ.from_sympy(expr->expr);
        *out_value = value;
        set_status(SYM_OK);
        return 1;
    } catch (const symcpp::polys::CoercionFailed&) {
        set_status(SYM_OK);
        return 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

sym_expr_t* sym_domain_zz_to_expr(long long value) {
    try {
        sym_expr_t* result =
            new sym_expr(symcpp::polys::ZZ.to_sympy(value));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

int sym_domain_qq_from_expr(const sym_expr_t* expr,
                            sym_poly_qq_t* out_value) {
    if (!expr || !out_value) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational value =
            symcpp::polys::QQ.from_sympy(expr->expr);
        store_qq(out_value, value);
        set_status(SYM_OK);
        return 1;
    } catch (const symcpp::polys::CoercionFailed&) {
        set_status(SYM_OK);
        return 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

sym_expr_t* sym_domain_qq_to_expr(const sym_poly_qq_t* value) {
    if (!value) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        symcpp::polys::PythonRational q(value->numerator, value->denominator);
        sym_expr_t* result =
            new sym_expr(symcpp::polys::QQ.to_sympy(q));
        set_status(SYM_OK);
        return result;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

long long sym_domain_zz_add(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.add(a, b);
    });
}

long long sym_domain_zz_sub(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.sub(a, b);
    });
}

long long sym_domain_zz_mul(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.mul(a, b);
    });
}

long long sym_domain_zz_pow(long long a, long long exponent) {
    return domain_number_call([a, exponent]() {
        return symcpp::polys::ZZ.pow(a, exponent);
    });
}

long long sym_domain_zz_neg(long long a) {
    return domain_number_call([a]() { return symcpp::polys::ZZ.neg(a); });
}

long long sym_domain_zz_abs(long long a) {
    return domain_number_call([a]() { return symcpp::polys::ZZ.abs(a); });
}

long long sym_domain_zz_quo(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.quo(a, b);
    });
}

long long sym_domain_zz_rem(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.rem(a, b);
    });
}

long long sym_domain_zz_exquo(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.exquo(a, b);
    });
}

long long sym_domain_zz_invert(long long a, long long mod) {
    return domain_number_call([a, mod]() {
        return symcpp::polys::ZZ.invert(a, mod);
    });
}

long long sym_domain_zz_revert(long long a) {
    return domain_number_call([a]() { return symcpp::polys::ZZ.revert(a); });
}

long long sym_domain_zz_gcd(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.gcd(a, b);
    });
}

long long sym_domain_zz_lcm(long long a, long long b) {
    return domain_number_call([a, b]() {
        return symcpp::polys::ZZ.lcm(a, b);
    });
}

long long sym_domain_zz_sqrt(long long a) {
    return domain_number_call([a]() { return symcpp::polys::ZZ.sqrt(a); });
}

long long sym_domain_zz_factorial(long long n) {
    return domain_number_call([n]() {
        return symcpp::polys::ZZ.factorial(n);
    });
}

long long sym_domain_zz_canonical_unit(long long a) {
    return domain_number_call([a]() {
        return symcpp::polys::ZZ.canonical_unit(a);
    });
}

int sym_domain_zz_is_unit(long long a) {
    return domain_bool_call([a]() { return symcpp::polys::ZZ.is_unit(a); });
}

int sym_domain_zz_is_square(long long a) {
    return domain_bool_call([a]() { return symcpp::polys::ZZ.is_square(a); });
}

int sym_domain_zz_exsqrt(long long a, long long* out_root) {
    if (!out_root) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        long long root = 0;
        bool ok = symcpp::polys::ZZ.exsqrt(a, root);
        if (ok) *out_root = root;
        set_status(SYM_OK);
        return ok ? 1 : 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_zz_is_zero(long long a) {
    return domain_bool_call([a]() { return symcpp::polys::ZZ.is_zero(a); });
}

int sym_domain_zz_is_one(long long a) {
    return domain_bool_call([a]() { return symcpp::polys::ZZ.is_one(a); });
}

int sym_domain_zz_is_positive(long long a) {
    return domain_bool_call([a]() {
        return symcpp::polys::ZZ.is_positive(a);
    });
}

int sym_domain_zz_is_negative(long long a) {
    return domain_bool_call([a]() {
        return symcpp::polys::ZZ.is_negative(a);
    });
}

int sym_domain_zz_is_nonpositive(long long a) {
    return domain_bool_call([a]() {
        return symcpp::polys::ZZ.is_nonpositive(a);
    });
}

int sym_domain_zz_is_nonnegative(long long a) {
    return domain_bool_call([a]() {
        return symcpp::polys::ZZ.is_nonnegative(a);
    });
}

int sym_domain_zz_div(long long a, long long b, long long* out_q,
                      long long* out_r) {
    if (!out_q || !out_r) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        std::pair<long long, long long> result = symcpp::polys::ZZ.div(a, b);
        *out_q = result.first;
        *out_r = result.second;
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_zz_gcdex(long long a, long long b, long long* out_s,
                        long long* out_t, long long* out_g) {
    if (!out_s || !out_t || !out_g) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        long long s = 0, t = 0, g = 0;
        std::tie(s, t, g) = symcpp::polys::ZZ.gcdex(a, b);
        *out_s = s;
        *out_t = t;
        *out_g = g;
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_zz_half_gcdex(long long a, long long b, long long* out_s,
                             long long* out_h) {
    if (!out_s || !out_h) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        std::pair<long long, long long> result =
            symcpp::polys::ZZ.half_gcdex(a, b);
        *out_s = result.first;
        *out_h = result.second;
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_zz_cofactors(long long a, long long b, long long* out_g,
                            long long* out_ca, long long* out_cb) {
    if (!out_g || !out_ca || !out_cb) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        long long g = 0, ca = 0, cb = 0;
        std::tie(g, ca, cb) = symcpp::polys::ZZ.cofactors(a, b);
        *out_g = g;
        *out_ca = ca;
        *out_cb = cb;
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_zz_convert_from_qq(const sym_poly_qq_t* value,
                                  long long* out_value) {
    if (!value || !out_value) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational q(value->numerator, value->denominator);
        long long converted =
            symcpp::polys::ZZ.convert_from(q, symcpp::polys::QQ);
        *out_value = converted;
        set_status(SYM_OK);
        return 1;
    } catch (const symcpp::polys::CoercionFailed&) {
        set_status(SYM_OK);
        return 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_qq_make(long long numerator, long long denominator,
                       sym_poly_qq_t* out_value) {
    if (!out_value) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational value(numerator, denominator);
        store_qq(out_value, value);
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_qq_add(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.add(x, y);
                            });
}

int sym_domain_qq_sub(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.sub(x, y);
                            });
}

int sym_domain_qq_mul(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.mul(x, y);
                            });
}

int sym_domain_qq_pow(const sym_poly_qq_t* a, long long exponent,
                      sym_poly_qq_t* out_value) {
    return domain_qq_unary(a, out_value, [exponent](
                                            const symcpp::polys::PythonRational& x) {
        return symcpp::polys::QQ.pow(x, exponent);
    });
}

int sym_domain_qq_neg(const sym_poly_qq_t* a, sym_poly_qq_t* out_value) {
    return domain_qq_unary(a, out_value,
                           [](const symcpp::polys::PythonRational& x) {
                               return symcpp::polys::QQ.neg(x);
                           });
}

int sym_domain_qq_abs(const sym_poly_qq_t* a, sym_poly_qq_t* out_value) {
    return domain_qq_unary(a, out_value,
                           [](const symcpp::polys::PythonRational& x) {
                               return symcpp::polys::QQ.abs(x);
                           });
}

int sym_domain_qq_quo(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.quo(x, y);
                            });
}

int sym_domain_qq_rem(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.rem(x, y);
                            });
}

int sym_domain_qq_exquo(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                        sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.exquo(x, y);
                            });
}

int sym_domain_qq_div(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_q, sym_poly_qq_t* out_r) {
    if (!a || !b || !out_q || !out_r) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational x(a->numerator, a->denominator);
        symcpp::polys::PythonRational y(b->numerator, b->denominator);
        std::pair<symcpp::polys::PythonRational,
                  symcpp::polys::PythonRational> result =
            symcpp::polys::QQ.div(x, y);
        store_qq(out_q, result.first);
        store_qq(out_r, result.second);
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_qq_invert(const sym_poly_qq_t* a, const sym_poly_qq_t* mod,
                         sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, mod, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.invert(x, y);
                            });
}

int sym_domain_qq_revert(const sym_poly_qq_t* a, sym_poly_qq_t* out_value) {
    return domain_qq_unary(a, out_value,
                           [](const symcpp::polys::PythonRational& x) {
                               return symcpp::polys::QQ.revert(x);
                           });
}

int sym_domain_qq_is_unit(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_unit(x);
                          });
}

int sym_domain_qq_gcd(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.gcd(x, y);
                            });
}

int sym_domain_qq_lcm(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                      sym_poly_qq_t* out_value) {
    return domain_qq_binary(a, b, out_value,
                            [](const symcpp::polys::PythonRational& x,
                               const symcpp::polys::PythonRational& y) {
                                return symcpp::polys::QQ.lcm(x, y);
                            });
}

int sym_domain_qq_gcdex(const sym_poly_qq_t* a, const sym_poly_qq_t* b,
                        sym_poly_qq_t* out_s, sym_poly_qq_t* out_t,
                        sym_poly_qq_t* out_g) {
    if (!a || !b || !out_s || !out_t || !out_g) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational x(a->numerator, a->denominator);
        symcpp::polys::PythonRational y(b->numerator, b->denominator);
        symcpp::polys::PythonRational s, t, g;
        std::tie(s, t, g) = symcpp::polys::QQ.gcdex(x, y);
        store_qq(out_s, s);
        store_qq(out_t, t);
        store_qq(out_g, g);
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_qq_canonical_unit(const sym_poly_qq_t* a,
                                 sym_poly_qq_t* out_value) {
    return domain_qq_unary(a, out_value,
                           [](const symcpp::polys::PythonRational& x) {
                               return symcpp::polys::QQ.canonical_unit(x);
                           });
}

int sym_domain_qq_conjugate(const sym_poly_qq_t* a,
                            sym_poly_qq_t* out_value) {
    return domain_qq_unary(a, out_value,
                           [](const symcpp::polys::PythonRational& x) {
                               return symcpp::polys::QQ.conjugate(x);
                           });
}

int sym_domain_qq_is_square(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_square(x);
                          });
}

int sym_domain_qq_exsqrt(const sym_poly_qq_t* a, sym_poly_qq_t* out_root) {
    if (!a || !out_root) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational x(a->numerator, a->denominator);
        symcpp::polys::PythonRational root;
        bool ok = symcpp::polys::QQ.exsqrt(x, root);
        if (ok) store_qq(out_root, root);
        set_status(SYM_OK);
        return ok ? 1 : 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_domain_qq_is_zero(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_zero(x);
                          });
}

int sym_domain_qq_is_one(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_one(x);
                          });
}

int sym_domain_qq_is_positive(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_positive(x);
                          });
}

int sym_domain_qq_is_negative(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_negative(x);
                          });
}

int sym_domain_qq_is_nonpositive(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_nonpositive(x);
                          });
}

int sym_domain_qq_is_nonnegative(const sym_poly_qq_t* a) {
    return domain_qq_bool(a,
                          [](const symcpp::polys::PythonRational& x) {
                              return symcpp::polys::QQ.is_nonnegative(x);
                          });
}

int sym_domain_qq_convert_from_zz(long long value, sym_poly_qq_t* out_value) {
    if (!out_value) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        symcpp::polys::PythonRational converted =
            symcpp::polys::QQ.convert_from(value, symcpp::polys::ZZ);
        store_qq(out_value, converted);
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}


/* Polynomials (polys.polytools slice). */
sym_poly_t* sym_poly_from_expr(const sym_expr_t* expr,
                               const char* const* gens, size_t ngens,
                               const char* domain) {
    if (!expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    std::vector<std::string> gs;
    if (!collect_poly_gens(gens, ngens, gs)) return NULL;
    std::string dom = form_string(domain);
    return poly_new_call(
        [&]() { return symcpp::polys::Poly::from_expr(expr->expr, gs, dom); });
}

sym_poly_t* sym_poly_from_dict(const char* const* gens, size_t ngens,
                               const int* exponents,
                               const long long* numerators,
                               const long long* denominators,
                               size_t nterms, const char* domain) {
    if (ngens > 0 && !gens) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    if (nterms > 0 &&
        (!numerators || !denominators || (ngens > 0 && !exponents))) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    if (ngens != 0 && nterms > std::numeric_limits<size_t>::max() / ngens) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    std::vector<std::string> gs;
    if (!collect_poly_gens(gens, ngens, gs)) return NULL;
    std::string dom = form_string(domain);
    try {
        std::map<std::vector<int>, symcpp::polys::PythonRational> rep;
        for (size_t t = 0; t < nterms; ++t) {
            std::vector<int> monom(ngens);
            for (size_t i = 0; i < ngens; ++i) {
                monom[i] = exponents[t * ngens + i];
            }
            rep[monom] = symcpp::polys::PythonRational(numerators[t],
                                                       denominators[t]);
        }
        return poly_new_call([&]() {
            return symcpp::polys::Poly::from_dict(gs, rep, dom);
        });
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_poly_t* sym_poly_zero(const char* const* gens, size_t ngens,
                          const char* domain) {
    std::vector<std::string> gs;
    if (!collect_poly_gens(gens, ngens, gs)) return NULL;
    std::string dom = form_string(domain);
    return poly_new_call([&]() { return symcpp::polys::Poly::zero(gs, dom); });
}

sym_poly_t* sym_poly_one(const char* const* gens, size_t ngens,
                         const char* domain) {
    std::vector<std::string> gs;
    if (!collect_poly_gens(gens, ngens, gs)) return NULL;
    std::string dom = form_string(domain);
    return poly_new_call([&]() { return symcpp::polys::Poly::one(gs, dom); });
}

void sym_poly_free(sym_poly_t* poly) { delete poly; }

char* sym_poly_str(const sym_poly_t* poly) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        char* out = dup_string(poly->poly.str());
        set_status(out ? SYM_OK : SYM_ERR_OUT_OF_MEMORY);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_poly_as_expr(const sym_poly_t* poly) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    return poly_expr_call([&]() { return poly->poly.as_expr(); });
}

char* sym_poly_domain_name(const sym_poly_t* poly) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    try {
        char* out = dup_string(poly->poly.domain_name());
        set_status(out ? SYM_OK : SYM_ERR_OUT_OF_MEMORY);
        return out;
    } catch (...) {
        set_status(map_exception());
        return NULL;
    }
}

sym_expr_t* sym_poly_lc(const sym_poly_t* poly) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    return poly_expr_call([&]() { return poly->poly.LC(); });
}

sym_expr_t* sym_poly_tc(const sym_poly_t* poly) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    return poly_expr_call([&]() { return poly->poly.TC(); });
}

sym_expr_t* sym_poly_content(const sym_poly_t* poly) {
    if (!poly) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    return poly_expr_call([&]() { return poly->poly.content(); });
}

long long sym_poly_length(const sym_poly_t* poly) {
    return poly_number_call(poly, [](const symcpp::polys::Poly& p) {
        return static_cast<long long>(p.length());
    });
}

long long sym_poly_degree(const sym_poly_t* poly, int gen) {
    return poly_number_call(poly, [gen](const symcpp::polys::Poly& p) {
        return static_cast<long long>(p.degree(gen));
    });
}

long long sym_poly_total_degree(const sym_poly_t* poly) {
    return poly_number_call(poly, [](const symcpp::polys::Poly& p) {
        return static_cast<long long>(p.total_degree());
    });
}

int sym_poly_homogeneous_order(const sym_poly_t* poly, long long* out_order) {
    if (!poly || !out_order) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        long long order = 0;
        bool has = poly->poly.homogeneous_order(order);
        if (has) *out_order = order;
        set_status(SYM_OK);
        return has ? 1 : 0;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_poly_eq(const sym_poly_t* a, const sym_poly_t* b, int strict) {
    if (!a || !b) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    try {
        int value = a->poly.eq(b->poly, strict != 0) ? 1 : 0;
        set_status(SYM_OK);
        return value;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_poly_is_zero(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_zero(); });
}
int sym_poly_is_one(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_one(); });
}
int sym_poly_is_monic(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_monic(); });
}
int sym_poly_is_primitive(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_primitive(); });
}
int sym_poly_is_ground(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_ground(); });
}
int sym_poly_is_linear(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_linear(); });
}
int sym_poly_is_quadratic(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_quadratic(); });
}
int sym_poly_is_monomial(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_monomial(); });
}
int sym_poly_is_homogeneous(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_homogeneous(); });
}
int sym_poly_is_univariate(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_univariate(); });
}
int sym_poly_is_multivariate(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_multivariate(); });
}
int sym_poly_is_sqf(const sym_poly_t* p) {
    return poly_bool_call(p, [](const symcpp::polys::Poly& x) { return x.is_sqf(); });
}

sym_poly_t* sym_poly_add(const sym_poly_t* a, const sym_poly_t* b) {
    if (!a || !b) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return a->poly.add(b->poly); });
}
sym_poly_t* sym_poly_sub(const sym_poly_t* a, const sym_poly_t* b) {
    if (!a || !b) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return a->poly.sub(b->poly); });
}
sym_poly_t* sym_poly_mul(const sym_poly_t* a, const sym_poly_t* b) {
    if (!a || !b) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return a->poly.mul(b->poly); });
}
sym_poly_t* sym_poly_neg(const sym_poly_t* p) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.neg(); });
}
sym_poly_t* sym_poly_abs(const sym_poly_t* p) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.abs(); });
}
sym_poly_t* sym_poly_sqr(const sym_poly_t* p) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.sqr(); });
}
sym_poly_t* sym_poly_pow(const sym_poly_t* p, int exponent) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.pow(exponent); });
}
sym_poly_t* sym_poly_add_ground(const sym_poly_t* p, const sym_expr_t* g) {
    if (!p || !g) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.add_ground(g->expr); });
}
sym_poly_t* sym_poly_sub_ground(const sym_poly_t* p, const sym_expr_t* g) {
    if (!p || !g) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.sub_ground(g->expr); });
}
sym_poly_t* sym_poly_mul_ground(const sym_poly_t* p, const sym_expr_t* g) {
    if (!p || !g) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.mul_ground(g->expr); });
}

int sym_poly_div(const sym_poly_t* f, const sym_poly_t* g, int auto_flag,
                 sym_poly_t** out_q, sym_poly_t** out_r) {
    if (!f || !g || !out_q || !out_r) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    *out_q = NULL;
    *out_r = NULL;
    try {
        std::pair<symcpp::polys::Poly, symcpp::polys::Poly> qr =
            f->poly.div(g->poly, auto_flag != 0);
        sym_poly_t* qh = new sym_poly(qr.first);
        sym_poly_t* rh = NULL;
        try {
            rh = new sym_poly(qr.second);
        } catch (...) {
            delete qh;
            throw;
        }
        *out_q = qh;
        *out_r = rh;
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

sym_poly_t* sym_poly_rem(const sym_poly_t* f, const sym_poly_t* g, int auto_flag) {
    if (!f || !g) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return f->poly.rem(g->poly, auto_flag != 0); });
}
sym_poly_t* sym_poly_quo(const sym_poly_t* f, const sym_poly_t* g, int auto_flag) {
    if (!f || !g) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return f->poly.quo(g->poly, auto_flag != 0); });
}
sym_poly_t* sym_poly_exquo(const sym_poly_t* f, const sym_poly_t* g, int auto_flag) {
    if (!f || !g) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return f->poly.exquo(g->poly, auto_flag != 0); });
}
sym_poly_t* sym_poly_gcd(const sym_poly_t* a, const sym_poly_t* b) {
    if (!a || !b) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return a->poly.gcd(b->poly); });
}
sym_poly_t* sym_poly_lcm(const sym_poly_t* a, const sym_poly_t* b) {
    if (!a || !b) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return a->poly.lcm(b->poly); });
}

int sym_poly_cofactors(const sym_poly_t* f, const sym_poly_t* g,
                       sym_poly_t** out_cff, sym_poly_t** out_cfg) {
    if (!f || !g || !out_cff || !out_cfg) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    *out_cff = NULL;
    *out_cfg = NULL;
    try {
        std::pair<symcpp::polys::Poly, symcpp::polys::Poly> cf =
            f->poly.cofactors(g->poly);
        sym_poly_t* h1 = new sym_poly(cf.first);
        sym_poly_t* h2 = NULL;
        try {
            h2 = new sym_poly(cf.second);
        } catch (...) {
            delete h1;
            throw;
        }
        *out_cff = h1;
        *out_cfg = h2;
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

int sym_poly_primitive(const sym_poly_t* p, sym_expr_t** out_content,
                       sym_poly_t** out_primitive) {
    if (!p || !out_content || !out_primitive) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    *out_content = NULL;
    *out_primitive = NULL;
    try {
        std::pair<symcpp::ExprPtr, symcpp::polys::Poly> pr =
            p->poly.primitive();
        sym_expr_t* ch = new sym_expr(pr.first);
        sym_poly_t* ph = NULL;
        try {
            ph = new sym_poly(pr.second);
        } catch (...) {
            delete ch;
            throw;
        }
        *out_content = ch;
        *out_primitive = ph;
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

sym_poly_t* sym_poly_monic(const sym_poly_t* p, int auto_flag) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.monic(auto_flag != 0); });
}

sym_poly_t* sym_poly_diff(const sym_poly_t* p, int gen, int times) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.diff(gen, times); });
}

int sym_poly_eval(const sym_poly_t* p, const char* gen,
                  const sym_expr_t* value, int auto_flag,
                  sym_poly_t** out_poly, sym_expr_t** out_expr) {
    if (!p || !gen || !value || !out_poly || !out_expr) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return -1;
    }
    *out_poly = NULL;
    *out_expr = NULL;
    try {
        symcpp::polys::PolyOrExpr r =
            p->poly.eval(std::string(gen), value->expr, auto_flag != 0);
        if (r.is_poly()) {
            *out_poly = new sym_poly(r.as_poly());
        } else {
            *out_expr = new sym_expr(r.as_expr());
        }
        set_status(SYM_OK);
        return 1;
    } catch (...) {
        set_status(map_exception());
        return -1;
    }
}

sym_poly_t* sym_poly_homogenize(const sym_poly_t* p, const char* s) {
    if (!p || !s) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.homogenize(std::string(s)); });
}

sym_poly_t* sym_poly_sqf_part(const sym_poly_t* p) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_new_call([&]() { return p->poly.sqf_part(); });
}

sym_expr_t* sym_poly_resultant(const sym_poly_t* a, const sym_poly_t* b) {
    if (!a || !b) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_expr_call([&]() { return a->poly.resultant(b->poly); });
}

sym_expr_t* sym_poly_discriminant(const sym_poly_t* p) {
    if (!p) { set_status(SYM_ERR_INVALID_ARGUMENT); return NULL; }
    return poly_expr_call([&]() { return p->poly.discriminant(); });
}

void sym_expr_free(sym_expr_t* expr) { delete expr; }

}  // extern "C"