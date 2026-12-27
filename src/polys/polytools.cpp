// SymC++ polys/polytools.cpp
// Port of sympy/polys/polytools.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// First slice: sparse multivariate polynomials over ZZ/QQ.  The layout keeps
// upstream names (Poly, PolyOrExpr for the Poly/Expr dual eval result,
// monic/primitive/content/div/exquo/gcd/lcm/resultant/discriminant/...).
#include "symcpp/polys/polytools.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/polys/domains/integerring.hpp"
#include "symcpp/polys/domains/rationalfield.hpp"
#include "symcpp/polys/polyerrors.hpp"

namespace symcpp {
namespace polys {

struct PolyMonomLexGreater {
    bool operator()(const std::vector<int>& a, const std::vector<int>& b) const {
        return std::lexicographical_compare(b.begin(), b.end(), a.begin(), a.end());
    }
};

typedef std::map<std::vector<int>, PythonRational, PolyMonomLexGreater> PolyTermMap;

struct PolyData {
    std::vector<std::string> gens;
    DomainKind domain;
    PolyTermMap terms;
};

struct PolyAccess {
    static Poly make(std::shared_ptr<PolyData> data);
    static const PolyData& data(const Poly& p);
};

namespace {

typedef std::vector<int> Monom;

struct MonomLexGreater {
    bool operator()(const Monom& a, const Monom& b) const {
        return std::lexicographical_compare(b.begin(), b.end(), a.begin(), a.end());
    }
};

typedef PolyTermMap TermMap;

struct GenSortKey {
    int order;
    std::string prefix;
    long long index;
};

bool gen_key_less(const GenSortKey& a, const GenSortKey& b) {
    if (a.order != b.order) return a.order < b.order;
    if (a.prefix != b.prefix) return a.prefix < b.prefix;
    return a.index < b.index;
}

int gens_order_value(const std::string& name) {
    static const char* letters = "abcdefghijklmnopqrstuvwxyz";
    static const int values[26] = {
        301, 302, 303, 304, 305, 306, 307, 308, 309, 310, 311, 312, 313,
        314, 315, 216, 217, 218, 219, 220, 221, 222, 223, 124, 125, 126};
    if (name.size() == 1) {
        for (int i = 0; i < 26; ++i) {
            if (name[0] == letters[i]) return values[i];
        }
    }
    return 1000;
}

GenSortKey make_gen_key(const std::string& name) {
    std::size_t pos = name.size();
    while (pos > 0 && std::isdigit(static_cast<unsigned char>(name[pos - 1]))) {
        --pos;
    }
    GenSortKey key;
    key.prefix = name.substr(0, pos);
    key.order = gens_order_value(key.prefix);
    key.index = 0;
    if (pos < name.size()) {
        long long value = 0;
        for (std::size_t i = pos; i < name.size(); ++i) {
            int digit = name[i] - '0';
            if (value > (LLONG_MAX - digit) / 10) {
                value = LLONG_MAX;
                break;
            }
            value = value * 10 + digit;
        }
        key.index = value;
    }
    return key;
}

std::vector<std::string> sort_gens(const std::set<std::string>& names) {
    std::vector<std::string> gens(names.begin(), names.end());
    std::sort(gens.begin(), gens.end(),
              [](const std::string& a, const std::string& b) {
                  return gen_key_less(make_gen_key(a), make_gen_key(b));
              });
    return gens;
}

std::string gens_bracket(const std::vector<std::string>& gens) {
    std::string out = "[";
    for (std::size_t i = 0; i < gens.size(); ++i) {
        if (i) out += ", ";
        out += gens[i];
    }
    out += "]";
    return out;
}

void check_gens(const std::vector<std::string>& gens) {
    std::set<std::string> seen;
    for (std::size_t i = 0; i < gens.size(); ++i) {
        if (gens[i].empty()) {
            throw GeneratorsError("empty generator name");
        }
        if (!seen.insert(gens[i]).second) {
            throw GeneratorsError("duplicated generators: " + gens_bracket(gens));
        }
    }
}

Monom monom_zero(std::size_t k) { return Monom(k, 0); }

bool monom_is_zero(const Monom& m) {
    for (std::size_t i = 0; i < m.size(); ++i) {
        if (m[i] != 0) return false;
    }
    return true;
}

long long monom_total(const Monom& m) {
    long long total = 0;
    for (std::size_t i = 0; i < m.size(); ++i) total += m[i];
    return total;
}

bool monom_divides(const Monom& a, const Monom& b) {
    // b divides a componentwise
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] < b[i]) return false;
    }
    return true;
}

Monom monom_add(const Monom& a, const Monom& b) {
    Monom r(a.size(), 0);
    for (std::size_t i = 0; i < a.size(); ++i) r[i] = a[i] + b[i];
    return r;
}

Monom monom_sub(const Monom& a, const Monom& b) {
    Monom r(a.size(), 0);
    for (std::size_t i = 0; i < a.size(); ++i) r[i] = a[i] - b[i];
    return r;
}

void add_term(TermMap& m, const Monom& monom, const PythonRational& coeff) {
    if (coeff.is_zero()) return;
    TermMap::iterator it = m.find(monom);
    if (it == m.end()) {
        m.emplace(monom, coeff);
        return;
    }
    PythonRational next = it->second + coeff;
    if (next.is_zero()) {
        m.erase(it);
    } else {
        it->second = next;
    }
}

void scale_terms(TermMap& m, const PythonRational& factor) {
    if (factor.is_zero()) {
        m.clear();
        return;
    }
    for (TermMap::iterator it = m.begin(); it != m.end(); ++it) {
        it->second *= factor;
    }
}

TermMap mul_terms(const TermMap& a, const TermMap& b, std::size_t k) {
    TermMap out;
    for (TermMap::const_iterator ia = a.begin(); ia != a.end(); ++ia) {
        for (TermMap::const_iterator ib = b.begin(); ib != b.end(); ++ib) {
            Monom mm = monom_add(ia->first, ib->first);
            PythonRational cc = ia->second * ib->second;
            add_term(out, mm, cc);
        }
    }
    (void)k;
    return out;
}

TermMap pow_terms(const TermMap& base, long long exponent, std::size_t k) {
    if (exponent < 0) {
        throw DomainError("Poly.pow: negative exponent is not supported");
    }
    if (exponent > 10000) {
        throw OperationNotSupported(
            "Poly.pow: exponent is too large in this slice");
    }
    TermMap result;
    TermMap cur = base;
    add_term(result, monom_zero(k), PythonRational(1, 1));
    long long n = exponent;
    while (n > 0) {
        if (n & 1LL) result = mul_terms(result, cur, k);
        n >>= 1;
        if (n > 0) cur = mul_terms(cur, cur, k);
    }
    return result;
}

PythonRational expr_rational(const ExprPtr& e) {
    if (!e) {
        throw CoercionFailed("expected `Rational` object, got None");
    }
    if (e->is_Integer() || e->is_Rational()) {
        return QQ.from_sympy(e);
    }
    throw CoercionFailed("expected `Rational` object, got " +
                         printing::sstr(e));
}

ExprPtr rational_expr(const PythonRational& c) {
    if (c.denominator() == 1) {
        return Integer::make(c.numerator());
    }
    return Rational::make(c.numerator(), c.denominator());
}

void collect_symbols(const ExprPtr& e, std::set<std::string>& out) {
    if (!e) return;
    if (e->is_Symbol()) {
        const Symbol* s = static_cast<const Symbol*>(e.get());
        out.insert(s->name());
        return;
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) collect_symbols(args[i], out);
}

bool expr_has_gen(const ExprPtr& e, const std::vector<std::string>& gens) {
    if (!e) return false;
    if (e->is_Symbol()) {
        const std::string& name = static_cast<const Symbol*>(e.get())->name();
        return std::find(gens.begin(), gens.end(), name) != gens.end();
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (expr_has_gen(args[i], gens)) return true;
    }
    return false;
}

std::size_t gen_index(const std::vector<std::string>& gens,
                      const std::string& name) {
    for (std::size_t i = 0; i < gens.size(); ++i) {
        if (gens[i] == name) return i;
    }
    throw PolynomialError("a valid generator expected, got " + name);
}

