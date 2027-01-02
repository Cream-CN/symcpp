// SymC++ matrices/matrices.cpp
// Port of the first explicit dense matrix slice of sympy/matrices
// (matrixbase.py, repmatrix.py, dense.py; frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/matrices/matrices.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <exception>
#include <numeric>
#include <limits>
#include <stdexcept>
#include <string>

#include "core/rat_internal.hpp"
#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/polys/domains/pythonrational.hpp"
#include "symcpp/polys/polytools.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/simplify/simplify.hpp"
#include "core/internal.hpp"

namespace symcpp {

namespace {

std::string shape_string(std::size_t rows, std::size_t cols) {
    return "(" + std::to_string(rows) + ", " + std::to_string(cols) + ")";
}

std::size_t normalize_index(long long index, std::size_t dim) {
    long long adjusted = index;
    if (adjusted < 0) adjusted += static_cast<long long>(dim);
    if (adjusted < 0 || adjusted >= static_cast<long long>(dim)) {
        throw std::out_of_range("Index out of range: a[" +
                                std::to_string(index) + "]");
    }
    return static_cast<std::size_t>(adjusted);
}

std::size_t normalize_flat_index(long long index, std::size_t size) {
    long long adjusted = index;
    if (adjusted < 0) adjusted += static_cast<long long>(size);
    if (adjusted < 0 || adjusted >= static_cast<long long>(size)) {
        throw std::out_of_range("index out of range");
    }
    return static_cast<std::size_t>(adjusted);
}

const std::size_t kMaxMatrixElements = 10000000u;
const std::size_t kMaxMatrixDimension = 1000000u;

std::size_t checked_flat_size(std::size_t rows, std::size_t cols) {
    if (rows > kMaxMatrixDimension || cols > kMaxMatrixDimension) {
        throw std::invalid_argument("Matrix dimension exceeds slice limit");
    }
    if (rows != 0 &&
        cols > std::numeric_limits<std::size_t>::max() / rows) {
        throw std::invalid_argument("Matrix size is too large");
    }
    const std::size_t total = rows * cols;
    if (total > kMaxMatrixElements) {
        throw std::invalid_argument("Matrix size exceeds slice element limit");
    }
    return total;
}

void require_nonnull_elements(const std::vector<ExprPtr>& values,
                              const char* what) {
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (!values[i]) throw MatrixError(what);
    }
}

std::string lower_string(std::string value) {
    for (std::size_t i = 0; i < value.size(); ++i) {
        value[i] = static_cast<char>(
            std::tolower(static_cast<unsigned char>(value[i])));
    }
    return value;
}

bool is_recognized_det_method(std::string* method) {
    std::string m = lower_string(*method);
    if (m == "bareis") m = "bareiss";
    if (m == "det_lu") m = "lu";
    *method = m;
    return m == "bareiss" || m == "berkowitz" || m == "lu" ||
           m == "domain-ge" || m == "bird" || m == "laplace";
}

}  // namespace


bool has_rational_function(const ExprPtr& e) {
    if (!e) return false;
    if (e->is_Pow()) {
        // Upstream count_ops_alg sets ratfunc when a Pow exponent's
        // is_negative is not False.
        if (ask(e->args()[1], "negative") != Tri_False) return true;
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (has_rational_function(args[i])) return true;
    }
    return false;
}

void split_fraction_factor(const ExprPtr& e, std::vector<ExprPtr>* numer,
                           std::vector<ExprPtr>* denom) {
    if (e->is_Mul()) {
        const std::vector<ExprPtr>& args = e->args();
        for (std::size_t i = 0; i < args.size(); ++i) {
            split_fraction_factor(args[i], numer, denom);
        }
        return;
    }
    if (e->is_Pow() && e->args()[1]->is_Integer()) {
        const Rational& r = static_cast<const Rational&>(*e->args()[1]);
        const auto& p = r.data().p;
        if (p >= std::numeric_limits<long long>::min() &&
            p <= std::numeric_limits<long long>::max()) {
            long long exponent = p.convert_to<long long>();
            if (exponent < 0) {
                if (exponent == LLONG_MIN) {
                    numer->push_back(e);
                } else {
                    denom->push_back(pow(e->args()[0], Integer::make(-exponent)));
                }
                return;
            }
        }
    }
    numer->push_back(e);
}

void collect_symbol_names_unique(const ExprPtr& e,
                                 std::vector<std::string>* names) {
    if (!e) return;
    if (e->is_Symbol()) {
        names->push_back(static_cast<const Symbol*>(e.get())->name());
        return;
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        collect_symbol_names_unique(args[i], names);
    }
}

ExprPtr cancel_polynomial_fraction(const ExprPtr& expr) {
    std::vector<ExprPtr> numer_factors;
    std::vector<ExprPtr> denom_factors;
    split_fraction_factor(expr, &numer_factors, &denom_factors);
    if (denom_factors.empty()) return expr;
    ExprPtr numer = mul(numer_factors);
    ExprPtr denom = mul(denom_factors);
    numer = expand_mul(numer);
    denom = expand_mul(denom);
    std::vector<std::string> gens;
    collect_symbol_names_unique(numer, &gens);
    collect_symbol_names_unique(denom, &gens);
    std::sort(gens.begin(), gens.end());
    gens.erase(std::unique(gens.begin(), gens.end()), gens.end());
    if (gens.empty()) return expr;
    try {
        polys::Poly P = polys::Poly::from_expr(numer, gens);
        polys::Poly Q = polys::Poly::from_expr(denom, gens);
        if (Q.is_zero()) return expr;
        polys::Poly quotient = P.exquo(Q, true);
        return quotient.as_expr();
    } catch (const std::exception&) {
        return expr;
    }
}

ExprPtr dotprodsimp_entry(const ExprPtr& e) {
    // sympy/simplify/simplify.py::dotprodsimp: expand with mul=True,
    // multinomial=True and the other hints disabled, then, when the result
    // may be a rational function and has at least six algebraic operations,
    // cancel it (the C++ cancel pipeline lives in simplify()).
    ExprPtr expr = e;
    if (e->is_Add() || e->is_Mul() || e->is_Pow()) {
        ExpandOptions options;
        options.deep = true;
        options.power_base = false;
        options.power_exp = false;
        options.mul = true;
        options.log = false;
        options.multinomial = true;
        options.basic = false;
        ExprPtr expanded = expand(e, options);
        if (!eq(expanded, e)) expr = expanded;
        if (has_rational_function(expr) && count_ops(expr) >= 6) {
            ExprPtr cancelled = simplify(expr);
            if (!eq(cancelled, expr)) expr = cancelled;
            ExprPtr quotient = cancel_polynomial_fraction(expr);
            if (!eq(quotient, expr)) expr = quotient;
        }
    }
    return expr;
}

