// SymC++ series/series.cpp
#include "symcpp/series/series.hpp"

#include <algorithm>
#include <stdexcept>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/polys/domains/pythonrational.hpp"
#include "symcpp/polys/polytools.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/simplify.hpp"

namespace symcpp {
namespace {

using polys::PythonRational;

typedef std::vector<ExprPtr> Coeffs;  // ascending powers, length n

long long parse_ll_or_throw(const std::string& s) {
    try {
        std::size_t pos = 0;
        long long value = std::stoll(s, &pos);
        if (pos != s.size()) throw std::invalid_argument("trailing characters");
        return value;
    } catch (const SeriesError&) {
        throw;
    } catch (const std::exception&) {
        throw SeriesError("series: integer value out of range: " + s);
    }
}

void require_same_symbol(const ExprPtr& a, const ExprPtr& b) {
    if (!eq(a, b)) {
        throw SeriesError("Series arithmetic requires matching symbols");
    }
}

std::string name_of(const ExprPtr& symbol) {
    if (!symbol || !symbol->is_Symbol()) {
        throw std::invalid_argument("series: symbol must be a Symbol");
    }
    return static_cast<const Symbol*>(symbol.get())->name();
}

ExprPtr coeff_from_rat(const PythonRational& v) {
    return Rational::make(v.numerator(), v.denominator());
}

bool expr_to_rat(const ExprPtr& e, PythonRational* out) {
    if (!e || !e->is_Rational()) return false;
    const Rational& r = static_cast<const Rational&>(*e);
    try {
        *out = PythonRational(parse_ll_or_throw(r.p_str()), parse_ll_or_throw(r.q_str()));
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

ExprPtr build_poly(const Coeffs& c, const ExprPtr& x) {
    ExprPtr result = zero();
    for (std::size_t i = 0; i < c.size(); ++i) {
        if (eq(c[i], zero())) continue;
        ExprPtr term = (i == 0) ? c[i]
                                : mul(c[i], pow(x, Integer::make(
                                                       static_cast<long long>(i))));
        result = add(result, term);
    }
    return result;
}

// Convert a polynomial expression in x (rational coefficients) to coefficients
// up to length n (higher terms truncated).
Coeffs poly_to_coeffs(const ExprPtr& expr, const std::string& name, int n) {
    ExprPtr expanded = expand_mul(expand_multinomial(expr, true), true);
    polys::Poly P = polys::Poly::from_expr(expanded, {name});
    std::vector<ExprPtr> all = P.all_coeffs();  // descending
    Coeffs out(n, zero());
    long long deg = P.degree();
    for (std::size_t i = 0; i < all.size(); ++i) {
        long long power = deg - static_cast<long long>(i);
        if (power < 0 || power >= n) continue;
        out[static_cast<std::size_t>(power)] = all[i];
    }
    return out;
}

Coeffs series_add(const Coeffs& a, const Coeffs& b) {
    Coeffs out(a.size(), zero());
    for (std::size_t i = 0; i < a.size(); ++i) out[i] = add(a[i], b[i]);
    return out;
}

Coeffs series_sub(const Coeffs& a, const Coeffs& b) {
    Coeffs out(a.size(), zero());
    for (std::size_t i = 0; i < a.size(); ++i) out[i] = sub(a[i], b[i]);
    return out;
}

Coeffs series_neg(const Coeffs& a) {
    Coeffs out(a.size(), zero());
    for (std::size_t i = 0; i < a.size(); ++i)
        out[i] = mul(negative_one(), a[i]);
    return out;
}

Coeffs series_mul(const Coeffs& a, const Coeffs& b) {
    std::size_t n = a.size();
    Coeffs out(n, zero());
    for (std::size_t i = 0; i < n; ++i) {
        if (eq(a[i], zero())) continue;
        for (std::size_t j = 0; i + j < n; ++j) {
            if (eq(b[j], zero())) continue;
            out[i + j] = add(out[i + j], mul(a[i], b[j]));
        }
    }
    return out;
}

Coeffs series_inv(const Coeffs& a) {
    if (a.empty() || eq(a[0], zero())) {
        throw SeriesError("series: division by series with zero constant term");
    }
    std::size_t n = a.size();
    Coeffs out(n, zero());
    out[0] = div(one(), a[0]);
    for (std::size_t k = 1; k < n; ++k) {
        ExprPtr sum = zero();
        for (std::size_t i = 1; i <= k; ++i) {
            sum = add(sum, mul(a[i], out[k - i]));
        }
        out[k] = mul(mul(negative_one(), sum), out[0]);
    }
    return out;
}

Coeffs series_div(const Coeffs& a, const Coeffs& b) {
    return series_mul(a, series_inv(b));
}

Coeffs series_exp(const Coeffs& g) {
    // exp(g) with g[0] == 0 via y' = g' y:
    // n*y_n = sum_{k=1..n} k*g_k*y_{n-k}.
    std::size_t n = g.size();
    Coeffs y(n, zero());
    y[0] = one();
    for (std::size_t m = 1; m < n; ++m) {
        ExprPtr sum = zero();
        for (std::size_t k = 1; k <= m; ++k) {
            sum = add(sum, mul(mul(Integer::make(static_cast<long long>(k)), g[k]),
                               y[m - k]));
        }
        y[m] = div(sum, Integer::make(static_cast<long long>(m)));
    }
    return y;
}

Coeffs series_log_one_plus(const Coeffs& u) {
    // log(1+u) = integral(u'/(1+u)), with u having zero constant term.
    std::size_t n = u.size();
    if (!eq(u[0], zero())) {
        throw SeriesError("series: log argument must have constant term 1");
    }
    Coeffs one_plus = u;
    one_plus[0] = add(one(), u[0]);
    Coeffs deriv(std::max<std::size_t>(n, 1), zero());
    for (std::size_t i = 1; i < n; ++i) {
        deriv[i - 1] = mul(Integer::make(static_cast<long long>(i)), u[i]);
    }
    Coeffs q = series_div(deriv, one_plus);
    Coeffs out(n, zero());
    for (std::size_t i = 1; i < n; ++i) {
        out[i] = div(q[i - 1], Integer::make(static_cast<long long>(i)));
    }
    return out;
}

Coeffs series_coeffs(const ExprPtr& expr, const ExprPtr& x, int n);
Coeffs series_pow_int(Coeffs base, long long exponent, std::size_t n);

Coeffs coeffs_of(const ExprPtr& expr, const ExprPtr& x, int n) {
    const std::string name = name_of(x);
    if (!expr) throw std::invalid_argument("series: null expression");
    // Constants (free of x): constant series.
    if (!printing::sstr(expr).empty()) {
        bool has_x = false;
        // structural free symbol check via substitute trick: use collect via Poly?
        // simple recursive scan.
        std::vector<ExprPtr> stack(1, expr);
        while (!stack.empty()) {
            ExprPtr e = stack.back();
            stack.pop_back();
            if (e->is_Symbol() &&
                static_cast<const Symbol*>(e.get())->name() == name) {
                has_x = true;
                break;
            }
            for (std::size_t i = 0; i < e->args().size(); ++i)
                stack.push_back(e->args()[i]);
        }
        if (!has_x) {
            Coeffs out(n, zero());
            out[0] = expr;
            return out;
        }
    }
    if (expr->is_Add()) {
        Coeffs out(n, zero());
        for (std::size_t i = 0; i < expr->args().size(); ++i) {
            out = series_add(out, coeffs_of(expr->args()[i], x, n));
        }
        return out;
    }
    if (expr->is_Mul()) {
        Coeffs out(n, zero());
        out[0] = one();
        for (std::size_t i = 0; i < expr->args().size(); ++i) {
            out = series_mul(out, coeffs_of(expr->args()[i], x, n));
        }
        return out;
    }
    if (expr->kind() == NodeKind_Exp) {
        Coeffs g = coeffs_of(expr->args()[0], x, n);
        if (!eq(g[0], zero())) {
            throw SeriesError(
                "series: exp with non-zero constant term is outside this slice");
        }
        return series_exp(g);
    }
    if (expr->kind() == NodeKind_Log) {
        Coeffs u = coeffs_of(expr->args()[0], x, n);
        if (!eq(u[0], one())) {
            throw SeriesError(
                "series: log argument with non-one constant term is outside "
                "this slice");
        }
        u[0] = sub(u[0], one());
        return series_log_one_plus(u);
    }
    if (expr->is_Pow()) {
        const ExprPtr& base = expr->args()[0];
        const ExprPtr& exponent = expr->args()[1];
        if (!exponent->is_Rational()) {
            throw SeriesError("series: non-rational power exponent");
        }
        if (exponent->is_Integer()) {
            const Rational& r = static_cast<const Rational&>(*exponent);
            long long ex = parse_ll_or_throw(r.p_str());
            Coeffs b = coeffs_of(base, x, n);
            if (ex < 0) {
                return series_pow_int(series_inv(b), -ex, static_cast<std::size_t>(n));
            }
            return series_pow_int(b, ex, static_cast<std::size_t>(n));
        }
        // (1+u)**r = exp(r*log(1+u)) for non-integer rational r.
        const Rational& rat = static_cast<const Rational&>(*exponent);
        PythonRational rv(parse_ll_or_throw(rat.p_str()), parse_ll_or_throw(rat.q_str()));
        Coeffs u = coeffs_of(base, x, n);
        Coeffs shifted(n, zero());
        shifted[0] = sub(u[0], one());
        for (std::size_t i = 1; i < n; ++i) shifted[i] = u[i];
        if (!eq(shifted[0], zero())) {
            throw SeriesError(
                "series: power base must have constant term 1 in this slice");
        }
        Coeffs logser = series_log_one_plus(shifted);
        Coeffs scaled(n, zero());
        for (std::size_t i = 0; i < n; ++i) {
            scaled[i] = mul(coeff_from_rat(rv), logser[i]);
        }
        return series_exp(scaled);
    }
    // Direct polynomial?
    try {
        return poly_to_coeffs(expr, name, n);
    } catch (const std::exception&) {
        throw SeriesError("series: unsupported expression " +
                          printing::sstr(expr));
    }
}

Coeffs series_pow_int(Coeffs base, long long exponent, std::size_t n) {
    Coeffs result(n, zero());
    result[0] = one();
    if (n == 0) return result;
    // If base has zero constant and positive power may shift.
    while (exponent > 0) {
        if (exponent & 1LL) result = series_mul(result, base);
        exponent >>= 1LL;
        if (exponent > 0) base = series_mul(base, base);
    }
    return result;
}

Coeffs series_coeffs(const ExprPtr& expr, const ExprPtr& x, int n) {
    if (n < 0) throw SeriesError("series: negative order");
    if (n == 0) return Coeffs();
    return coeffs_of(expr, x, n);
}

}  // namespace

Series::Series() : expr_(zero()), symbol_(Symbol::make("x")), order_(0) {}

Series::Series(const ExprPtr& expr, const ExprPtr& symbol, int order)
    : expr_(expr), symbol_(symbol), order_(order) {
    if (!symbol_ || !symbol_->is_Symbol()) {
        throw std::invalid_argument("Series: symbol must be a Symbol");
    }
    if (order_ < 0) throw SeriesError("Series: negative order");
    if (order_ == 0) {
        expr_ = zero();
    } else {
        Coeffs c = series_coeffs(expr_, symbol_, order_);
        expr_ = build_poly(c, symbol_);
    }
}

std::string Series::sstr() const {
    std::string var = printing::sstr(symbol_);
    std::string order_term = "O(" + var;
    if (order_ == 0) order_term = "O(1)";
    else if (order_ == 1) order_term += ")";
    else order_term += "**" + std::to_string(order_) + ")";
    if (eq(expr_, zero())) return order_term;
    return printing::sstr(expr_) + " + " + order_term;
}

Series Series::truncate(int order) const {
    if (order < 0) throw SeriesError("Series.truncate: negative order");
    if (order == 0) return Series(zero(), symbol_, 0);
    Coeffs c = series_coeffs(expr_, symbol_, order);
    return Series(build_poly(c, symbol_), symbol_, order);
}

Series Series::add(const Series& other) const {
    require_same_symbol(symbol_, other.symbol_);
    int order = std::min(order_, other.order_);
    Coeffs a = series_coeffs(expr_, symbol_, order);
    Coeffs b = series_coeffs(other.expr_, symbol_, order);
    return Series(build_poly(series_add(a, b), symbol_), symbol_, order);
}

Series Series::sub(const Series& other) const {
    require_same_symbol(symbol_, other.symbol_);
    int order = std::min(order_, other.order_);
    Coeffs a = series_coeffs(expr_, symbol_, order);
    Coeffs b = series_coeffs(other.expr_, symbol_, order);
    return Series(build_poly(series_sub(a, b), symbol_), symbol_, order);
}

Series Series::neg() const {
    Coeffs c = series_coeffs(expr_, symbol_, order_);
    return Series(build_poly(series_neg(c), symbol_), symbol_, order_);
}

Series Series::mul(const Series& other) const {
    require_same_symbol(symbol_, other.symbol_);
    int order = std::min(order_, other.order_);
    Coeffs a = series_coeffs(expr_, symbol_, order);
    Coeffs b = series_coeffs(other.expr_, symbol_, order);
    return Series(build_poly(series_mul(a, b), symbol_), symbol_, order_);
}

Series Series::div(const Series& other) const {
    require_same_symbol(symbol_, other.symbol_);
    int order = std::min(order_, other.order_);
    Coeffs a = series_coeffs(expr_, symbol_, order);
    Coeffs b = series_coeffs(other.expr_, symbol_, order);
    return Series(build_poly(series_div(a, b), symbol_), symbol_, order_);
}

Series Series::pow_int(int exponent) const {
    Coeffs a = series_coeffs(expr_, symbol_, order_);
    if (exponent < 0) {
        Coeffs inv = series_inv(a);
        return Series(build_poly(series_pow_int(inv, -static_cast<long long>(exponent),
                                                 order_), symbol_), symbol_, order_);
    }
    return Series(build_poly(series_pow_int(a, exponent, order_), symbol_),
                  symbol_, order_);
}

Series Series::derivative() const {
    Coeffs a = series_coeffs(expr_, symbol_, order_);
    Coeffs out(std::max(order_ - 1, 0), zero());
    for (int i = 1; i < order_; ++i) {
        out[i - 1] = symcpp::mul(Integer::make(i), a[i]);
    }
    return Series(build_poly(out, symbol_), symbol_, std::max(order_ - 1, 0));
}

Series Series::integral() const {
    Coeffs a = series_coeffs(expr_, symbol_, order_);
    Coeffs out(order_ + 1, zero());
    for (int i = 0; i < order_; ++i) {
        out[i + 1] = symcpp::div(a[i], Integer::make(i + 1));
    }
    return Series(build_poly(out, symbol_), symbol_, order_ + 1);
}

Series operator+(const Series& a, const Series& b) { return a.add(b); }
Series operator-(const Series& a, const Series& b) { return a.sub(b); }
Series operator-(const Series& a) { return a.neg(); }
Series operator*(const Series& a, const Series& b) { return a.mul(b); }
Series operator/(const Series& a, const Series& b) { return a.div(b); }

Series series(const ExprPtr& expr, const ExprPtr& symbol, int n) {
    if (n <= 0) throw SeriesError("series: order must be positive");
    name_of(symbol);
    Coeffs c = series_coeffs(expr, symbol, n);
    return Series(build_poly(c, symbol), symbol, n);
}

Series series_around(const ExprPtr& expr, const ExprPtr& symbol,
                     const ExprPtr& point, int n) {
    // Simple shift via finite substitution would require a general subs;
    // this slice supports point=0 only unless point is a rational and expr is
    // polynomial/exp/log handled through symbolic shift by caller.  We
    // implement polynomial shift by expanding expr(symbol+point).
    name_of(symbol);
    if (eq(point, zero())) return series(expr, symbol, n);
    throw SeriesError("series_around: only expansion around 0 is supported in this slice");
}

}  // namespace symcpp