TermMap parse_expr_raw(const ExprPtr& e, const std::vector<std::string>& gens,
                       int depth) {
    if (!e) {
        throw CoercionFailed("expected Expr, got None");
    }
    if (depth > 512) {
        throw PolynomialError(
            "expression is nested too deeply for this polynomial slice");
    }
    std::size_t k = gens.size();
    TermMap out;
    if (e->is_Integer() || e->is_Rational()) {
        add_term(out, monom_zero(k), expr_rational(e));
        return out;
    }
    if (e->is_Symbol()) {
        const std::string& name = static_cast<const Symbol*>(e.get())->name();
        std::size_t idx = 0;
        bool found = false;
        for (; idx < gens.size(); ++idx) {
            if (gens[idx] == name) {
                found = true;
                break;
            }
        }
        if (!found) {
            throw PolynomialError(
                "non-generator symbol `" + name +
                "` is not supported as a coefficient in this slice");
        }
        Monom m = monom_zero(k);
        m[idx] = 1;
        add_term(out, m, PythonRational(1, 1));
        return out;
    }
    if (e->is_Add()) {
        const std::vector<ExprPtr>& args = e->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            TermMap part = parse_expr_raw(args[i], gens, depth + 1);
            for (TermMap::const_iterator it = part.begin(); it != part.end();
                 ++it) {
                add_term(out, it->first, it->second);
            }
        }
        return out;
    }
    if (e->is_Mul()) {
        add_term(out, monom_zero(k), PythonRational(1, 1));
        const std::vector<ExprPtr>& args = e->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            TermMap part = parse_expr_raw(args[i], gens, depth + 1);
            out = mul_terms(out, part, k);
        }
        return out;
    }
    if (e->is_Pow()) {
        const std::vector<ExprPtr>& args = e->args();
        const ExprPtr& base = args[0];
        const ExprPtr& exp = args[1];
        long long exponent = 0;
        bool int_exp = false;
        if (exp && (exp->is_Integer() || exp->is_Rational())) {
            PythonRational er = expr_rational(exp);
            if (er.denominator() == 1 && er.numerator() >= 0) {
                exponent = er.numerator();
                int_exp = true;
            }
        }
        if (!int_exp) {
            if (expr_has_gen(e, gens)) {
                throw PolynomialError(
                    printing::sstr(e) +
                    " contains an element of the set of generators.");
            }
            throw CoercionFailed("expected `Rational` object, got " +
                                 printing::sstr(e));
        }
        TermMap base_terms = parse_expr_raw(base, gens, depth + 1);
        return pow_terms(base_terms, exponent, k);
    }
    if (expr_has_gen(e, gens)) {
        throw PolynomialError(printing::sstr(e) +
                              " contains an element of the set of generators.");
    }
    throw CoercionFailed("expected `Rational` object, got " +
                         printing::sstr(e));
}

bool all_integer_coeffs(const TermMap& terms) {
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        if (it->second.denominator() != 1) return false;
    }
    return true;
}

void check_integer_domain(const TermMap& terms) {
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        if (it->second.denominator() != 1) {
            throw CoercionFailed("expected an integer, got " +
                                 it->second.str());
        }
    }
}

DomainKind resolve_domain(const std::string& spec, const TermMap& terms) {
    if (spec.empty()) {
        return all_integer_coeffs(terms) ? DomainKind::IntegerRing
                                         : DomainKind::RationalField;
    }
    if (spec == "ZZ" || spec == "Z") {
        check_integer_domain(terms);
        return DomainKind::IntegerRing;
    }
    if (spec == "QQ" || spec == "Q") {
        return DomainKind::RationalField;
    }
    throw OptionError("expected a valid domain specification, got " + spec);
}

const char* domain_rep_name(DomainKind dom) {
    return dom == DomainKind::IntegerRing ? "ZZ" : "QQ";
}

PolyData make_data(const std::vector<std::string>& gens, DomainKind dom,
                   const TermMap& terms) {
    PolyData d;
    d.gens = gens;
    d.domain = dom;
    d.terms = terms;
    for (TermMap::iterator it = d.terms.begin(); it != d.terms.end();) {
        if (it->second.is_zero()) {
            it = d.terms.erase(it);
        } else {
            ++it;
        }
    }
    return d;
}

ExprPtr terms_to_expr(const std::vector<std::string>& gens,
                      const TermMap& terms) {
    std::vector<ExprPtr> sum;
    sum.reserve(terms.size());
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        const Monom& monom = it->first;
        ExprPtr coeff = rational_expr(it->second);
        bool has_power = false;
        for (std::size_t i = 0; i < monom.size(); ++i) {
            if (monom[i] != 0) has_power = true;
        }
        if (!has_power) {
            sum.push_back(coeff);
            continue;
        }
        std::vector<ExprPtr> factors;
        factors.push_back(coeff);
        for (std::size_t i = 0; i < monom.size(); ++i) {
            if (monom[i] == 0) continue;
            ExprPtr sym = Symbol::make(gens[i]);
            if (monom[i] == 1) {
                factors.push_back(sym);
            } else {
                factors.push_back(
                    pow(sym, Integer::make(static_cast<long long>(monom[i]))));
            }
        }
        sum.push_back(Mul::make(factors));
    }
    if (sum.empty()) return zero();
    return Add::make(sum);
}

// Widen monomial vectors from old_gens into new_gens (which must contain all
// old generators).
TermMap embed_terms(const TermMap& terms, const std::vector<std::string>& old_gens,
                    const std::vector<std::string>& new_gens) {
    std::vector<std::size_t> old_to_new(old_gens.size(), 0);
    for (std::size_t i = 0; i < old_gens.size(); ++i) {
        bool found = false;
        for (std::size_t j = 0; j < new_gens.size(); ++j) {
            if (old_gens[i] == new_gens[j]) {
                old_to_new[i] = j;
                found = true;
                break;
            }
        }
        if (!found) {
            throw GeneratorsError("unable to drop generators");
        }
    }
    TermMap out;
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        Monom m(new_gens.size(), 0);
        for (std::size_t i = 0; i < old_gens.size(); ++i) {
            m[old_to_new[i]] = it->first[i];
        }
        add_term(out, m, it->second);
    }
    return out;
}

std::vector<std::string> unify_gens(const std::vector<std::string>& f_in,
                                    const std::vector<std::string>& g_in) {
    if (f_in == g_in) return f_in;
    std::vector<std::string> f = f_in;
    std::vector<std::string> g = g_in;
    std::vector<std::string> common;
    for (std::size_t i = 0; i < f.size(); ++i) {
        if (std::find(g.begin(), g.end(), f[i]) != g.end()) {
            common.push_back(f[i]);
        }
    }
    std::size_t k = 0;
    for (std::size_t i = 0; i < g.size(); ++i) {
        if (std::find(common.begin(), common.end(), g[i]) != common.end()) {
            g[i] = common[k];
            ++k;
        }
    }
    std::vector<std::string> gens;
    for (std::size_t c = 0; c < common.size(); ++c) {
        const std::string& s = common[c];
        std::vector<std::string>::iterator itf =
            std::find(f.begin(), f.end(), s);
        std::size_t i = static_cast<std::size_t>(itf - f.begin());
        gens.insert(gens.end(), f.begin(), f.begin() + i);
        f.erase(f.begin(), f.begin() + i + 1);
        std::vector<std::string>::iterator itg =
            std::find(g.begin(), g.end(), s);
        std::size_t j = static_cast<std::size_t>(itg - g.begin());
        gens.insert(gens.end(), g.begin(), g.begin() + j);
        g.erase(g.begin(), g.begin() + j + 1);
        gens.push_back(s);
    }
    gens.insert(gens.end(), f.begin(), f.end());
    gens.insert(gens.end(), g.begin(), g.end());
    return gens;
}

struct UnifiedPoly {
    std::vector<std::string> gens;
    DomainKind domain;
    TermMap f;
    TermMap g;
};