bool is_zero_after_expand_mul(const ExprPtr& e) {
    return eq(expand_mul(e), zero());
}

ExprPtr determinant_bareiss(const Matrix& input) {
    Matrix mat = input;
    ExprPtr sign = one();
    ExprPtr cumm = one();
    while (true) {
        if (mat.rows() == 0) return mul(sign, one());
        if (mat.rows() == 1) return mul(sign, mat(0, 0));

        bool found = false;
        std::size_t pivot_pos = 0;
        ExprPtr pivot_val;
        for (std::size_t i = 0; i < mat.rows(); ++i) {
            const ExprPtr& candidate = mat(i, 0);
            if (!is_zero_after_expand_mul(candidate)) {
                found = true;
                pivot_pos = i;
                pivot_val = candidate;
                break;
            }
        }
        if (!found) return zero();
        if (pivot_pos % 2 == 1) sign = mul(sign, negative_one());

        std::vector<std::ptrdiff_t> rows;
        rows.reserve(mat.rows() - 1);
        for (std::size_t i = 0; i < mat.rows(); ++i) {
            if (i != pivot_pos) rows.push_back(static_cast<std::ptrdiff_t>(i));
        }
        std::vector<std::ptrdiff_t> cols;
        cols.reserve(mat.cols());
        for (std::size_t j = 0; j < mat.cols(); ++j) {
            cols.push_back(static_cast<std::ptrdiff_t>(j));
        }
        Matrix tmp = mat.extract(rows, cols);

        Matrix::FlatList out;
        out.reserve((mat.rows() - 1) * (mat.cols() - 1));
        for (std::size_t i = 0; i < mat.rows() - 1; ++i) {
            for (std::size_t j = 0; j < mat.cols() - 1; ++j) {
                ExprPtr left = mul(pivot_val, tmp(i, j + 1));
                ExprPtr right = mul(mat(pivot_pos, j + 1), tmp(i, 0));
                ExprPtr ret = div(sub(left, right), cumm);
                out.push_back(dotprodsimp_entry(ret));
            }
        }
        mat = Matrix(mat.rows() - 1, mat.cols() - 1, out);
        cumm = pivot_val;
    }
}

Matrix pow_recursive_dotprodsimp(const Matrix& a, unsigned long long n) {
    if (n == 1) return a;
    Matrix product;
    if (n % 2 == 1) {
        product = a * pow_recursive_dotprodsimp(a, n - 1);
    } else {
        Matrix half = pow_recursive_dotprodsimp(a, n / 2);
        product = half * half;
    }
    return product.applyfunc(
        [](const ExprPtr& e) { return dotprodsimp_entry(e); });
}


namespace {

// ---------------------------------------------------------------------------
// Eigenvalue / eigenvector helpers (sympy/matrices/eigen.py).
// ---------------------------------------------------------------------------

using polys::PythonRational;


long long gcd_ll(long long a, long long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        long long t = a % b;
        a = b;
        b = t;
    }
    return a;
}

typedef std::vector<std::vector<PythonRational> > RatMatrix;

RatMatrix rat_identity(std::size_t n) {
    RatMatrix m(n, std::vector<PythonRational>(n));
    for (std::size_t i = 0; i < n; ++i) m[i][i] = PythonRational(1);
    return m;
}

RatMatrix rat_mul(const RatMatrix& a, const RatMatrix& b) {
    std::size_t n = a.size();
    RatMatrix out(n, std::vector<PythonRational>(n));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t k = 0; k < n; ++k) {
            if (a[i][k] == 0) continue;
            for (std::size_t j = 0; j < n; ++j) {
                out[i][j] += a[i][k] * b[k][j];
            }
        }
    }
    return out;
}

ExprPtr rat_expr(const PythonRational& v) {
    return Rational::make(v.numerator(), v.denominator());
}

PythonRational expr_rat(const ExprPtr& e) {
    if (!e || !e->is_Rational()) {
        throw MatrixError(
            "eigenvalues: matrix entries must be exact rational numbers in "
            "this slice");
    }
    const Rational& r = static_cast<const Rational&>(*e);
    const auto& p = r.data().p;
    const auto& q = r.data().q;
    if (p < std::numeric_limits<long long>::min() ||
        p > std::numeric_limits<long long>::max() ||
        q < std::numeric_limits<long long>::min() ||
        q > std::numeric_limits<long long>::max()) {
        throw MatrixError(
            "eigenvalues: rational coefficient out of range for this slice");
    }
    return PythonRational(p.convert_to<long long>(), q.convert_to<long long>());
}

// Faddeev-LeVerrier: returns monic characteristic polynomial coefficients
// [1, c1, ..., cn] over Q for an exact rational matrix.
std::vector<PythonRational> faddeev_leverrier(const Matrix& M) {
    std::size_t n = M.rows();
    std::vector<PythonRational> coeff(n + 1);
    coeff[0] = PythonRational(1);
    if (n == 0) return coeff;
    RatMatrix A(n, std::vector<PythonRational>(n));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            A[i][j] = expr_rat(M(static_cast<std::ptrdiff_t>(i),
                                 static_cast<std::ptrdiff_t>(j)));
        }
    }
    RatMatrix B = rat_identity(n);
    for (std::size_t k = 1; k <= n; ++k) {
        RatMatrix AB = rat_mul(A, B);
        PythonRational tr(0);
        for (std::size_t i = 0; i < n; ++i) tr += AB[i][i];
        coeff[k] = -(tr / PythonRational(static_cast<long long>(k)));
        B = AB;
        for (std::size_t i = 0; i < n; ++i) B[i][i] += coeff[k];
    }
    return coeff;
}

struct RootInfo {
    ExprPtr value;
    ExprPtr p;
    ExprPtr s;
    ExprPtr B;
    ExprPtr C;
    int multiplicity;
    bool quadratic;
    bool real;
};

RootInfo rational_root(const PythonRational& r) {
    RootInfo info;
    info.value = rat_expr(r);
    info.p = info.value;
    info.s = zero();
    info.B = zero();
    info.C = zero();
    info.multiplicity = 1;
    info.quadratic = false;
    info.real = true;
    return info;
}

