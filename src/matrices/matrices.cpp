// SymC++ matrices/matrices.cpp
// Port of the first explicit dense matrix slice of sympy/matrices
// (matrixbase.py, repmatrix.py, dense.py; frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
#include "symcpp/matrices/matrices.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <string>

#include "symcpp/core/add.hpp"
#include "symcpp/core/expand.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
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

}  // namespace


ExprPtr dotprodsimp_entry(const ExprPtr& e) {
    // simpy/simplify/simplify.py::dotprodsimp first expands the expression
    // with mul=True, multinomial=True and the other hints disabled.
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
        if (!eq(expanded, e)) return expanded;
    }
    return e;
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
        throw MatrixError(
            "negative matrix powers are not in the matrices basic slice");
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