UnifiedPoly unify_polys(const PolyData& a, const PolyData& b) {
    UnifiedPoly u;
    u.gens = unify_gens(a.gens, b.gens);
    u.domain = (a.domain == DomainKind::RationalField ||
                b.domain == DomainKind::RationalField)
                   ? DomainKind::RationalField
                   : DomainKind::IntegerRing;
    u.f = embed_terms(a.terms, a.gens, u.gens);
    u.g = embed_terms(b.terms, b.gens, u.gens);
    return u;
}

std::pair<TermMap, TermMap> divmod_terms(const TermMap& f, const TermMap& g,
                                         bool field_mode) {
    if (g.empty()) {
        throw DomainError("polynomial division");
    }
    TermMap q;
    TermMap p = f;
    TermMap r;
    const Monom mg = g.begin()->first;
    const PythonRational cg = g.begin()->second;
    while (!p.empty()) {
        TermMap::iterator pit = p.begin();
        const Monom mp = pit->first;
        const PythonRational cp = pit->second;
        bool proceed = monom_divides(mp, mg);
        PythonRational cq;
        if (proceed) {
            if (field_mode) {
                cq = cp / cg;
            } else {
                if (cp.denominator() != 1 || cg.denominator() != 1 ||
                    cg.numerator() == 0 ||
                    (cp.numerator() % cg.numerator()) != 0) {
                    proceed = false;
                } else {
                    cq = PythonRational(cp.numerator() / cg.numerator(), 1);
                }
            }
        }
        if (!proceed) {
            add_term(r, mp, cp);
            p.erase(pit);
            continue;
        }
        Monom qm = monom_sub(mp, mg);
        add_term(q, qm, cq);
        PythonRational neg_cq = -cq;
        for (TermMap::const_iterator git = g.begin(); git != g.end(); ++git) {
            Monom pm = monom_add(qm, git->first);
            PythonRational cc = neg_cq * git->second;
            add_term(p, pm, cc);
        }
    }
    return std::make_pair(q, r);
}

PythonRational content_value(const PolyData& d) {
    if (d.terms.empty()) return PythonRational(0, 1);
    if (d.domain == DomainKind::IntegerRing) {
        long long g = 0;
        for (TermMap::const_iterator it = d.terms.begin();
             it != d.terms.end(); ++it) {
            g = ZZ.gcd(g, it->second.numerator());
        }
        return PythonRational(g, 1);
    }
    long long gn = 0;
    long long ld = 1;
    for (TermMap::const_iterator it = d.terms.begin();
         it != d.terms.end(); ++it) {
        gn = ZZ.gcd(gn, it->second.numerator());
        ld = ZZ.lcm(ld, it->second.denominator());
    }
    return PythonRational(gn, ld);
}

TermMap divided_terms(const TermMap& terms, const PythonRational& c) {
    TermMap out;
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        add_term(out, it->first, it->second / c);
    }
    return out;
}

TermMap negated_terms(const TermMap& terms) {
    TermMap out;
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        out.emplace(it->first, -it->second);
    }
    return out;
}

TermMap absolute_terms(const TermMap& terms) {
    TermMap out;
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        out.emplace(it->first, it->second.abs());
    }
    return out;
}

// Field content/monic normalization shared by univariate helpers.
TermMap monic_qq_terms(const TermMap& f) {
    if (f.empty()) return f;
    PythonRational lc = f.begin()->second;
    return divided_terms(f, lc);
}

TermMap gcd_qq_terms(TermMap a, TermMap b) {
    while (!b.empty()) {
        TermMap r = divmod_terms(a, b, true).second;
        a.swap(b);
        b.swap(r);
    }
    return monic_qq_terms(a);
}

// Convert a monic QQ polynomial into a primitive ZZ polynomial with positive
// leading coefficient.
TermMap qq_to_zz_primitive(const TermMap& f) {
    if (f.empty()) return f;
    long long l = 1;
    for (TermMap::const_iterator it = f.begin(); it != f.end(); ++it) {
        l = ZZ.lcm(l, it->second.denominator());
    }
    TermMap scaled;
    long long g = 0;
    for (TermMap::const_iterator it = f.begin(); it != f.end(); ++it) {
        PythonRational c = it->second * PythonRational(l, 1);
        add_term(scaled, it->first, c);
        g = ZZ.gcd(g, c.numerator());
    }
    TermMap out;
    for (TermMap::const_iterator it = scaled.begin(); it != scaled.end();
         ++it) {
        PythonRational c(it->second.numerator() / g, 1);
        add_term(out, it->first, c);
    }
    if (!out.empty() && out.begin()->second.numerator() < 0) {
        out = negated_terms(out);
    }
    return out;
}

PythonRational zz_content_terms(const TermMap& terms) {
    if (terms.empty()) return PythonRational(0, 1);
    long long g = 0;
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        g = ZZ.gcd(g, it->second.numerator());
    }
    return PythonRational(g, 1);
}

TermMap primitive_zz_terms(const TermMap& terms, PythonRational* content) {
    if (terms.empty()) {
        if (content) *content = PythonRational(0, 1);
        return terms;
    }
    PythonRational c = zz_content_terms(terms);
    if (content) *content = c;
    if (c == 1) return terms;
    return divided_terms(terms, c);
}

TermMap gcd_zz_univariate_terms(const TermMap& f, const TermMap& g) {
    if (f.empty()) return g;
    if (g.empty()) return f;
    PythonRational cf = PythonRational(0, 1);
    PythonRational cg = PythonRational(0, 1);
    TermMap pf = primitive_zz_terms(f, &cf);
    TermMap pg = primitive_zz_terms(g, &cg);
    TermMap hq = gcd_qq_terms(pf, pg);
    TermMap hz = qq_to_zz_primitive(hq);
    long long c = ZZ.gcd(cf.numerator(), cg.numerator());
    scale_terms(hz, PythonRational(c, 1));
    return hz;
}

struct DensePoly {
    std::vector<PythonRational> c;  // descending coefficients
};

DensePoly dense_desc(const TermMap& f) {
    DensePoly out;
    if (f.empty()) return out;
    int deg = f.begin()->first[0];
    out.c.assign(static_cast<std::size_t>(deg + 1), PythonRational(0, 1));
    for (TermMap::const_iterator it = f.begin(); it != f.end(); ++it) {
        out.c[static_cast<std::size_t>(deg - it->first[0])] = it->second;
    }
    return out;
}

PythonRational resultant_univariate(const TermMap& f_terms,
                                    const TermMap& g_terms) {
    if (f_terms.empty() || g_terms.empty()) return PythonRational(0, 1);
    DensePoly f = dense_desc(f_terms);
    DensePoly g = dense_desc(g_terms);
    int m = static_cast<int>(f.c.size()) - 1;
    int n = static_cast<int>(g.c.size()) - 1;
    int size = m + n;
    if (size == 0) return PythonRational(1, 1);
    std::vector<std::vector<PythonRational> > mat(
        static_cast<std::size_t>(size),
        std::vector<PythonRational>(static_cast<std::size_t>(size),
                                    PythonRational(0, 1)));
    for (int r = 0; r < n; ++r) {
        for (int j = 0; j <= m; ++j) {
            mat[static_cast<std::size_t>(r)][static_cast<std::size_t>(r + j)] =
                f.c[static_cast<std::size_t>(j)];
        }
    }
    for (int r = 0; r < m; ++r) {
        for (int j = 0; j <= n; ++j) {
            mat[static_cast<std::size_t>(n + r)]
               [static_cast<std::size_t>(r + j)] =
                g.c[static_cast<std::size_t>(j)];
        }
    }
    PythonRational det(1, 1);
    for (int col = 0; col < size; ++col) {
        int pivot = -1;
        for (int r = col; r < size; ++r) {
            if (!mat[static_cast<std::size_t>(r)]
                    [static_cast<std::size_t>(col)].is_zero()) {
                pivot = r;
                break;
            }
        }
        if (pivot < 0) return PythonRational(0, 1);
        if (pivot != col) {
            std::swap(mat[static_cast<std::size_t>(pivot)],
                      mat[static_cast<std::size_t>(col)]);
            det = -det;
        }
        PythonRational pv =
            mat[static_cast<std::size_t>(col)][static_cast<std::size_t>(col)];
        det *= pv;
        for (int r = col + 1; r < size; ++r) {
            PythonRational cell =
                mat[static_cast<std::size_t>(r)][static_cast<std::size_t>(col)];
            if (cell.is_zero()) continue;
            PythonRational factor = cell / pv;
            for (int j = col; j < size; ++j) {
                PythonRational& dst =
                    mat[static_cast<std::size_t>(r)]
                       [static_cast<std::size_t>(j)];
                PythonRational src =
                    mat[static_cast<std::size_t>(col)]
                       [static_cast<std::size_t>(j)];
                dst = dst - factor * src;
            }
        }
    }
    return det;
}