void add_root(std::vector<RootInfo>* roots, const RootInfo& root) {
    for (std::size_t i = 0; i < roots->size(); ++i) {
        if (eq((*roots)[i].value, root.value)) {
            (*roots)[i].multiplicity += root.multiplicity;
            return;
        }
    }
    roots->push_back(root);
}

std::vector<long long> positive_divisors(long long n) {
    unsigned long long mag = 0;
    if (n >= 0) {
        mag = static_cast<unsigned long long>(n);
    } else {
        mag = static_cast<unsigned long long>(-(n + 1)) + 1ULL;
    }
    if (mag == 0) return std::vector<long long>();
    if (mag > 1000000000000ULL) {
        throw MatrixError(
            "eigenvalues: polynomial coefficient too large for rational root "
            "search in this slice");
    }
    std::vector<long long> out;
    const long long limit = static_cast<long long>(mag);
    for (long long d = 1; d <= limit / d; ++d) {
        if (limit % d == 0) {
            out.push_back(d);
            if (d != limit / d) out.push_back(limit / d);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool clear_denominators(const std::vector<PythonRational>& poly,
                        std::vector<long long>* ints) {
    long long lcm = 1;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        long long q = poly[i].denominator();
        long long g = gcd_ll(lcm, q);
        if (lcm / g > LLONG_MAX / q) return false;
        lcm = (lcm / g) * q;
    }
    ints->assign(poly.size(), 0);
    for (std::size_t i = 0; i < poly.size(); ++i) {
        long long factor = lcm / poly[i].denominator();
        long long p = poly[i].numerator();
        if (p > 0 && factor != 0 && p > LLONG_MAX / factor) return false;
        if (p < 0 && factor != 0 && p < LLONG_MIN / factor) return false;
        (*ints)[i] = p * factor;
    }
    return true;
}

// Synthetic division by (x - root) for coefficients in descending order.
bool divide_by_root(const std::vector<PythonRational>& poly,
                    const PythonRational& root,
                    std::vector<PythonRational>* quotient) {
    std::size_t deg = poly.size() - 1;
    if (deg == 0) return false;
    quotient->assign(deg, PythonRational(0));
    (*quotient)[0] = poly[0];
    for (std::size_t i = 1; i < deg; ++i) {
        (*quotient)[i] = poly[i] + root * (*quotient)[i - 1];
    }
    PythonRational remainder = poly[deg] + root * (*quotient)[deg - 1];
    return remainder == 0;
}

std::vector<RootInfo> solve_charpoly_roots(std::vector<PythonRational> poly,
                                           bool error_when_incomplete) {
    std::vector<RootInfo> roots;
    if (poly.empty()) return roots;

    // Factor out zero roots first.
    int zero_count = 0;
    while (poly.size() > 1 && poly.back() == 0) {
        poly.pop_back();
        ++zero_count;
    }
    if (zero_count > 0) {
        RootInfo z = rational_root(PythonRational(0));
        z.multiplicity = zero_count;
        add_root(&roots, z);
    }

    // Rational root theorem loop over the remaining polynomial.
    while (poly.size() > 2) {
        std::vector<long long> ints;
        PythonRational root(0);
        bool found = false;
        if (!clear_denominators(poly, &ints)) {
            throw MatrixError(
                "eigenvalues: rational coefficient out of range for this "
                "slice");
        }
        long long constant = ints.back();
        long long leading = ints.front();
        std::vector<long long> pdiv = positive_divisors(constant);
        std::vector<long long> qdiv = positive_divisors(leading);
        for (std::size_t pi = 0; pi < pdiv.size() && !found; ++pi) {
            for (std::size_t qi = 0; qi < qdiv.size() && !found; ++qi) {
                long long p = pdiv[pi];
                long long q = qdiv[qi];
                long long g = gcd_ll(p, q);
                PythonRational cand_pos(p / g, q / g);
                PythonRational cand_neg(-(p / g), q / g);
                std::vector<PythonRational> quotient;
                if (divide_by_root(poly, cand_pos, &quotient)) {
                    root = cand_pos;
                    poly.swap(quotient);
                    found = true;
                } else if (divide_by_root(poly, cand_neg, &quotient)) {
                    root = cand_neg;
                    poly.swap(quotient);
                    found = true;
                }
            }
        }
        if (!found) break;
        add_root(&roots, rational_root(root));
    }

    if (poly.size() == 2) {
        PythonRational root = -(poly[1] / poly[0]);
        add_root(&roots, rational_root(root));
    } else if (poly.size() == 3) {
        PythonRational a = poly[0];
        PythonRational b = poly[1] / a;
        PythonRational c = poly[2] / a;
        PythonRational disc = b * b - PythonRational(4) * c;
        if (disc == 0) {
            RootInfo r = rational_root(-(b / PythonRational(2)));
            r.multiplicity = 2;
            add_root(&roots, r);
        } else {
            ExprPtr B = rat_expr(b);
            ExprPtr C = rat_expr(c);
            ExprPtr D = rat_expr(disc);
            ExprPtr sqrtD = pow(D, Rational::make(1, 2));
            ExprPtr p = div(mul(negative_one(), B), Integer::make(2));
            ExprPtr qhalf = div(one(), Integer::make(2));
            ExprPtr minus_half = mul(negative_one(), qhalf);
            RootInfo r1;
            r1.p = p;
            r1.s = mul(minus_half, sqrtD);
            r1.value = add(p, r1.s);
            r1.B = B;
            r1.C = C;
            r1.multiplicity = 1;
            r1.quadratic = true;
            r1.real = disc > 0;
            add_root(&roots, r1);
            RootInfo r2;
            r2.p = p;
            r2.s = mul(qhalf, sqrtD);
            r2.value = add(p, r2.s);
            r2.B = B;
            r2.C = C;
            r2.multiplicity = 1;
            r2.quadratic = true;
            r2.real = disc > 0;
            add_root(&roots, r2);
        }
    } else if (poly.size() > 3 && error_when_incomplete) {
        throw MatrixError(
            "It is not always possible to express the eigenvalues of a "
            "matrix of size 5x5 or higher in radicals. We have CRootOf, but "
            "domains other than the rationals are not currently supported. "
            "If there are no symbols in the matrix, it should still be "
            "possible to compute numeric approximations of the eigenvalues "
            "using M.evalf().eigenvals() or M.charpoly().nroots().");
    }

    std::stable_sort(roots.begin(), roots.end(),
                     [](const RootInfo& a, const RootInfo& b) {
                         return detail::sort_key_cmp(a.value, b.value) < 0;
                     });
    return roots;
}

struct FieldCtx {
    bool quadratic;
    ExprPtr B;
    ExprPtr C;
};

struct FieldElem {
    ExprPtr a;
    ExprPtr b;
};

FieldElem fe_zero() { return FieldElem{zero(), zero()}; }
FieldElem fe_one() { return FieldElem{one(), zero()}; }

bool fe_is_zero(const FieldElem& x) {
    return eq(x.a, zero()) && eq(x.b, zero());
}

FieldElem fe_add(const FieldElem& x, const FieldElem& y) {
    return FieldElem{add(x.a, y.a), add(x.b, y.b)};
}

FieldElem fe_sub(const FieldElem& x, const FieldElem& y) {
    return FieldElem{sub(x.a, y.a), sub(x.b, y.b)};
}

FieldElem fe_neg(const FieldElem& x) {
    return FieldElem{sub(zero(), x.a), sub(zero(), x.b)};
}

FieldElem fe_mul(const FieldElem& x, const FieldElem& y,
                 const FieldCtx& ctx) {
    if (!ctx.quadratic) {
        return FieldElem{mul(x.a, y.a), zero()};
    }
    // lambda^2 = -B*lambda - C for the monic quadratic lambda^2+B*lambda+C.
    ExprPtr ac = mul(x.a, y.a);
    ExprPtr bd = mul(x.b, y.b);
    ExprPtr ad_bc = add(mul(x.a, y.b), mul(x.b, y.a));
    return FieldElem{sub(ac, mul(bd, ctx.C)),
                     sub(ad_bc, mul(bd, ctx.B))};
}

FieldElem fe_inv(const FieldElem& x, const FieldCtx& ctx) {
    if (!ctx.quadratic) {
        if (eq(x.a, zero())) {
            throw MatrixError("eigenvector: zero pivot in rational field");
        }
        return FieldElem{div(one(), x.a), zero()};
    }
    // Norm of a+b*lambda: (a+b*lambda)(a+b*(-B-lambda))
    //   = a^2 - a*b*B + b^2*C.
    ExprPtr norm = add(sub(mul(x.a, x.a), mul(mul(x.a, x.b), ctx.B)),
                       mul(mul(x.b, x.b), ctx.C));
    if (eq(norm, zero())) {
        throw MatrixError("eigenvector: singular pivot in quadratic field");
    }
    return FieldElem{div(sub(x.a, mul(x.b, ctx.B)), norm),
                     div(mul(negative_one(), x.b), norm)};
}

FieldElem fe_div(const FieldElem& x, const FieldElem& y,
                 const FieldCtx& ctx) {
    return fe_mul(x, fe_inv(y, ctx), ctx);
}

ExprPtr fe_to_expr(const FieldElem& x, const RootInfo& root) {
    if (!root.quadratic || eq(x.b, zero())) return x.a;
    ExprPtr constant_part = add(x.a, mul(x.b, root.p));
    ExprPtr sqrt_part = mul(x.b, root.s);
    return add(constant_part, sqrt_part);
}

ExprPtr rational_entry(const Matrix& M, std::size_t i, std::size_t j) {
    const ExprPtr& e = M(static_cast<std::ptrdiff_t>(i),
                         static_cast<std::ptrdiff_t>(j));
    if (!e->is_Rational()) {
        throw MatrixError(
            "eigenvectors: matrix entries must be exact rational numbers in "
            "this slice");
    }
    return e;
}

void primitive_normalize(std::vector<ExprPtr>* entries) {
    std::vector<PythonRational> values;
    values.reserve(entries->size());
    for (std::size_t i = 0; i < entries->size(); ++i) {
        const ExprPtr& e = (*entries)[i];
        if (!e->is_Rational()) return;
        try {
            values.push_back(expr_rat(e));
        } catch (const std::exception&) {
            return;
        }
    }
    long long lcm = 1;
    for (std::size_t i = 0; i < values.size(); ++i) {
        long long q = values[i].denominator();
        long long g = gcd_ll(lcm, q);
        if (lcm / g > LLONG_MAX / q) return;
        lcm = (lcm / g) * q;
    }
    long long g = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        long long p = values[i].numerator();
        long long factor = lcm / values[i].denominator();
        if (p > 0 && factor != 0 && p > LLONG_MAX / factor) return;
        if (p < 0 && factor != 0 && p < LLONG_MIN / factor) return;
        long long v = p * factor;
        if (v == LLONG_MIN) return;
        long long av = v < 0 ? -v : v;
        g = gcd_ll(g, av);
    }
    if (g == 0) return;
    ExprPtr divisor = Rational::make(g, lcm);
    for (std::size_t i = 0; i < entries->size(); ++i) {
        (*entries)[i] = div((*entries)[i], divisor);
    }
}

std::vector<Matrix> eigen_nullspace(const Matrix& M, const RootInfo& root) {
    std::size_t n = M.rows();
    FieldCtx ctx;
    ctx.quadratic = root.quadratic;
    ctx.B = root.B;
    ctx.C = root.C;

    std::vector<std::vector<FieldElem> > A(
        n, std::vector<FieldElem>(n, fe_zero()));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            ExprPtr entry = rational_entry(M, i, j);
            if (i != j) {
                A[i][j] = FieldElem{entry, zero()};
            } else if (root.quadratic) {
                // M - lambda*I with lambda represented as the formal field
                // generator 0 + 1*lambda.
                A[i][j] = FieldElem{entry, negative_one()};
            } else {
                A[i][j] = FieldElem{sub(entry, root.value), zero()};
            }
        }
    }

    std::vector<std::size_t> pivots;
    std::size_t row = 0;
    for (std::size_t col = 0; col < n && row < n; ++col) {
        std::size_t sel = row;
        while (sel < n && fe_is_zero(A[sel][col])) ++sel;
        if (sel == n) continue;
        if (sel != row) std::swap(A[sel], A[row]);
        FieldElem inverse = fe_inv(A[row][col], ctx);
        for (std::size_t j = col; j < n; ++j) {
            A[row][j] = fe_mul(A[row][j], inverse, ctx);
        }
        for (std::size_t i = 0; i < n; ++i) {
            if (i == row || fe_is_zero(A[i][col])) continue;
            FieldElem factor = A[i][col];
            for (std::size_t j = col; j < n; ++j) {
                A[i][j] =
                    fe_sub(A[i][j], fe_mul(factor, A[row][j], ctx));
            }
        }
        pivots.push_back(col);
        ++row;
    }

    std::vector<Matrix> basis;
    for (std::size_t free_col = 0; free_col < n; ++free_col) {
        if (std::find(pivots.begin(), pivots.end(), free_col) !=
            pivots.end()) {
            continue;
        }
        std::vector<FieldElem> vec(n, fe_zero());
        vec[free_col] = fe_one();
        for (std::size_t r = 0; r < pivots.size(); ++r) {
            vec[pivots[r]] = fe_neg(A[r][free_col]);
        }
        Matrix::FlatList flat;
        flat.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            flat.push_back(fe_to_expr(vec[i], root));
        }
        basis.push_back(Matrix(n, 1, flat));
    }
    return basis;
}

