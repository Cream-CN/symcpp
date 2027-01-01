// SymC++ codegen/codegen.cpp
#include "symcpp/codegen/codegen.hpp"

#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/expr.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/printing/str.hpp"

namespace symcpp {
namespace codegen {
namespace {

bool is_neg_one(const ExprPtr& e) {
    return e->is_Rational() && static_cast<const Rational&>(*e).p_str() == "-1" &&
           static_cast<const Rational&>(*e).q_str() == "1";
}
bool is_one(const ExprPtr& e) {
    return e->is_Rational() && static_cast<const Rational&>(*e).p_str() == "1" &&
           static_cast<const Rational&>(*e).q_str() == "1";
}
bool is_minus_half(const ExprPtr& e) { return false; }

std::string rat_str(const Rational& r, bool c) {
    if (r.q_str() == "1") return r.p_str();
    if (c) return r.p_str() + ".0/" + r.q_str() + ".0";
    return r.p_str() + "/" + r.q_str();
}
bool is_neg_rat(const Rational& r) { return !r.p_str().empty() && r.p_str()[0] == '-'; }
ExprPtr abs_rat_expr(const Rational& r) {
    if (!is_neg_rat(r)) return Rational::make(std::stoll(r.p_str()), std::stoll(r.q_str()));
    std::string p = r.p_str().substr(1);
    return Rational::make(std::stoll(p), std::stoll(r.q_str()));
}

std::string gen(const ExprPtr& expr, bool c);

std::string wrap_add(const std::string& s, const ExprPtr& e) {
    if (e->is_Add()) return "(" + s + ")";
    return s;
}

std::string gen_atom(const ExprPtr& e, bool c) {
    switch (e->kind()) {
        case NodeKind_Integer:
            return static_cast<const Rational&>(*e).p_str();
        case NodeKind_Rational:
            return rat_str(static_cast<const Rational&>(*e), c);
        case NodeKind_Float: {
            std::string s = printing::sstr(e);
            if (c) {
                std::size_t dot = s.find('.');
                if (dot != std::string::npos) {
                    while (s.size() > dot + 2 && s.back() == '0') s.pop_back();
                }
            }
            return s;
        }
        case NodeKind_Symbol:
            return static_cast<const Symbol*>(e.get())->name();
        case NodeKind_ImaginaryUnit:
            return c ? "I" : "1j";
        case NodeKind_Exp1:
            return c ? "M_E" : "math.e";
        case NodeKind_Pi:
            return c ? "M_PI" : "math.pi";
        default:
            break;
    }
    throw CodegenError("codegen: unsupported atom " + printing::sstr(e));
}

bool negative_number(const ExprPtr& e) {
    if (!e || !e->is_Number()) return false;
    std::string s = printing::sstr(e);
    return !s.empty() && s[0] == '-';
}

bool needs_parens_base_py(const ExprPtr& base) {
    if (base->is_Add() || base->is_Mul() || base->is_Pow()) return true;
    if (base->is_Rational()) {
        const Rational& r = static_cast<const Rational&>(*base);
        return r.q_str() != "1" || (!r.p_str().empty() && r.p_str()[0] == '-');
    }
    if (base->is_Integer() || base->is_Float()) return negative_number(base);
    return false;
}

bool needs_parens_exp_py(const ExprPtr& e) {
    if (e->is_Add() || e->is_Mul() || e->is_Pow()) return true;
    if (e->is_Number()) return negative_number(e);
    return false;
}

std::string gen_pow(const ExprPtr& base, const ExprPtr& exponent, bool c) {
    if (exponent->is_Rational()) {
        const Rational& r = static_cast<const Rational&>(*exponent);
        if (r.q_str() == "2" && r.p_str() == "1") {
            std::string b = gen(base, c);
            return c ? "sqrt(" + b + ")" : "math.sqrt(" + b + ")";
        }
        if (r.q_str() == "3" && r.p_str() == "1" && c) {
            return "cbrt(" + gen(base, true) + ")";
        }
        if (!c && r.q_str() == "2" && r.p_str() == "-1") {
            return "1/math.sqrt(" + gen(base, false) + ")";
        }
        if (r.q_str() == "1") {
            long long n = std::stoll(r.p_str());
            if (n == -1) {
                std::string b = gen(base, c);
                if (c) return "1.0/" + wrap_add(b, base);
                if (needs_parens_base_py(base) || base->is_Add()) b = "(" + b + ")";
                return "1/" + b;
            }
            std::string b = gen(base, c);
            std::string es = r.p_str();
            if (c) return "pow(" + b + ", " + es + ")";
            if (needs_parens_base_py(base)) b = "(" + b + ")";
            if (n < 0) es = "(" + es + ")";
            return b + "**" + es;
        }
        std::string b = gen(base, c);
        std::string es = rat_str(r, c);
        if (c) return "pow(" + b + ", " + es + ")";
        if (needs_parens_base_py(base)) b = "(" + b + ")";
        return b + "**(" + es + ")";
    }
    std::string b = gen(base, c);
    std::string es = gen(exponent, c);
    if (c) return "pow(" + b + ", " + es + ")";
    if (needs_parens_base_py(base)) b = "(" + b + ")";
    if (needs_parens_exp_py(exponent)) es = "(" + es + ")";
    return b + "**" + es;
}

std::string gen_mul(const ExprPtr& expr, bool c) {
    bool negative = false;
    std::vector<ExprPtr> num, den;
    std::vector<ExprPtr> args = as_ordered_factors(expr);
    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& f = args[i];
        if (is_neg_one(f)) { negative = !negative; continue; }
        if (f->is_Rational()) {
            const Rational& r = static_cast<const Rational&>(*f);
            if (is_neg_rat(r)) { negative = !negative; num.push_back(abs_rat_expr(r)); }
            else if (!is_one(f)) num.push_back(f);
            continue;
        }
        if (f->is_Pow() && f->args()[1]->is_Integer()) {
            const Rational& er = static_cast<const Rational&>(*f->args()[1]);
            long long n = std::stoll(er.p_str());
            if (n < 0) {
                ExprPtr pos = Pow::make(f->args()[0], Integer::make(-n));
                den.push_back(pos);
                continue;
            }
        }
        num.push_back(f);
    }
    auto render_factor = [&](const ExprPtr& f, bool in_num) -> std::string {
        if (f->is_Rational()) {
            const Rational& r = static_cast<const Rational&>(*f);
            std::string s = rat_str(r, c);
            if (c && r.q_str() != "1") return "(" + s + ")";
            if (!c && r.q_str() != "1") return "(" + s + ")";
            return s;
        }
        std::string s = gen(f, c);
        if (f->is_Add()) return "(" + s + ")";
        if (!c) {
            if (f->is_Pow() && !f->args()[1]->is_Integer() && !(f->args()[1]->is_Rational() && f->args()[1]->is_Integer())) return s;
        }
        (void)in_num;
        return s;
    };
    std::vector<std::string> ns;
    for (auto& f : num) {
        if (f->is_Rational()) {
            const Rational& r = static_cast<const Rational&>(*f);
            std::string s = rat_str(r, c);
            if (c && r.q_str() != "1") s = "(" + s + ")";
            else if (r.q_str() != "1") s = "(" + s + ")";
            ns.push_back(s);
        } else {
            ns.push_back(render_factor(f, true));
        }
    }
    std::vector<std::string> ds;
    for (auto& f : den) {
        ExprPtr base = f->is_Pow() ? f->args()[0] : f;
        std::string s = gen(base, c);
        if (base->is_Add() || base->is_Mul()) s = "(" + s + ")";
        // Negative exponent with magnitude >1: keep pow(base, -n) in denominator?
        if (f->is_Pow()) {
            const Rational& er = static_cast<const Rational&>(*f->args()[1]);
            long long n = std::stoll(er.p_str());
            if (n != 1) s = c ? "pow(" + gen(base, c) + ", " + std::to_string(n) + ")"
                              : s + "**" + std::to_string(n);
        }
        ds.push_back(s);
    }
    std::string out;
    if (negative) out += "-";
    if (ns.empty()) {
        if (ds.empty()) return negative ? "-1" : "1";
        out += (c && ds.size() == 1) ? "1.0" : "1";
    } else {
        for (std::size_t i = 0; i < ns.size(); ++i) {
            if (i) out += "*";
            out += ns[i];
        }
    }
    if (!ds.empty()) {
        out += "/";
        if (ds.size() == 1) out += ds[0];
        else { out += "("; for (std::size_t i = 0; i < ds.size(); ++i) { if (i) out += "*"; out += ds[i]; } out += ")"; }
    }
    return out;
}

std::string gen_add(const ExprPtr& expr, bool c) {
    std::string out;
    std::vector<ExprPtr> args = as_ordered_terms(expr);
    for (std::size_t i = 0; i < args.size(); ++i) {
        const ExprPtr& t = args[i];
        bool neg = false;
        ExprPtr pos = t;
        if (t->is_Rational()) {
            const Rational& r = static_cast<const Rational&>(*t);
            if (is_neg_rat(r)) { neg = true; pos = abs_rat_expr(r); }
        } else if (t->is_Mul()) {
            // detect explicit -1 factor
            bool has_neg = false;
            std::vector<ExprPtr> targs = as_ordered_factors(t);
            for (auto& f : targs) if (is_neg_one(f)) { has_neg = true; break; }
            if (has_neg) {
                neg = true;
                std::vector<ExprPtr> others;
                for (auto& f : targs) if (!is_neg_one(f)) others.push_back(f);
                if (others.empty()) pos = Integer::make(1);
                else if (others.size() == 1) pos = others[0];
                else pos = Mul::make(others);
            } else {
                // negative rational coefficient inside Mul: let gen_mul emit "-..."
                std::string s = gen(t, c);
                if (!s.empty() && s[0] == '-') { neg = true; pos = nullptr; }
            }
        }
        std::string s;
        if (pos) s = gen(pos, c);
        else {
            s = gen(t, c);
            if (!s.empty() && s[0] == '-') s = s.substr(1);
        }
        if (i == 0) {
            if (neg) out += "-" + s;
            else out += s;
        } else {
            out += neg ? " - " : " + ";
            out += s;
        }
    }
    return out;
}

std::string gen(const ExprPtr& expr, bool c) {
    if (!expr) throw CodegenError("codegen: null expression");
    switch (expr->kind()) {
        case NodeKind_Symbol:
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
            return gen_atom(expr, c);
        case NodeKind_Add:
            return gen_add(expr, c);
        case NodeKind_Mul:
            return gen_mul(expr, c);
        case NodeKind_Pow:
            return gen_pow(expr->args()[0], expr->args()[1], c);
        case NodeKind_Exp: {
            std::string a = gen(expr->args()[0], c);
            return c ? "exp(" + a + ")" : "math.exp(" + a + ")";
        }
        case NodeKind_Log: {
            std::string a = gen(expr->args()[0], c);
            return c ? "log(" + a + ")" : "math.log(" + a + ")";
        }
        default:
            throw CodegenError("codegen: unsupported node " + printing::sstr(expr));
    }
}

}  // namespace

std::string ccode(const ExprPtr& expr) { return gen(expr, true); }
std::string pycode(const ExprPtr& expr) { return gen(expr, false); }

}  // namespace codegen
}  // namespace symcpp