Poly make_poly(const std::vector<std::string>& gens, DomainKind dom,
               const TermMap& terms) {
    return PolyAccess::make(std::make_shared<PolyData>(
        make_data(gens, dom, terms)));
}


// Recursive dense-style (but sparse per level) multivariate division that
// mirrors SymPy dmp_rr_div/dmp_ff_div: the leading coefficient in the current
// main variable must divide as a polynomial in the remaining variables.
struct RecPoly {
    PythonRational c;
    std::map<int, RecPoly, std::greater<int> > coeffs;

    RecPoly() : c(0, 1) {}
};

bool rec_zero(const RecPoly& p, int level) {
    if (level == 0) return p.c.is_zero();
    return p.coeffs.empty();
}

void rec_combine(RecPoly& a, const RecPoly& b, int level, int sign) {
    if (level == 0) {
        a.c = sign > 0 ? a.c + b.c : a.c - b.c;
        return;
    }
    for (std::map<int, RecPoly, std::greater<int> >::const_iterator it =
             b.coeffs.begin();
         it != b.coeffs.end(); ++it) {
        std::map<int, RecPoly, std::greater<int> >::iterator pos =
            a.coeffs.find(it->first);
        RecPoly cur;
        if (pos != a.coeffs.end()) cur = pos->second;
        rec_combine(cur, it->second, level - 1, sign);
        if (rec_zero(cur, level - 1)) {
            if (pos != a.coeffs.end()) a.coeffs.erase(pos);
        } else {
            a.coeffs[it->first] = cur;
        }
    }
}

void rec_add_term(RecPoly& p, const RecPoly& c, int exp, int level) {
    if (level == 0) {
        p.c = p.c + c.c;
        return;
    }
    if (rec_zero(c, level - 1)) return;
    std::map<int, RecPoly, std::greater<int> >::iterator pos =
        p.coeffs.find(exp);
    RecPoly cur;
    if (pos != p.coeffs.end()) cur = pos->second;
    rec_combine(cur, c, level - 1, 1);
    if (rec_zero(cur, level - 1)) {
        if (pos != p.coeffs.end()) p.coeffs.erase(pos);
    } else {
        p.coeffs[exp] = cur;
    }
}

RecPoly rec_mul(const RecPoly& a, const RecPoly& b, int level) {
    RecPoly out;
    if (level == 0) {
        out.c = a.c * b.c;
        return out;
    }
    for (std::map<int, RecPoly, std::greater<int> >::const_iterator ia =
             a.coeffs.begin();
         ia != a.coeffs.end(); ++ia) {
        if (rec_zero(ia->second, level - 1)) continue;
        for (std::map<int, RecPoly, std::greater<int> >::const_iterator ib =
                 b.coeffs.begin();
             ib != b.coeffs.end(); ++ib) {
            if (rec_zero(ib->second, level - 1)) continue;
            RecPoly prod = rec_mul(ia->second, ib->second, level - 1);
            rec_add_term(out, prod, ia->first + ib->first, level);
        }
    }
    return out;
}

RecPoly rec_shift_mul_term(const RecPoly& g, const RecPoly& c, int j,
                           int level) {
    RecPoly out;
    if (level == 0) {
        out.c = g.c * c.c;
        return out;
    }
    for (std::map<int, RecPoly, std::greater<int> >::const_iterator it =
             g.coeffs.begin();
         it != g.coeffs.end(); ++it) {
        RecPoly prod = rec_mul(it->second, c, level - 1);
        rec_add_term(out, prod, it->first + j, level);
    }
    return out;
}

int rec_degree(const RecPoly& p, int level) {
    if (level == 0) return p.c.is_zero() ? -1 : 0;
    if (p.coeffs.empty()) return -1;
    return p.coeffs.begin()->first;
}

RecPoly rec_lead_coeff(const RecPoly& p, int level) {
    (void)level;
    return p.coeffs.begin()->second;
}

std::pair<RecPoly, RecPoly> rec_divmod(const RecPoly& f, const RecPoly& g,
                                       int level, bool field_mode) {
    if (level == 0) {
        RecPoly q, r;
        if (g.c.is_zero()) throw DomainError("polynomial division");
        if (f.c.is_zero()) return std::make_pair(q, r);
        if (field_mode) {
            q.c = f.c / g.c;
            return std::make_pair(q, r);
        }
        if (f.c.denominator() == 1 && g.c.denominator() == 1 &&
            g.c.numerator() != 0 &&
            (f.c.numerator() % g.c.numerator()) == 0) {
            q.c = PythonRational(f.c.numerator() / g.c.numerator(), 1);
        } else {
            r = f;
        }
        return std::make_pair(q, r);
    }
    if (rec_zero(g, level)) throw DomainError("polynomial division");
    int df = rec_degree(f, level);
    int dg = rec_degree(g, level);
    RecPoly q;
    RecPoly r = f;
    if (df < dg) return std::make_pair(q, r);
    const RecPoly lcg = rec_lead_coeff(g, level);
    int dr = df;
    while (true) {
        const RecPoly lcr = rec_lead_coeff(r, level);
        std::pair<RecPoly, RecPoly> sub =
            rec_divmod(lcr, lcg, level - 1, field_mode);
        if (!rec_zero(sub.second, level - 1)) break;
        int j = dr - dg;
        rec_add_term(q, sub.first, j, level);
        RecPoly h = rec_shift_mul_term(g, sub.first, j, level);
        rec_combine(r, h, level, -1);
        int old_dr = dr;
        dr = rec_degree(r, level);
        if (dr < dg) break;
        if (!(dr < old_dr)) {
            throw DomainError("polynomial division failed");
        }
    }
    return std::make_pair(q, r);
}

RecPoly build_rec(const TermMap& terms, std::size_t var, std::size_t nvars) {
    RecPoly p;
    if (var == nvars) {
        if (!terms.empty()) p.c = terms.begin()->second;
        return p;
    }
    if (var + 1 == nvars) {
        for (TermMap::const_iterator it = terms.begin(); it != terms.end();
             ++it) {
            RecPoly leaf;
            leaf.c = it->second;
            p.coeffs[it->first[0]] = leaf;
        }
        return p;
    }
    std::map<int, TermMap> groups;
    for (TermMap::const_iterator it = terms.begin(); it != terms.end(); ++it) {
        Monom suffix(it->first.begin() + 1, it->first.end());
        groups[it->first[0]][suffix] = it->second;
    }
    for (std::map<int, TermMap>::const_iterator it = groups.begin();
         it != groups.end(); ++it) {
        p.coeffs[it->first] = build_rec(it->second, var + 1, nvars);
    }
    return p;
}

void flatten_rec(const RecPoly& p, std::size_t var, std::size_t nvars,
                 Monom& cur, TermMap& out) {
    if (var == nvars) {
        if (!p.c.is_zero()) out[cur] = p.c;
        return;
    }
    for (std::map<int, RecPoly, std::greater<int> >::const_iterator it =
             p.coeffs.begin();
         it != p.coeffs.end(); ++it) {
        cur[var] = it->first;
        flatten_rec(it->second, var + 1, nvars, cur, out);
    }
}