struct ComponentInternal {
    RootInfo root;
    std::vector<Matrix> basis;
};

std::vector<PythonRational> charpoly_coefficients(const Matrix& M) {
    if (!M.is_square()) throw NonSquareMatrixError();
    return faddeev_leverrier(M);
}

std::vector<RootInfo> charpoly_roots(const Matrix& M,
                                     bool error_when_incomplete) {
    return solve_charpoly_roots(charpoly_coefficients(M),
                                error_when_incomplete);
}

std::vector<ComponentInternal> compute_eigen_components(
    const Matrix& M, bool error_when_incomplete, bool primitive) {
    std::vector<ComponentInternal> out;
    std::vector<RootInfo> roots = charpoly_roots(M, error_when_incomplete);
    for (std::size_t i = 0; i < roots.size(); ++i) {
        ComponentInternal comp;
        comp.root = roots[i];
        comp.basis = eigen_nullspace(M, roots[i]);
        if (primitive) {
            for (std::size_t v = 0; v < comp.basis.size(); ++v) {
                std::vector<ExprPtr> entries(
                    comp.basis[v].flat().begin(), comp.basis[v].flat().end());
                primitive_normalize(&entries);
                comp.basis[v] = Matrix(comp.basis[v].rows(),
                                       comp.basis[v].cols(), entries);
            }
        }
        out.push_back(comp);
    }
    return out;
}

