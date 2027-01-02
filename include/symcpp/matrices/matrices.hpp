// SymC++ matrices/matrices.hpp
// Port of the first explicit dense matrix slice of sympy/matrices
// (matrixbase.py, repmatrix.py, dense.py; frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// This slice implements MutableDenseMatrix / Matrix: construction from row
// lists or (rows, cols, flat) storage, zeros/ones/eye/diag, shape and Python
// style indexing, mutable element assignment, equality, basic arithmetic,
// matrix multiplication, Hadamard product, integer nonnegative powers,
// trace/transpose, row/col/extract/reshape and applyfunc.  See
// docs/symcpp-mapping.md for the exact boundaries (determinant/inverse,
// symbolic MatrixExpr, immutable matrices, slicing syntax and parser
// constructor are later slices).
#ifndef SYMCPP_MATRICES_MATRICES_HPP
#define SYMCPP_MATRICES_MATRICES_HPP

#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/basic.hpp"
#include "symcpp/matrices/exceptions.hpp"

namespace symcpp {

struct Eigenvect;

typedef std::vector<std::pair<ExprPtr, int> > Eigenvalues;
typedef std::vector<Eigenvect> EigenvectList;

class Matrix {
public:
    typedef std::vector<ExprPtr> FlatList;
    typedef std::vector<FlatList> RowList;

    // Matrix() and Matrix([]): 0 x 0.
    Matrix();
    // Matrix(flat): a column matrix when non-empty, 0 x 0 when empty.
    explicit Matrix(const FlatList& flat);
    // Matrix(rows, cols, flat).
    Matrix(std::size_t rows, std::size_t cols, const FlatList& flat);
    // Matrix([[row], [row], ...]); empty outer list gives 0 x 0.
    explicit Matrix(const RowList& rows);

    // SymPy classmethod constructors.
    static Matrix zeros(std::size_t rows, std::size_t cols);
    static Matrix ones(std::size_t rows, std::size_t cols);
    static Matrix eye(std::size_t n);
    static Matrix eye(std::size_t rows, std::size_t cols);
    static Matrix diag(const FlatList& diagonal);

    // MatrixShaping methods implemented in this slice.
    std::size_t rows() const { return rows_; }
    std::size_t cols() const { return cols_; }
    std::pair<std::size_t, std::size_t> shape() const {
        return std::make_pair(rows_, cols_);
    }
    std::size_t size() const { return data_.size(); }
    bool empty() const { return data_.empty(); }
    bool is_square() const { return rows_ == cols_; }

    const FlatList& flat() const { return data_; }
    RowList tolist() const;

    // Python-style indexing with negative indices; i/j are adjusted by the
    // matrix dimensions.  Out-of-range raises std::out_of_range with the
    // upstream IndexError wording.
    const ExprPtr& operator()(std::ptrdiff_t i, std::ptrdiff_t j) const;
    const ExprPtr& operator[](std::ptrdiff_t index) const;

    // Mutable element proxy: writes reject a null ExprPtr so a Matrix can
    // never be corrupted into holding an unprintable/invalid element.
    class ElementRef {
    public:
        explicit ElementRef(ExprPtr& ref) : ref_(ref) {}
        ElementRef& operator=(const ExprPtr& value) {
            if (!value) throw MatrixError("Matrix element cannot be null");
            ref_ = value;
            return *this;
        }
        ElementRef& operator=(const ElementRef& other) {
            return *this = other.ref_;
        }
        // Read-only access only: exposing ExprPtr& or ExprPtr* would let
        // callers bypass the null check and corrupt the matrix.
        operator const ExprPtr&() const { return ref_; }
        const ExprPtr* operator->() const { return &ref_; }
        const ExprPtr& get() const { return ref_; }
    private:
        ExprPtr& ref_;
    };
    ElementRef operator()(std::ptrdiff_t i, std::ptrdiff_t j);
    ElementRef operator[](std::ptrdiff_t index);

    // Matrix.__setitem__ for a single element.
    void set(std::ptrdiff_t i, std::ptrdiff_t j, const ExprPtr& value);

    Matrix copy() const { return *this; }