std::pair<TermMap, TermMap> divmod_sympy_terms(const TermMap& f,
                                               const TermMap& g,
                                               std::size_t nvars,
                                               bool field_mode) {
    if (g.empty()) throw DomainError("polynomial division");
    RecPoly rf = build_rec(f, 0, nvars);
    RecPoly rg = build_rec(g, 0, nvars);
    std::pair<RecPoly, RecPoly> qr = rec_divmod(rf, rg, static_cast<int>(nvars),
                                                field_mode);
    TermMap q, r;
    Monom cur(nvars, 0);
    flatten_rec(qr.first, 0, nvars, cur, q);
    std::fill(cur.begin(), cur.end(), 0);
    flatten_rec(qr.second, 0, nvars, cur, r);
    return std::make_pair(q, r);
}

}  // namespace

Poly PolyAccess::make(std::shared_ptr<PolyData> data) {
    return Poly(std::move(data));
}

const PolyData& PolyAccess::data(const Poly& p) { return *p.data_; }

Poly::Poly(std::shared_ptr<PolyData> data) : data_(std::move(data)) {}

Poly Poly::from_expr(const ExprPtr& expr,
                     const std::vector<std::string>& gens_in,
                     const std::string& domain_spec) {
    if (!expr) {
        throw CoercionFailed("expected Expr, got None");
    }
    check_gens(gens_in);
    std::vector<std::string> gens = gens_in;
    if (gens.empty()) {
        std::set<std::string> names;
        collect_symbols(expr, names);
        if (names.empty()) {
            throw GeneratorsNeeded("Cannot initialize from 'dict' without generators");
        }
        gens = sort_gens(names);
    }
    if (gens.empty()) {
        throw GeneratorsNeeded("Cannot initialize from 'dict' without generators");
    }
    TermMap raw = parse_expr_raw(expr, gens, 0);
    DomainKind dom = resolve_domain(domain_spec, raw);
    return make_poly(gens, dom, raw);
}

Poly Poly::from_dict(const std::vector<std::string>& gens,
                     const std::map<std::vector<int>, PythonRational>& rep,
                     const std::string& domain_spec) {
    check_gens(gens);
    if (gens.empty()) {
        throw GeneratorsNeeded("Cannot initialize from 'dict' without generators");
    }
    TermMap terms;
    for (std::map<std::vector<int>, PythonRational>::const_iterator it =
             rep.begin();
         it != rep.end(); ++it) {
        if (it->first.size() != gens.size()) {
            throw PolynomialError(
                "monomial exponent vector has the wrong length");
        }
        for (std::size_t i = 0; i < it->first.size(); ++i) {
            if (it->first[i] < 0) {
                throw PolynomialError("monomial exponents must be non-negative");
            }
        }
        add_term(terms, it->first, it->second);
    }
    DomainKind dom = resolve_domain(domain_spec, terms);
    return make_poly(gens, dom, terms);
}

Poly Poly::zero(const std::vector<std::string>& gens,
                const std::string& domain) {
    return from_dict(gens, std::map<std::vector<int>, PythonRational>(),
                     domain);
}

Poly Poly::one(const std::vector<std::string>& gens,
               const std::string& domain) {
    check_gens(gens);
    if (gens.empty()) {
        throw GeneratorsNeeded("Cannot initialize from 'dict' without generators");
    }
    std::map<std::vector<int>, PythonRational> rep;
    rep[monom_zero(gens.size())] = PythonRational(1, 1);
    return from_dict(gens, rep, domain);
}

const std::vector<std::string>& Poly::gens() const { return data_->gens; }

const Domain* Poly::domain() const {
    return data_->domain == DomainKind::IntegerRing
               ? static_cast<const Domain*>(&ZZ)
               : static_cast<const Domain*>(&QQ);
}

std::string Poly::domain_name() const {
    return domain_rep_name(data_->domain);
}

ExprPtr Poly::as_expr() const { return terms_to_expr(data_->gens, data_->terms); }

std::string Poly::str() const {
    // Mirror StrPrinter._print_Poly: coefficients are printed in front of the
    // monomial (e.g. 1/2*x) and monomials use the Poly generator order.
    std::string body;
    bool first = true;
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        std::string monom;
        for (std::size_t i = 0; i < data_->gens.size(); ++i) {
            int e = it->first[i];
            if (e > 0) {
                if (!monom.empty()) monom += "*";
                monom += data_->gens[i];
                if (e > 1) monom += "**" + std::to_string(e);
            }
        }
        const PythonRational& c = it->second;
        std::string term;
        bool neg = false;
        if (!monom.empty() && c.numerator() == 1 && c.denominator() == 1) {
            term = monom;
        } else if (!monom.empty() && c.numerator() == -1 &&
                   c.denominator() == 1) {
            neg = true;
            term = monom;
        } else {
            std::string cs = c.str();
            if (!cs.empty() && cs[0] == '-') {
                neg = true;
                cs = cs.substr(1);
            }
            term = monom.empty() ? cs : cs + "*" + monom;
        }
        if (first) {
            if (neg) body += "-";
            body += term;
            first = false;
        } else {
            body += neg ? " - " : " + ";
            body += term;
        }
    }
    if (data_->terms.empty()) body = "0";
    std::string out = "Poly(" + body + ", ";
    for (std::size_t i = 0; i < data_->gens.size(); ++i) {
        if (i) out += ", ";
        out += data_->gens[i];
    }
    out += ", domain='";
    out += domain_name();
    out += "')";
    return out;
}

std::size_t Poly::hash() const {
    std::size_t h = static_cast<std::size_t>(data_->domain);
    for (std::size_t i = 0; i < data_->gens.size(); ++i) {
        for (std::size_t j = 0; j < data_->gens[i].size(); ++j) {
            h = hash_combine(h, static_cast<unsigned char>(data_->gens[i][j]));
        }
        h = hash_combine(h, 0x9e3779b9U);
    }
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        for (std::size_t i = 0; i < it->first.size(); ++i) {
            h = hash_combine(h, static_cast<std::size_t>(it->first[i]));
        }
        h = hash_combine(h, hash_combine(
                               static_cast<std::size_t>(it->second.numerator()),
                               static_cast<std::size_t>(it->second.denominator())));
    }
    return h;
}

std::vector<std::pair<std::vector<int>, ExprPtr> > Poly::terms() const {
    std::vector<std::pair<std::vector<int>, ExprPtr> > out;
    if (data_->terms.empty()) {
        out.push_back(std::make_pair(monom_zero(data_->gens.size()),
                                     symcpp::zero()));
        return out;
    }
    out.reserve(data_->terms.size());
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        out.push_back(std::make_pair(it->first, rational_expr(it->second)));
    }
    return out;
}

std::vector<ExprPtr> Poly::coeffs() const {
    std::vector<ExprPtr> out;
    if (data_->terms.empty()) {
        out.push_back(symcpp::zero());
        return out;
    }
    out.reserve(data_->terms.size());
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        out.push_back(rational_expr(it->second));
    }
    return out;
}

std::vector<std::vector<int> > Poly::monoms() const {
    std::vector<std::vector<int> > out;
    if (data_->terms.empty()) {
        out.push_back(monom_zero(data_->gens.size()));
        return out;
    }
    out.reserve(data_->terms.size());
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        out.push_back(it->first);
    }
    return out;
}

std::map<std::vector<int>, PythonRational> Poly::as_dict() const {
    std::map<std::vector<int>, PythonRational> out;
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        out.insert(std::make_pair(it->first, it->second));
    }
    return out;
}

std::vector<ExprPtr> Poly::all_coeffs() const {
    if (data_->gens.size() != 1) {
        throw MultivariatePolynomialError("'list' representation not supported");
    }
    long long d = degree(0);
    if (d < 0) {
        return std::vector<ExprPtr>(1, symcpp::zero());
    }
    std::vector<ExprPtr> out;
    out.reserve(static_cast<std::size_t>(d + 1));
    for (long long i = d; i >= 0; --i) {
        Monom m(1, static_cast<int>(i));
        TermMap::const_iterator it = data_->terms.find(m);
        out.push_back(it == data_->terms.end() ? symcpp::zero()
                                               : rational_expr(it->second));
    }
    return out;
}

