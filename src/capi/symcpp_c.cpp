// SymC++ C ABI implementation (src/capi/symcpp_c.cpp).
#include "symcpp/symcpp.h"

#include <cstdlib>
#include <cstring>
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
    } catch (const symcpp::BaseCoreError&) {
        return SYM_ERR_DOMAIN;
    } catch (...) {
        return SYM_ERR_INTERNAL;
    }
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

static sym_expr_t* collect_and_call(const sym_expr_t* const* args, size_t nargs, bool is_add) {
    if (nargs > 0 && !args) {
        set_status(SYM_ERR_INVALID_ARGUMENT);
        return NULL;
    }
    std::vector<symcpp::ExprPtr> exprs;
    exprs.reserve(nargs);
    for (size_t i = 0; i < nargs; ++i) {
        if (!args[i]) {
            set_status(SYM_ERR_INVALID_ARGUMENT);
            return NULL;
        }
        exprs.push_back(args[i]->expr);
    }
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

void sym_string_free(char* s) { std::free(s); }

void sym_expr_free(sym_expr_t* expr) { delete expr; }

}  // extern "C"