bool expr_contains_symbol_name(const ExprPtr& e, const std::string& name) {
    if (!e) return false;
    if (e->is_Symbol() &&
        static_cast<const Symbol*>(e.get())->name() == name) {
        return true;
    }
    const std::vector<ExprPtr>& args = e->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (expr_contains_symbol_name(args[i], name)) return true;
    }
    return false;
}

std::string matrix_str_for_error(const Matrix& M) {
    if (M.rows() == 0 || M.cols() == 0) {
        return "Matrix(" + std::to_string(M.rows()) + ", " +
               std::to_string(M.cols()) + ", [])";
    }
    std::string out = "Matrix([";
    for (std::size_t i = 0; i < M.rows(); ++i) {
        if (i != 0) out += ", ";
        out += "[";
        for (std::size_t j = 0; j < M.cols(); ++j) {
            if (j != 0) out += ", ";
            out += printing::sstr(M(static_cast<std::ptrdiff_t>(i),
                                    static_cast<std::ptrdiff_t>(j)));
        }
        out += "]";
    }
    out += "])";
    return out;
}

ExprPtr unique_lambda_symbol(const Matrix& M, const std::string& requested) {
    std::string name = requested;
    bool clash = true;
    while (clash) {
        clash = false;
        for (std::size_t i = 0; i < M.size(); ++i) {
            if (expr_contains_symbol_name(M.flat()[i], name)) {
                clash = true;
                break;
            }
        }
        if (clash) name = "_" + name;
    }
    return Symbol::make(name);
}

}  // namespace

Matrix::Matrix() : rows_(0), cols_(0), data_() {}

Matrix::Matrix(const FlatList& flat) : rows_(0), cols_(0), data_(flat) {
    require_nonnull_elements(data_, "Matrix: null element");
    if (data_.empty()) {
        rows_ = 0;
        cols_ = 0;
    } else {
        rows_ = data_.size();
        cols_ = 1;
    }
}

Matrix::Matrix(std::size_t rows, std::size_t cols, const FlatList& flat)
    : rows_(rows), cols_(cols), data_(flat) {
    const std::size_t total = checked_flat_size(rows_, cols_);
    if (total != data_.size()) {
        throw std::invalid_argument(
            "List length should be equal to rows*columns");
    }
    require_nonnull_elements(data_, "Matrix: null element");
}

Matrix::Matrix(const RowList& rows) : rows_(0), cols_(0), data_() {
    if (rows.empty()) return;
    rows_ = rows.size();
    cols_ = rows[0].size();
    checked_flat_size(rows_, cols_);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].size() != cols_) {
            throw std::invalid_argument("mismatched dimensions");
        }
        require_nonnull_elements(rows[i], "Matrix: null element");
        data_.insert(data_.end(), rows[i].begin(), rows[i].end());
    }
}

Matrix Matrix::zeros(std::size_t rows, std::size_t cols) {
    const std::size_t total = checked_flat_size(rows, cols);
    FlatList data;
    data.reserve(total);
    for (std::size_t i = 0; i < total; ++i) data.push_back(zero());
    return Matrix(rows, cols, data);
}

Matrix Matrix::ones(std::size_t rows, std::size_t cols) {
    const std::size_t total = checked_flat_size(rows, cols);
    FlatList data;
    data.reserve(total);
    for (std::size_t i = 0; i < total; ++i) data.push_back(one());
    return Matrix(rows, cols, data);
}

Matrix Matrix::eye(std::size_t n) { return eye(n, n); }

Matrix Matrix::eye(std::size_t rows, std::size_t cols) {
    Matrix result = zeros(rows, cols);
    std::size_t diagonal = std::min(rows, cols);
    for (std::size_t i = 0; i < diagonal; ++i) {
        result.data_[i * cols + i] = one();
    }
    return result;
}

Matrix Matrix::diag(const FlatList& diagonal) {
    require_nonnull_elements(diagonal, "Matrix::diag: null element");
    Matrix result = zeros(diagonal.size(), diagonal.size());
    for (std::size_t i = 0; i < diagonal.size(); ++i) {
        result.data_[i * diagonal.size() + i] = diagonal[i];
    }
    return result;
}

