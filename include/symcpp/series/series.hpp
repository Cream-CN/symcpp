// SymC++ series/series.hpp
// First slice of sympy/series/{order,series,limits}.py (no Order node is
// added to core Basic yet; Series stores the truncation order explicitly).
#ifndef SYMCPP_SERIES_SERIES_HPP
#define SYMCPP_SERIES_SERIES_HPP

#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/basic.hpp"

namespace symcpp {

class SeriesError : public std::runtime_error {
public:
    explicit SeriesError(const std::string& message)
        : std::runtime_error(message) {}
};

class Series {
public:
    Series();
    Series(const ExprPtr& expr, const ExprPtr& symbol, int order);

    const ExprPtr& expr() const { return expr_; }
    const ExprPtr& symbol() const { return symbol_; }
    int order() const { return order_; }
    // Truncated expression without the O(...) term (upstream removeO()).
    ExprPtr removeO() const { return expr_; }
    // SymPy-style printed form: polynomial + O(symbol**order).
    std::string sstr() const;
    Series truncate(int order) const;
    Series add(const Series& other) const;
    Series sub(const Series& other) const;
    Series neg() const;
    Series mul(const Series& other) const;
    Series div(const Series& other) const;
    Series pow_int(int exponent) const;
    Series derivative() const;
    Series integral() const;

private:
    ExprPtr expr_;
    ExprPtr symbol_;
    int order_;
};

// Operator overloads mirroring Series arithmetic.
Series operator+(const Series& a, const Series& b);
Series operator-(const Series& a, const Series& b);
Series operator-(const Series& a);
Series operator*(const Series& a, const Series& b);
Series operator/(const Series& a, const Series& b);

// series(expr, symbol, n=6): Taylor expansion around 0 truncated at O(symbol**n).
Series series(const ExprPtr& expr, const ExprPtr& symbol, int n = 6);
// series_around(expr, symbol, point, n=6): expansion around symbol = point.
Series series_around(const ExprPtr& expr, const ExprPtr& symbol,
                     const ExprPtr& point, int n = 6);

}  // namespace symcpp

#endif  // SYMCPP_SERIES_SERIES_HPP
