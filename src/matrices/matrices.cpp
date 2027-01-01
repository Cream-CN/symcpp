// SymC++ matrices/matrices.cpp
// Port of the first explicit dense matrix slice of sympy/matrices
// (matrixbase.py, repmatrix.py, dense.py; frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/matrices/matrices.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <exception>
#include <stdexcept>
#include <string>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/polys/polytools.hpp"
#include "symcpp/simplify/simplify.hpp"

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
        try {
            long long exponent = std::stoll(r.p_str());
            if (exponent < 0) {
                if (exponent == LLONG_MIN) {
                    numer->push_back(e);
                } else {
                    denom->push_back(pow(e->args()[0], Integer::make(-exponent)));
                }
                return;
            }
        } catch (const std::exception&) {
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

Matrix::Matrix() : rows_(0), cols_(0), data_() {}

Matrix::Matrix(const FlatList& flat) : rows_(0), cols_(0), data_(flat) {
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
    if (rows_ * cols_ != data_.size()) {
        throw std::invalid_argument(
            "List length should be equal to rows*columns");
    }
}

Matrix::Matrix(const RowList& rows) : rows_(0), cols_(0), data_() {
    if (rows.empty()) return;
    rows_ = rows.size();
    cols_ = rows[0].size();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].size() != cols_) {
            throw std::invalid_argument("mismatched dimensions");
        }
        data_.insert(data_.end(), rows[i].begin(), rows[i].end());
    }
}

Matrix Matrix::zeros(std::size_t rows, std::size_t cols) {
    FlatList data;
    data.reserve(rows * cols);
    for (std::size_t i = 0; i < rows * cols; ++i) data.push_back(zero());
    return Matrix(rows, cols, data);
}

Matrix Matrix::ones(std::size_t rows, std::size_t cols) {
    FlatList data;
    data.reserve(rows * cols);
    for (std::size_t i = 0; i < rows * cols; ++i) data.push_back(one());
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

ExprPtr& Matrix::operator()(std::ptrdiff_t i, std::ptrdiff_t j) {
    std::size_t ri = normalize_index(static_cast<long long>(i), rows_);
    std::size_t cj = normalize_index(static_cast<long long>(j), cols_);
    return data_[ri * cols_ + cj];
}

const ExprPtr& Matrix::operator[](std::ptrdiff_t index) const {
    return data_[normalize_flat_index(static_cast<long long>(index),
                                      data_.size())];
}

ExprPtr& Matrix::operator[](std::ptrdiff_t index) {
    return data_[normalize_flat_index(static_cast<long long>(index),
                                      data_.size())];
}

void Matrix::set(std::ptrdiff_t i, std::ptrdiff_t j, const ExprPtr& value) {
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
    FlatList out;
    out.reserve(rows_list.size() * cols_list.size());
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
    if (rows * cols != rows_ * cols_) {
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
    for (std::size_t i = 0; i < data_.size(); ++i) out.push_back(f(data_[i]));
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
        try {
            return pow(static_cast<long long>(std::stoll(r.p_str())));
        } catch (const std::out_of_range&) {
            throw MatrixError("matrix exponent is too large for this slice");
        } catch (const std::invalid_argument&) {
            throw MatrixError("matrix exponent is not an integer");
        }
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
    return a * div(one(), scalar);
}

bool operator==(const Matrix& a, const Matrix& b) {
    return a.same_shape_and_entries(b);
}

bool operator!=(const Matrix& a, const Matrix& b) { return !(a == b); }

}  // namespace symcpp