Matrix::RowList Matrix::tolist() const {
    RowList out;
    out.reserve(rows_);
    for (std::size_t i = 0; i < rows_; ++i) {
        FlatList row_data(data_.begin() + i * cols_,
                          data_.begin() + (i + 1) * cols_);
        out.push_back(row_data);
    }
    return out;
}

const ExprPtr& Matrix::operator()(std::ptrdiff_t i, std::ptrdiff_t j) const {
    std::size_t ri = normalize_index(static_cast<long long>(i), rows_);
    std::size_t cj = normalize_index(static_cast<long long>(j), cols_);
    return data_[ri * cols_ + cj];
}

Matrix::ElementRef Matrix::operator()(std::ptrdiff_t i, std::ptrdiff_t j) {
    std::size_t ri = normalize_index(static_cast<long long>(i), rows_);
    std::size_t cj = normalize_index(static_cast<long long>(j), cols_);
    return ElementRef(data_[ri * cols_ + cj]);
}

const ExprPtr& Matrix::operator[](std::ptrdiff_t index) const {
    return data_[normalize_flat_index(static_cast<long long>(index),
                                      data_.size())];
}

Matrix::ElementRef Matrix::operator[](std::ptrdiff_t index) {
    return ElementRef(data_[normalize_flat_index(static_cast<long long>(index),
                                                 data_.size())]);
}

void Matrix::set(std::ptrdiff_t i, std::ptrdiff_t j, const ExprPtr& value) {
    if (!value) throw MatrixError("Matrix::set: null value");
    (*this)(i, j) = value;
}

Matrix Matrix::row(std::ptrdiff_t i) const {
    std::size_t ri = normalize_index(static_cast<long long>(i), rows_);
    FlatList out;
    out.reserve(cols_);
    for (std::size_t j = 0; j < cols_; ++j) {
        out.push_back(data_[ri * cols_ + j]);
    }
    return Matrix(1, cols_, out);
}

Matrix Matrix::col(std::ptrdiff_t j) const {
    std::size_t cj = normalize_index(static_cast<long long>(j), cols_);
    FlatList out;
    out.reserve(rows_);
    for (std::size_t i = 0; i < rows_; ++i) {
        out.push_back(data_[i * cols_ + cj]);
    }
    return Matrix(rows_, 1, out);
}

Matrix Matrix::extract(const std::vector<std::ptrdiff_t>& rows_list,
                       const std::vector<std::ptrdiff_t>& cols_list) const {
    const std::size_t total =
        checked_flat_size(rows_list.size(), cols_list.size());
    FlatList out;
    out.reserve(total);
    for (std::size_t r = 0; r < rows_list.size(); ++r) {
        std::size_t ri =
            normalize_index(static_cast<long long>(rows_list[r]), rows_);
        for (std::size_t c = 0; c < cols_list.size(); ++c) {
            std::size_t cj =
                normalize_index(static_cast<long long>(cols_list[c]), cols_);
            out.push_back(data_[ri * cols_ + cj]);
        }
    }
    return Matrix(rows_list.size(), cols_list.size(), out);
}

Matrix Matrix::reshape(std::size_t rows, std::size_t cols) const {
    const std::size_t target = checked_flat_size(rows, cols);
    if (target != data_.size()) {
        throw std::invalid_argument("Invalid reshape parameters " +
                                    std::to_string(rows) + " " +
                                    std::to_string(cols));
    }
    return Matrix(rows, cols, data_);
}

Matrix Matrix::transpose() const {
    FlatList out;
    out.reserve(data_.size());
    for (std::size_t j = 0; j < cols_; ++j) {
        for (std::size_t i = 0; i < rows_; ++i) {
            out.push_back(data_[i * cols_ + j]);
        }
    }
    return Matrix(cols_, rows_, out);
}

Matrix Matrix::applyfunc(
    const std::function<ExprPtr(const ExprPtr&)>& f) const {
    FlatList out;
    out.reserve(data_.size());
    for (std::size_t i = 0; i < data_.size(); ++i) {
        ExprPtr value = f(data_[i]);
        if (!value) throw MatrixError("Matrix::applyfunc: null result");
        out.push_back(value);
    }
    return Matrix(rows_, cols_, out);
}

ExprPtr Matrix::trace() const {
    if (rows_ != cols_) throw NonSquareMatrixError();
    FlatList diagonal;
    diagonal.reserve(rows_);
    for (std::size_t i = 0; i < rows_; ++i) {
        diagonal.push_back(data_[i * cols_ + i]);
    }
    return add(diagonal);
}

Matrix Matrix::multiply_elementwise(const Matrix& other) const {
    if (shape() != other.shape()) {
        throw ShapeError("Matrix shapes must agree " +
                         shape_string(rows_, cols_) + " != " +
                         shape_string(other.rows_, other.cols_));
    }
    FlatList out;
    out.reserve(data_.size());
    for (std::size_t i = 0; i < data_.size(); ++i) {
        out.push_back(mul(data_[i], other.data_[i]));
    }
    return Matrix(rows_, cols_, out);
}

Matrix Matrix::pow(long long exponent) const {
    if (rows_ != cols_) throw NonSquareMatrixError();
    if (exponent < 0) {
        if (exponent == LLONG_MIN) {
            throw MatrixError("matrix exponent is too large for this slice");
        }
        return pow_recursive_dotprodsimp(
            inv(), static_cast<unsigned long long>(-exponent));
    }
    if (exponent == 0) return eye(rows_);
    if (exponent == 1) return *this;
    return pow_recursive_dotprodsimp(*this,
                                     static_cast<unsigned long long>(exponent));
}

Matrix Matrix::pow(const ExprPtr& exponent) const {
    if (!exponent) throw std::invalid_argument("null matrix exponent");
    if (exponent->is_Integer()) {
        const Rational& r = static_cast<const Rational&>(*exponent);
        const auto& p = r.data().p;
        if (p < std::numeric_limits<long long>::min() ||
            p > std::numeric_limits<long long>::max()) {
            throw MatrixError("matrix exponent is too large for this slice");
        }
        return pow(p.convert_to<long long>());
    }
    throw MatrixError(
        "non-integer matrix powers are not in the matrices basic slice");
}