std::vector<std::vector<int> > Poly::all_monoms() const {
    if (data_->gens.size() != 1) {
        throw MultivariatePolynomialError("'list' representation not supported");
    }
    std::vector<std::vector<int> > out;
    long long d = degree(0);
    if (d < 0) {
        out.push_back(Monom(1, 0));
        return out;
    }
    for (long long i = d; i >= 0; --i) out.push_back(Monom(1, static_cast<int>(i)));
    return out;
}

std::vector<std::pair<std::vector<int>, ExprPtr> > Poly::all_terms() const {
    if (data_->gens.size() != 1) {
        throw MultivariatePolynomialError("'list' representation not supported");
    }
    std::vector<std::pair<std::vector<int>, ExprPtr> > out;
    long long d = degree(0);
    if (d < 0) {
        out.push_back(std::make_pair(Monom(1, 0), symcpp::zero()));
        return out;
    }
    for (long long i = d; i >= 0; --i) {
        Monom m(1, static_cast<int>(i));
        TermMap::const_iterator it = data_->terms.find(m);
        out.push_back(std::make_pair(
            m, it == data_->terms.end() ? symcpp::zero() : rational_expr(it->second)));
    }
    return out;
}

std::size_t Poly::length() const { return data_->terms.size(); }

long long Poly::degree(int gen) const {
    if (gen < 0 || static_cast<std::size_t>(gen) >= data_->gens.size()) {
        throw PolynomialError("a valid generator expected, got " +
                              std::to_string(gen));
    }
    if (data_->terms.empty()) return -1;
    long long best = 0;
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        if (it->first[static_cast<std::size_t>(gen)] > best) {
            best = it->first[static_cast<std::size_t>(gen)];
        }
    }
    return best;
}

long long Poly::degree(const std::string& gen) const {
    return degree(static_cast<int>(gen_index(data_->gens, gen)));
}

std::vector<long long> Poly::degree_list() const {
    std::vector<long long> out(data_->gens.size(), -1);
    if (data_->terms.empty()) return out;
    for (std::size_t j = 0; j < data_->gens.size(); ++j) {
        long long best = 0;
        for (TermMap::const_iterator it = data_->terms.begin();
             it != data_->terms.end(); ++it) {
            if (it->first[j] > best) best = it->first[j];
        }
        out[j] = best;
    }
    return out;
}

long long Poly::total_degree() const {
    if (data_->terms.empty()) return 0;
    long long best = 0;
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        long long t = monom_total(it->first);
        if (t > best) best = t;
    }
    return best;
}

ExprPtr Poly::LC() const {
    if (data_->terms.empty()) return symcpp::zero();
    return rational_expr(data_->terms.begin()->second);
}

ExprPtr Poly::TC() const {
    Monom zero_m = monom_zero(data_->gens.size());
    TermMap::const_iterator it = data_->terms.find(zero_m);
    if (it == data_->terms.end()) return symcpp::zero();
    return rational_expr(it->second);
}

std::vector<int> Poly::LM() const {
    if (data_->terms.empty()) return monom_zero(data_->gens.size());
    return data_->terms.begin()->first;
}

std::pair<std::vector<int>, ExprPtr> Poly::LT() const {
    if (data_->terms.empty()) {
        return std::make_pair(monom_zero(data_->gens.size()), symcpp::zero());
    }
    return std::make_pair(data_->terms.begin()->first,
                          rational_expr(data_->terms.begin()->second));
}

ExprPtr Poly::coeff_monomial(const std::vector<int>& monom) const {
    if (monom.size() != data_->gens.size()) {
        throw PolynomialError("monomial exponent vector has the wrong length");
    }
    for (std::size_t i = 0; i < monom.size(); ++i) {
        if (monom[i] < 0) {
            throw PolynomialError("monomial exponents must be non-negative");
        }
    }
    TermMap::const_iterator it = data_->terms.find(monom);
    if (it == data_->terms.end()) return symcpp::zero();
    return rational_expr(it->second);
}

bool Poly::is_zero() const { return data_->terms.empty(); }

bool Poly::is_one() const {
    if (data_->terms.size() != 1) return false;
    const TermMap::const_iterator it = data_->terms.begin();
    return monom_is_zero(it->first) && it->second == 1;
}

bool Poly::is_monic() const {
    return !data_->terms.empty() && data_->terms.begin()->second == 1;
}

bool Poly::is_primitive() const {
    if (data_->terms.empty()) return false;
    return content_value(*data_) == 1;
}

bool Poly::is_ground() const {
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        if (!monom_is_zero(it->first)) return false;
    }
    return true;
}

bool Poly::is_linear() const { return total_degree() <= 1; }
bool Poly::is_quadratic() const { return total_degree() <= 2; }

bool Poly::is_monomial() const { return data_->terms.size() <= 1; }

bool Poly::is_homogeneous() const {
    if (data_->terms.empty()) return true;
    long long d = monom_total(data_->terms.begin()->first);
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        if (monom_total(it->first) != d) return false;
    }
    return true;
}

bool Poly::is_univariate() const { return data_->gens.size() == 1; }
bool Poly::is_multivariate() const { return data_->gens.size() != 1; }

bool Poly::homogeneous_order(long long& out) const {
    if (data_->terms.empty()) {
        out = -1;
        return true;
    }
    long long d = monom_total(data_->terms.begin()->first);
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        if (monom_total(it->first) != d) return false;
    }
    out = d;
    return true;
}

bool Poly::eq(const Poly& other, bool strict) const {
    (void)strict;
    return data_->gens == other.data_->gens &&
           data_->domain == other.data_->domain &&
           data_->terms == other.data_->terms;
}

bool Poly::eq(const ExprPtr& other) const {
    try {
        Poly p = Poly::from_expr(other, data_->gens, domain_name());
        return eq(p);
    } catch (const BasePolynomialError&) {
        return false;
    } catch (const BaseCoreError&) {
        return false;
    }
}

Poly Poly::neg() const {
    return make_poly(data_->gens, data_->domain, negated_terms(data_->terms));
}

Poly Poly::abs() const {
    return make_poly(data_->gens, data_->domain, absolute_terms(data_->terms));
}

Poly Poly::add(const Poly& other) const {
    UnifiedPoly u = unify_polys(*data_, PolyAccess::data(other));
    TermMap out = u.f;
    for (TermMap::const_iterator it = u.g.begin(); it != u.g.end(); ++it) {
        add_term(out, it->first, it->second);
    }
    return make_poly(u.gens, u.domain, out);
}

Poly Poly::sub(const Poly& other) const {
    UnifiedPoly u = unify_polys(*data_, PolyAccess::data(other));
    TermMap out = u.f;
    for (TermMap::const_iterator it = u.g.begin(); it != u.g.end(); ++it) {
        add_term(out, it->first, -it->second);
    }
    return make_poly(u.gens, u.domain, out);
}

Poly Poly::mul(const Poly& other) const {
    UnifiedPoly u = unify_polys(*data_, PolyAccess::data(other));
    TermMap out = mul_terms(u.f, u.g, u.gens.size());
    return make_poly(u.gens, u.domain, out);
}

Poly Poly::add_ground(const ExprPtr& g) const {
    PythonRational c = expr_rational(g);
    DomainKind dom = data_->domain;
    if (c.denominator() != 1) dom = DomainKind::RationalField;
    TermMap out = data_->terms;
    add_term(out, monom_zero(data_->gens.size()), c);
    return make_poly(data_->gens, dom, out);
}

Poly Poly::sub_ground(const ExprPtr& g) const {
    PythonRational c = -expr_rational(g);
    DomainKind dom = data_->domain;
    if (c.denominator() != 1) dom = DomainKind::RationalField;
    TermMap out = data_->terms;
    add_term(out, monom_zero(data_->gens.size()), c);
    return make_poly(data_->gens, dom, out);
}

Poly Poly::mul_ground(const ExprPtr& g) const {
    PythonRational c = expr_rational(g);
    DomainKind dom = data_->domain;
    if (c.denominator() != 1) dom = DomainKind::RationalField;
    TermMap ground;
    add_term(ground, monom_zero(data_->gens.size()), c);
    TermMap out = mul_terms(data_->terms, ground, data_->gens.size());
    return make_poly(data_->gens, dom, out);
}

Poly Poly::sqr() const { return mul(*this); }