    // Shaping.
    Matrix row(std::ptrdiff_t i) const;
    Matrix col(std::ptrdiff_t j) const;
    Matrix extract(const std::vector<std::ptrdiff_t>& rows_list,
                   const std::vector<std::ptrdiff_t>& cols_list) const;
    Matrix reshape(std::size_t rows, std::size_t cols) const;
    Matrix transpose() const;
    Matrix T() const { return transpose(); }

    // Operations.
    Matrix applyfunc(const std::function<ExprPtr(const ExprPtr&)>& f) const;
    ExprPtr trace() const;
    Matrix multiply_elementwise(const Matrix& other) const;
    Matrix pow(long long exponent) const;
    Matrix pow(const ExprPtr& exponent) const;

    // Determinant, adjugate, cofactors and inverse (sympy/matrices/
    // determinant.py and inverse.py).  det() uses the hard-coded 0x0..3x3
    // formulas and Bareiss' fraction-free algorithm for larger matrices
    // (upstream default method "bareiss"); method names accepted by upstream
    // det() are validated here and routed through the same computation.
    ExprPtr det(const std::string& method = "bareiss") const;
    Matrix adjugate(const std::string& method = "berkowitz") const;
    Matrix cofactor_matrix(const std::string& method = "berkowitz") const;
    ExprPtr cofactor(std::ptrdiff_t i, std::ptrdiff_t j,
                     const std::string& method = "berkowitz") const;
    ExprPtr minor(std::ptrdiff_t i, std::ptrdiff_t j,
                  const std::string& method = "berkowitz") const;
    Matrix minor_submatrix(std::ptrdiff_t i, std::ptrdiff_t j) const;
    // Default dense inverse (upstream falls back to the adjugate/determinant
    // result for the exact/symbolic matrices representable in this slice).
    Matrix inv() const;
    Matrix inverse_ADJ() const;

    // Characteristic polynomial, eigenvalues/eigenvectors and
    // diagonalization (sympy/matrices/eigen.py and determinant.py::_charpoly).
    // charpoly_expr() returns the characteristic polynomial det(lambda*I - M)
    // as an Expr; the exact rational matrices supported here use
    // Faddeev-LeVerrier, 1x1/2x2 symbolic matrices use the trace/det formula.
    ExprPtr charpoly_expr(const std::string& symbol_name = "lambda") const;
    // eigenvals(): distinct eigenvalues with multiplicities sorted by
    // default_sort_key.  eigenvects(): eigenvalue, algebraic multiplicity and
    // an eigenspace basis (sorted by default_sort_key).  The current slice
    // supports exact rational matrices whose characteristic polynomial
    // factors into rational linear factors and at most one irreducible
    // quadratic; see docs/symcpp-mapping.md.
    Eigenvalues eigenvals(bool error_when_incomplete = true) const;
    EigenvectList eigenvects(bool error_when_incomplete = true) const;
    bool is_diagonalizable(bool reals_only = false) const;
    std::pair<Matrix, Matrix> diagonalize(bool reals_only = false) const;

    // Structural equality (Matrix.__eq__): shape and element equality.
    bool same_shape_and_entries(const Matrix& other) const;
    // Matrix.equals(): compare elements by proving their difference is zero
    // through simplify() where structural equality fails.
    bool equals(const Matrix& other) const;

    // Scalar predicates.
    bool is_zero_matrix() const;

private:
    std::size_t rows_;
    std::size_t cols_;
    FlatList data_;
};

struct Eigenvect {
    ExprPtr value;
    int multiplicity;
    std::vector<Matrix> basis;
};

typedef Matrix MutableDenseMatrix;

Matrix operator+(const Matrix& a, const Matrix& b);
Matrix operator-(const Matrix& a, const Matrix& b);
Matrix operator-(const Matrix& a);
Matrix operator*(const Matrix& a, const Matrix& b);
Matrix operator*(const Matrix& a, const ExprPtr& scalar);
Matrix operator*(const ExprPtr& scalar, const Matrix& a);
Matrix operator/(const Matrix& a, const ExprPtr& scalar);
bool operator==(const Matrix& a, const Matrix& b);
bool operator!=(const Matrix& a, const Matrix& b);

}  // namespace symcpp

#endif  // SYMCPP_MATRICES_MATRICES_HPP