ExprPtr Matrix::det(const std::string& method) const {
    std::string normalized = method;
    if (!is_recognized_det_method(&normalized)) {
        throw std::invalid_argument("Determinant method '" + normalized +
                                    "' unrecognized");
    }
    if (rows_ != cols_) throw NonSquareMatrixError();
    if (rows_ == 0) return one();
    if (rows_ == 1) return data_[0];
    if (rows_ == 2) {
        ExprPtr m = sub(mul((*this)(0, 0), (*this)(1, 1)),
                        mul((*this)(0, 1), (*this)(1, 0)));
        return dotprodsimp_entry(m);
    }
    if (rows_ == 3) {
        ExprPtr term1 = mul({(*this)(0, 0), (*this)(1, 1), (*this)(2, 2)});
        ExprPtr term2 = mul({(*this)(0, 1), (*this)(1, 2), (*this)(2, 0)});
        ExprPtr term3 = mul({(*this)(0, 2), (*this)(1, 0), (*this)(2, 1)});
        ExprPtr term4 = mul({(*this)(0, 2), (*this)(1, 1), (*this)(2, 0)});
        ExprPtr term5 = mul({(*this)(0, 0), (*this)(1, 2), (*this)(2, 1)});
        ExprPtr term6 = mul({(*this)(0, 1), (*this)(1, 0), (*this)(2, 2)});
        ExprPtr m = add(add(term1, term2), term3);
        m = sub(sub(sub(m, term4), term5), term6);
        return dotprodsimp_entry(m);
    }
    return determinant_bareiss(*this);
}

Matrix Matrix::minor_submatrix(std::ptrdiff_t i, std::ptrdiff_t j) const {
    long long ri = static_cast<long long>(i);
    long long cj = static_cast<long long>(j);
    if (ri < 0) ri += static_cast<long long>(rows_);
    if (cj < 0) cj += static_cast<long long>(cols_);
    if (ri < 0 || ri >= static_cast<long long>(rows_) || cj < 0 ||
        cj >= static_cast<long long>(cols_)) {
        throw std::invalid_argument(
            "`i` and `j` must satisfy 0 <= i < ``M.rows`` (" +
            std::to_string(rows_) + ")and 0 <= j < ``M.cols`` (" +
            std::to_string(cols_) + ").");
    }
    std::vector<std::ptrdiff_t> rows_list;
    for (std::size_t r = 0; r < rows_; ++r) {
        if (static_cast<long long>(r) != ri)
            rows_list.push_back(static_cast<std::ptrdiff_t>(r));
    }
    std::vector<std::ptrdiff_t> cols_list;
    for (std::size_t c = 0; c < cols_; ++c) {
        if (static_cast<long long>(c) != cj)
            cols_list.push_back(static_cast<std::ptrdiff_t>(c));
    }
    return extract(rows_list, cols_list);
}

ExprPtr Matrix::minor(std::ptrdiff_t i, std::ptrdiff_t j,
                      const std::string& method) const {
    if (!is_square()) throw NonSquareMatrixError();
    return minor_submatrix(i, j).det(method);
}

ExprPtr Matrix::cofactor(std::ptrdiff_t i, std::ptrdiff_t j,
                         const std::string& method) const {
    if (!is_square() || rows_ < 1) throw NonSquareMatrixError();
    ExprPtr m = minor(i, j, method);
    if ((static_cast<long long>(i) + static_cast<long long>(j)) % 2 != 0) {
        return mul(negative_one(), m);
    }
    return m;
}

Matrix Matrix::cofactor_matrix(const std::string& method) const {
    if (!is_square()) throw NonSquareMatrixError();
    FlatList out;
    out.reserve(data_.size());
    for (std::size_t i = 0; i < rows_; ++i) {
        for (std::size_t j = 0; j < cols_; ++j) {
            out.push_back(cofactor(static_cast<std::ptrdiff_t>(i),
                                   static_cast<std::ptrdiff_t>(j), method));
        }
    }
    return Matrix(rows_, cols_, out);
}

Matrix Matrix::adjugate(const std::string& method) const {
    return cofactor_matrix(method).transpose();
}

Matrix Matrix::inverse_ADJ() const {
    if (!is_square()) {
        throw NonSquareMatrixError("A Matrix must be square to invert.");
    }
    ExprPtr d = det();
    if (ask(d, "zero") == Tri_True) {
        throw NonInvertibleMatrixError("Matrix det == 0; not invertible.");
    }
    return adjugate() / d;
}

Matrix Matrix::inv() const { return inverse_ADJ(); }

ExprPtr Matrix::charpoly_expr(const std::string& symbol_name) const {
    if (!is_square()) throw NonSquareMatrixError();
    ExprPtr lam = unique_lambda_symbol(*this, symbol_name);
    if (rows_ == 0) return one();
    bool all_rational = true;
    for (std::size_t i = 0; i < data_.size(); ++i) {
        if (!data_[i]->is_Rational()) {
            all_rational = false;
            break;
        }
    }
    if (all_rational) {
        std::vector<PythonRational> coeff = faddeev_leverrier(*this);
        ExprPtr result = zero();
        for (std::size_t k = 0; k < coeff.size(); ++k) {
            if (coeff[k] == 0) continue;
            ExprPtr term = mul(
                rat_expr(coeff[k]),
                symcpp::pow(lam, Integer::make(static_cast<long long>(rows_ - k))));
            result = add(result, term);
        }
        return result;
    }
    if (rows_ == 1) return sub(lam, data_[0]);
    if (rows_ == 2) {
        ExprPtr tr = expand_mul(add((*this)(0, 0), (*this)(1, 1)));
        ExprPtr determinant = expand_mul(
            sub(mul((*this)(0, 0), (*this)(1, 1)),
                mul((*this)(0, 1), (*this)(1, 0))));
        ExprPtr neg_tr = sub(zero(), tr);
        return add(add(symcpp::pow(lam, Integer::make(2)), mul(neg_tr, lam)),
                   determinant);
    }
    throw MatrixError(
        "charpoly: symbolic matrices larger than 2x2 are not supported in "
        "this slice");
}

Eigenvalues Matrix::eigenvals(bool error_when_incomplete) const {
    if (!is_square()) {
        throw NonSquareMatrixError(matrix_str_for_error(*this) +
                                   " must be a square matrix.");
    }
    Eigenvalues out;
    if (rows_ == 0) return out;
    std::vector<RootInfo> roots = charpoly_roots(*this, error_when_incomplete);
    out.reserve(roots.size());
    for (std::size_t i = 0; i < roots.size(); ++i) {
        out.push_back(std::make_pair(roots[i].value, roots[i].multiplicity));
    }
    return out;
}