Poly Poly::pow(int n) const {
    if (n < 0) {
        throw DomainError("Poly.pow: negative exponent is not supported");
    }
    TermMap out = pow_terms(data_->terms, n, data_->gens.size());
    return make_poly(data_->gens, data_->domain, out);
}

std::pair<Poly, Poly> Poly::div(const Poly& g, bool auto_) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.g.empty()) {
        throw DomainError("polynomial division");
    }
    bool ring_auto = (u.domain == DomainKind::IntegerRing) && auto_;
    bool field_mode = (u.domain == DomainKind::RationalField) || ring_auto;
    std::pair<TermMap, TermMap> qr =
        divmod_sympy_terms(u.f, u.g, u.gens.size(), field_mode);
    if (ring_auto) {
        if (all_integer_coeffs(qr.first) && all_integer_coeffs(qr.second)) {
            return std::make_pair(
                make_poly(u.gens, DomainKind::IntegerRing, qr.first),
                make_poly(u.gens, DomainKind::IntegerRing, qr.second));
        }
        return std::make_pair(
            make_poly(u.gens, DomainKind::RationalField, qr.first),
            make_poly(u.gens, DomainKind::RationalField, qr.second));
    }
    return std::make_pair(make_poly(u.gens, u.domain, qr.first),
                          make_poly(u.gens, u.domain, qr.second));
}

Poly Poly::rem(const Poly& g, bool auto_) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.g.empty()) {
        throw DomainError("polynomial division");
    }
    bool ring_auto = (u.domain == DomainKind::IntegerRing) && auto_;
    bool field_mode = (u.domain == DomainKind::RationalField) || ring_auto;
    std::pair<TermMap, TermMap> qr =
        divmod_sympy_terms(u.f, u.g, u.gens.size(), field_mode);
    if (ring_auto) {
        if (all_integer_coeffs(qr.second)) {
            return make_poly(u.gens, DomainKind::IntegerRing, qr.second);
        }
        return make_poly(u.gens, DomainKind::RationalField, qr.second);
    }
    return make_poly(u.gens, u.domain, qr.second);
}

Poly Poly::quo(const Poly& g, bool auto_) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.g.empty()) {
        throw DomainError("polynomial division");
    }
    bool ring_auto = (u.domain == DomainKind::IntegerRing) && auto_;
    bool field_mode = (u.domain == DomainKind::RationalField) || ring_auto;
    std::pair<TermMap, TermMap> qr =
        divmod_sympy_terms(u.f, u.g, u.gens.size(), field_mode);
    if (ring_auto) {
        if (all_integer_coeffs(qr.first)) {
            return make_poly(u.gens, DomainKind::IntegerRing, qr.first);
        }
        return make_poly(u.gens, DomainKind::RationalField, qr.first);
    }
    return make_poly(u.gens, u.domain, qr.first);
}

Poly Poly::exquo(const Poly& g, bool auto_) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.g.empty()) {
        throw DomainError("polynomial division");
    }
    bool ring_auto = (u.domain == DomainKind::IntegerRing) && auto_;
    bool field_mode = (u.domain == DomainKind::RationalField) || ring_auto;
    std::pair<TermMap, TermMap> qr =
        divmod_sympy_terms(u.f, u.g, u.gens.size(), field_mode);
    if (!qr.second.empty()) {
        throw ExactQuotientFailed(printing::sstr(as_expr()),
                                  printing::sstr(g.as_expr()));
    }
    if (ring_auto) {
        if (all_integer_coeffs(qr.first)) {
            return make_poly(u.gens, DomainKind::IntegerRing, qr.first);
        }
        return make_poly(u.gens, DomainKind::RationalField, qr.first);
    }
    return make_poly(u.gens, u.domain, qr.first);
}

Poly Poly::gcd(const Poly& g) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.f.empty() && u.g.empty()) {
        return make_poly(u.gens, u.domain, TermMap());
    }
    if (u.f.empty() || u.g.empty()) {
        TermMap h = u.f.empty() ? u.g : u.f;
        if (u.domain == DomainKind::RationalField) {
            h = monic_qq_terms(h);
        } else if (!h.empty() && h.begin()->second.numerator() < 0) {
            h = negated_terms(h);
        }
        return make_poly(u.gens, u.domain, h);
    }
    if (u.gens.size() != 1) {
        throw OperationNotSupported(
            "multivariate gcd is not supported in this slice");
    }
    if (u.domain == DomainKind::RationalField) {
        TermMap h = gcd_qq_terms(u.f, u.g);
        return make_poly(u.gens, DomainKind::RationalField, h);
    }
    TermMap h = gcd_zz_univariate_terms(u.f, u.g);
    return make_poly(u.gens, DomainKind::IntegerRing, h);
}

Poly Poly::lcm(const Poly& g) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.f.empty() || u.g.empty()) {
        return make_poly(u.gens, u.domain, TermMap());
    }
    if (u.gens.size() != 1) {
        throw OperationNotSupported(
            "multivariate lcm is not supported in this slice");
    }
    if (u.domain == DomainKind::RationalField) {
        TermMap h = gcd_qq_terms(u.f, u.g);
        TermMap prod = mul_terms(u.f, u.g, 1);
        TermMap q = divmod_terms(prod, h, true).first;
        q = monic_qq_terms(q);
        return make_poly(u.gens, DomainKind::RationalField, q);
    }
    PythonRational cf(0, 1), cg(0, 1);
    TermMap pf = primitive_zz_terms(u.f, &cf);
    TermMap pg = primitive_zz_terms(u.g, &cg);
    long long c = ZZ.lcm(cf.numerator(), cg.numerator());
    TermMap pgcd = gcd_zz_univariate_terms(pf, pg);
    TermMap prod = mul_terms(pf, pg, 1);
    TermMap q = divmod_terms(prod, pgcd, true).first;
    for (TermMap::iterator it = q.begin(); it != q.end(); ++it) {
        if (it->second.denominator() != 1) {
            throw BaseCoreError("internal error: lcm quotient is not integral");
        }
    }
    scale_terms(q, PythonRational(c, 1));
    if (!q.empty() && q.begin()->second.numerator() < 0) {
        q = negated_terms(q);
    }
    return make_poly(u.gens, DomainKind::IntegerRing, q);
}

std::pair<Poly, Poly> Poly::cofactors(const Poly& g) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.f.empty() && u.g.empty()) {
        Poly z = make_poly(u.gens, u.domain, TermMap());
        return std::make_pair(z, z);
    }
    if (u.f.empty() || u.g.empty()) {
        const TermMap& nz = u.f.empty() ? u.g : u.f;
        TermMap hterms = nz;
        if (u.domain == DomainKind::RationalField) {
            hterms = monic_qq_terms(hterms);
        } else if (!hterms.empty() && hterms.begin()->second.numerator() < 0) {
            hterms = negated_terms(hterms);
        }
        std::pair<TermMap, TermMap> qr =
            divmod_sympy_terms(nz, hterms, u.gens.size(), true);
        Poly qpoly = make_poly(u.gens, u.domain, qr.first);
        Poly z = make_poly(u.gens, u.domain, TermMap());
        if (u.f.empty()) return std::make_pair(z, qpoly);
        return std::make_pair(qpoly, z);
    }
    Poly h = gcd(g);
    Poly cff = exquo(h, true);
    Poly cfg = g.exquo(h, true);
    return std::make_pair(cff, cfg);
}

ExprPtr Poly::content() const {
    if (data_->terms.empty()) return symcpp::zero();
    return rational_expr(content_value(*data_));
}

std::pair<ExprPtr, Poly> Poly::primitive() const {
    if (data_->terms.empty()) {
        return std::make_pair(symcpp::zero(), *this);
    }
    PythonRational c = content_value(*data_);
    TermMap prim = divided_terms(data_->terms, c);
    return std::make_pair(rational_expr(c),
                          make_poly(data_->gens, data_->domain, prim));
}