EigenvectList Matrix::eigenvects(bool error_when_incomplete) const {
    if (!is_square()) throw NonSquareMatrixError("not square");
    std::vector<ComponentInternal> comps =
        compute_eigen_components(*this, error_when_incomplete, false);
    EigenvectList out;
    out.reserve(comps.size());
    for (std::size_t i = 0; i < comps.size(); ++i) {
        Eigenvect eig;
        eig.value = comps[i].root.value;
        eig.multiplicity = comps[i].root.multiplicity;
        eig.basis = comps[i].basis;
        out.push_back(eig);
    }
    return out;
}

bool Matrix::is_diagonalizable(bool reals_only) const {
    if (!is_square()) return false;
    std::vector<ComponentInternal> comps =
        compute_eigen_components(*this, true, false);
    for (std::size_t i = 0; i < comps.size(); ++i) {
        if (reals_only && !comps[i].root.real) return false;
        if (static_cast<int>(comps[i].basis.size()) !=
            comps[i].root.multiplicity) {
            return false;
        }
    }
    return true;
}

std::pair<Matrix, Matrix> Matrix::diagonalize(bool reals_only) const {
    if (!is_square()) throw NonSquareMatrixError();
    std::vector<ComponentInternal> comps =
        compute_eigen_components(*this, true, true);
    for (std::size_t i = 0; i < comps.size(); ++i) {
        if (reals_only && !comps[i].root.real) {
            throw MatrixError("Matrix is not diagonalizable");
        }
        if (static_cast<int>(comps[i].basis.size()) !=
            comps[i].root.multiplicity) {
            throw MatrixError("Matrix is not diagonalizable");
        }
    }
    Matrix P = Matrix::zeros(rows_, rows_);
    Matrix D = Matrix::zeros(rows_, rows_);
    std::size_t col = 0;
    for (std::size_t c = 0; c < comps.size(); ++c) {
        for (std::size_t b = 0; b < comps[c].basis.size(); ++b) {
            const Matrix& vec = comps[c].basis[b];
            for (std::size_t r = 0; r < rows_; ++r) {
                P(static_cast<std::ptrdiff_t>(r),
                  static_cast<std::ptrdiff_t>(col)) =
                    vec(static_cast<std::ptrdiff_t>(r), 0);
            }
            D(static_cast<std::ptrdiff_t>(col),
              static_cast<std::ptrdiff_t>(col)) = comps[c].root.value;
            ++col;
        }
    }
    return std::make_pair(P, D);
}

bool Matrix::same_shape_and_entries(const Matrix& other) const {
    if (rows_ != other.rows_ || cols_ != other.cols_) return false;
    for (std::size_t i = 0; i < data_.size(); ++i) {
        if (!eq(data_[i], other.data_[i])) return false;
    }
    return true;
}

bool Matrix::equals(const Matrix& other) const {
    if (rows_ != other.rows_ || cols_ != other.cols_) return false;
    for (std::size_t i = 0; i < data_.size(); ++i) {
        if (eq(data_[i], other.data_[i])) continue;
        try {
            ExprPtr difference = simplify(sub(data_[i], other.data_[i]));
            if (!eq(difference, zero())) return false;
        } catch (const std::exception&) {
            return false;
        }
    }
    return true;
}

bool Matrix::is_zero_matrix() const {
    for (std::size_t i = 0; i < data_.size(); ++i) {
        if (!eq(data_[i], zero())) return false;
    }
    return true;
}

Matrix operator+(const Matrix& a, const Matrix& b) {
    if (a.shape() != b.shape()) {
        throw ShapeError("Matrix size mismatch: " +
                         shape_string(a.rows(), a.cols()) + " + " +
                         shape_string(b.rows(), b.cols()) + ".");
    }
    Matrix::FlatList out;
    out.reserve(a.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        out.push_back(add(a.flat()[i], b.flat()[i]));
    }
    return Matrix(a.rows(), a.cols(), out);
}

Matrix operator-(const Matrix& a, const Matrix& b) {
    // MatrixBase.__sub__ is implemented as self + (-other), so a mismatch
    // reports the upstream "+" wording.
    return a + (-b);
}

Matrix operator-(const Matrix& a) {
    Matrix::FlatList out;
    out.reserve(a.size());
    ExprPtr minus_one = Integer::make(-1);
    for (std::size_t i = 0; i < a.size(); ++i) {
        out.push_back(mul(a.flat()[i], minus_one));
    }
    return Matrix(a.rows(), a.cols(), out);
}

Matrix operator*(const Matrix& a, const Matrix& b) {
    if (a.cols() != b.rows()) {
        throw ShapeError("Matrix size mismatch: " +
                         shape_string(a.rows(), a.cols()) + " * " +
                         shape_string(b.rows(), b.cols()) + ".");
    }
    Matrix::FlatList out;
    out.reserve(a.rows() * b.cols());
    for (std::size_t i = 0; i < a.rows(); ++i) {
        for (std::size_t j = 0; j < b.cols(); ++j) {
            Matrix::FlatList terms;
            terms.reserve(a.cols());
            for (std::size_t k = 0; k < a.cols(); ++k) {
                terms.push_back(
                    mul(a(i, k), b(k, j)));
            }
            out.push_back(add(terms));
        }
    }
    return Matrix(a.rows(), b.cols(), out);
}

Matrix operator*(const Matrix& a, const ExprPtr& scalar) {
    if (!scalar) {
        throw MatrixError("Matrix scalar multiplication: null scalar");
    }
    Matrix::FlatList out;
    out.reserve(a.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        out.push_back(mul(a.flat()[i], scalar));
    }
    return Matrix(a.rows(), a.cols(), out);
}

Matrix operator*(const ExprPtr& scalar, const Matrix& a) {
    return a * scalar;
}

Matrix operator/(const Matrix& a, const ExprPtr& scalar) {
    // MatrixBase.__truediv__: self * (self.one / other)
    if (!scalar) {
        throw MatrixError("Matrix scalar division: null scalar");
    }
    return a * div(one(), scalar);
}

bool operator==(const Matrix& a, const Matrix& b) {
    return a.same_shape_and_entries(b);
}

bool operator!=(const Matrix& a, const Matrix& b) { return !(a == b); }

}  // namespace symcpp