Poly Poly::monic(bool auto_) const {
    if (data_->terms.empty()) {
        DomainKind dom = data_->domain;
        if (auto_ && dom == DomainKind::IntegerRing) {
            dom = DomainKind::RationalField;
        }
        return make_poly(data_->gens, dom, data_->terms);
    }
    DomainKind dom = data_->domain;
    if (auto_ && dom == DomainKind::IntegerRing) {
        dom = DomainKind::RationalField;
    }
    PythonRational lc = data_->terms.begin()->second;
    TermMap out = divided_terms(data_->terms, lc);
    if (dom == DomainKind::IntegerRing) {
        for (TermMap::const_iterator it = out.begin(); it != out.end(); ++it) {
            if (it->second.denominator() != 1) {
                throw ExactQuotientFailed(printing::sstr(as_expr()),
                                          printing::sstr(rational_expr(lc)),
                                          "ZZ");
            }
        }
    }
    return make_poly(data_->gens, dom, out);
}

Poly Poly::diff() const { return diff(0, 1); }

Poly Poly::diff(int gen, int times) const {
    if (gen < 0 || static_cast<std::size_t>(gen) >= data_->gens.size()) {
        throw PolynomialError("a valid generator expected, got " +
                              std::to_string(gen));
    }
    if (times < 0) {
        throw DomainError("Poly.diff: order must be non-negative");
    }
    if (times == 0 || data_->terms.empty()) {
        return make_poly(data_->gens, data_->domain, data_->terms);
    }
    std::size_t j = static_cast<std::size_t>(gen);
    TermMap out;
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        int e = it->first[j];
        if (e < times) continue;
        long long factor = 1;
        for (int t = 0; t < times; ++t) factor *= (e - t);
        Monom m = it->first;
        m[j] = e - times;
        add_term(out, m, it->second * PythonRational(factor, 1));
    }
    return make_poly(data_->gens, data_->domain, out);
}

Poly Poly::diff(const std::string& gen, int times) const {
    return diff(static_cast<int>(gen_index(data_->gens, gen)), times);
}

PolyOrExpr Poly::eval(int gen, const ExprPtr& value, bool auto_) const {
    if (gen < 0 || static_cast<std::size_t>(gen) >= data_->gens.size()) {
        throw PolynomialError("a valid generator expected, got " +
                              std::to_string(gen));
    }
    PythonRational v = expr_rational(value);
    DomainKind dom = data_->domain;
    if (dom == DomainKind::IntegerRing && v.denominator() != 1) {
        if (!auto_) {
            throw DomainError("Cannot evaluate at " + printing::sstr(value) +
                              " in ZZ");
        }
        dom = DomainKind::RationalField;
    }
    std::size_t j = static_cast<std::size_t>(gen);
    std::vector<std::string> new_gens;
    for (std::size_t i = 0; i < data_->gens.size(); ++i) {
        if (i != j) new_gens.push_back(data_->gens[i]);
    }
    TermMap out;
    for (TermMap::const_iterator it = data_->terms.begin();
         it != data_->terms.end(); ++it) {
        PythonRational factor = v.pow(it->first[j]);
        Monom m = it->first;
        m.erase(m.begin() + static_cast<long>(j));
        add_term(out, m, it->second * factor);
    }
    if (new_gens.empty()) {
        Monom z = monom_zero(0);
        TermMap::const_iterator it = out.find(z);
        ExprPtr val =
            it == out.end() ? symcpp::zero() : rational_expr(it->second);
        return PolyOrExpr(val);
    }
    return PolyOrExpr(make_poly(new_gens, dom, out));
}

PolyOrExpr Poly::eval(const std::string& gen, const ExprPtr& value,
                      bool auto_) const {
    return eval(static_cast<int>(gen_index(data_->gens, gen)), value, auto_);
}

PolyOrExpr Poly::eval(int gen, long long value, bool auto_) const {
    return eval(gen, Integer::make(value), auto_);
}

PolyOrExpr Poly::eval(const std::string& gen, long long value, bool auto_) const {
    return eval(gen, Integer::make(value), auto_);
}

Poly Poly::homogenize(const std::string& s) const {
    if (s.empty()) throw GeneratorsError("empty generator name");
    std::vector<std::string> gens = data_->gens;
    std::size_t idx = gens.size();
    for (std::size_t i = 0; i < gens.size(); ++i) {
        if (gens[i] == s) {
            idx = i;
            break;
        }
    }
    if (idx == gens.size()) gens.push_back(s);
    TermMap out;
    if (!data_->terms.empty()) {
        long long d = total_degree();
        for (TermMap::const_iterator it = data_->terms.begin();
             it != data_->terms.end(); ++it) {
            Monom m = it->first;
            if (idx == data_->gens.size()) {
                long long rest = 0;
                for (std::size_t i = 0; i < m.size(); ++i) rest += m[i];
                m.push_back(static_cast<int>(d - rest));
            } else {
                long long other = 0;
                for (std::size_t i = 0; i < m.size(); ++i) {
                    if (i != idx) other += m[i];
                }
                m[idx] = static_cast<int>(d - other);
            }
            out[m] = it->second;
        }
    }
    return make_poly(gens, data_->domain, out);
}

Poly Poly::sqf_part() const {
    if (data_->terms.empty()) {
        return make_poly(data_->gens, data_->domain, data_->terms);
    }
    if (data_->gens.size() != 1) {
        throw OperationNotSupported(
            "multivariate sqf_part is not supported in this slice");
    }
    Poly f = *this;
    if (data_->terms.begin()->second.numerator() < 0) {
        f = f.neg();
    }
    Poly g = f.gcd(f.diff(0, 1));
    Poly q = f.exquo(g, true);
    if (PolyAccess::data(q).domain == DomainKind::RationalField) {
        return q.monic(true);
    }
    return q.primitive().second;
}

bool Poly::is_sqf() const {
    if (data_->terms.size() <= 1) return true;
    if (data_->gens.size() != 1) {
        throw OperationNotSupported(
            "multivariate is_sqf is not supported in this slice");
    }
    Poly g = gcd(diff(0, 1));
    return g.degree(0) <= 0;
}

ExprPtr Poly::resultant(const Poly& g) const {
    const PolyData& gd = PolyAccess::data(g);
    UnifiedPoly u = unify_polys(*data_, gd);
    if (u.gens.size() != 1) {
        throw MultivariatePolynomialError(
            "multivariate resultant is not supported in this slice");
    }
    PythonRational r = resultant_univariate(u.f, u.g);
    return rational_expr(r);
}

ExprPtr Poly::discriminant() const {
    if (data_->gens.size() != 1) {
        throw MultivariatePolynomialError(
            "multivariate discriminant is not supported in this slice");
    }
    if (data_->terms.empty()) return symcpp::zero();
    long long n = degree(0);
    if (n == 0) return symcpp::zero();
    Poly deriv = diff(0, 1);
    UnifiedPoly u = unify_polys(*data_, PolyAccess::data(deriv));
    PythonRational res = resultant_univariate(u.f, u.g);
    PythonRational lc = data_->terms.begin()->second;
    PythonRational d = res / lc;
    // (-1)^(n(n-1)/2)
    long long parity = (n * (n - 1) / 2) % 2;
    if (parity < 0) parity = -parity;
    if (parity == 1) d = -d;
    return rational_expr(d);
}

PolyOrExpr::PolyOrExpr(const Poly& poly)
    : is_poly_(true), poly_(std::make_shared<Poly>(poly)),
      expr_(poly.as_expr()) {}

PolyOrExpr::PolyOrExpr(const ExprPtr& expr)
    : is_poly_(false), poly_(), expr_(expr) {}

const Poly& PolyOrExpr::as_poly() const {
    if (!is_poly_) {
        throw DomainError("result is an Expr, not a Poly");
    }
    return *poly_;
}

ExprPtr PolyOrExpr::as_expr() const {
    if (is_poly_) return poly_->as_expr();
    return expr_;
}

std::string PolyOrExpr::str() const {
    if (is_poly_) return poly_->str();
    return expr_ ? printing::sstr(expr_) : std::string("None");
}

Poly poly(const ExprPtr& expr, const std::vector<std::string>& gens,
          const std::string& domain) {
    return Poly::from_expr(expr, gens, domain);
}

}  // namespace polys
}  // namespace symcpp