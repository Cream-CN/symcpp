// SymC++ tests/matrices/matrices_basic_api_test.cpp
// Direct API checks for the explicit dense Matrix basic slice.
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

#include "symcpp/core/add.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/matrices/exceptions.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/latex.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

using namespace symcpp;

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool cond, const std::string& what) {
    ++g_checks;
    if (!cond) {
        ++g_failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

ExprPtr P(const std::string& s) { return parsing::parse_expr(s); }
Matrix M(const Matrix::RowList& rows) { return Matrix(rows); }
std::string SS(const Matrix& m) { return printing::sstr(m); }
std::string SR(const Matrix& m) { return printing::srepr(m); }
std::string LX(const Matrix& m) { return printing::latex(m); }

template <typename Exception, typename Fn>
bool throws(Fn fn) {
    try {
        fn();
    } catch (const Exception&) {
        return true;
    } catch (...) {
    }
    return false;
}

void test_construction_and_shape() {
    Matrix empty;
    check(empty.rows() == 0 && empty.cols() == 0 && empty.empty(),
          "default matrix 0x0");
    check(Matrix(Matrix::FlatList()).empty(), "empty flat matrix 0x0");

    Matrix col(Matrix::FlatList{P("1"), P("2"), P("3")});
    check(col.shape().first == 3 && col.shape().second == 1,
          "flat constructor gives column");
    check(SS(col) == "Matrix([\n[1],\n[2],\n[3]])",
          "flat column sstr");

    Matrix rect(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"), P("4"),
                                       P("5"), P("6")});
    check(rect.shape().first == 2 && rect.shape().second == 3,
          "explicit rows/cols");
    check(rect.size() == 6 && !rect.empty() && !rect.is_square(),
          "size/empty/is_square");
    check(SS(rect) == "Matrix([\n[1, 2, 3],\n[4, 5, 6]])", "rect sstr");
    check(SR(rect) ==
              "MutableDenseMatrix([[Integer(1), Integer(2), Integer(3)], "
              "[Integer(4), Integer(5), Integer(6)]])",
          "rect srepr");
    check(LX(M({{P("x"), P("y")}, {P("1"), P("2")}})) ==
              "\\left[\\begin{matrix}x & y\\\\1 & 2\\end{matrix}\\right]",
          "latex matrix");

    check(Matrix::zeros(0, 3).shape() == std::make_pair(std::size_t(0), std::size_t(3)),
          "zeros 0x3 retains shape");
    check(SR(Matrix::zeros(0, 3)) == "MutableDenseMatrix(0, 3, [])",
          "zeros 0x3 srepr");
    check(Matrix::ones(2, 2).flat().size() == 4, "ones size");
    check(SS(Matrix::eye(2, 3)) ==
              "Matrix([\n[1, 0, 0],\n[0, 1, 0]])",
          "eye rectangular");
    check(SS(Matrix::diag({P("a"), P("b")})) ==
              "Matrix([\n[a, 0],\n[0, b]])",
          "diag");

    check(throws<std::invalid_argument>([] {
              M({{P("1"), P("2")}, {P("3")}});
          }),
          "mismatched dimensions");
    check(throws<std::invalid_argument>([] {
              Matrix(2, 2, Matrix::FlatList{P("1"), P("2"), P("3")});
          }),
          "wrong flat length");
}

void test_indexing_and_mutation() {
    Matrix a = M({{P("1"), P("2")}, {P("3"), P("4")}});
    check(printing::sstr(a(-1, -1)) == "4", "negative two-index access");
    check(printing::sstr(a(-2, -1)) == "2", "negative row");
    check(printing::sstr(a[3]) == "4", "flat access");
    check(printing::sstr(a[-4]) == "1", "negative flat access");
    check(throws<std::out_of_range>([&a] { (void)a(2, 0); }),
          "row out of range");
    check(throws<std::out_of_range>([&a] { (void)a(0, -3); }),
          "col out of range");
    check(throws<std::out_of_range>([&a] { (void)a[4]; }),
          "flat out of range");

    a.set(-1, -1, P("x"));
    check(printing::sstr(a(1, 1)) == "x", "set via two-index");
    a[0] = P("y");
    check(printing::sstr(a(0, 0)) == "y", "mutable flat access");
    Matrix b = a.copy();
    b(0, 1) = P("0");
    check(printing::sstr(a(0, 1)) == "2", "copy is deep for entries");
    check(printing::sstr(b(0, 1)) == "0", "copy mutation");
}

void test_shaping() {
    Matrix a = M({{P("1"), P("2"), P("3")}, {P("4"), P("5"), P("6")}});
    check(SS(a.row(1)) == "Matrix([[4, 5, 6]])", "row");
    check(SS(a.row(-1)) == "Matrix([[4, 5, 6]])", "negative row extraction");
    check(SS(a.col(0)) == "Matrix([\n[1],\n[4]])", "col");
    check(SS(a.extract({1, 0}, {2, 0})) ==
              "Matrix([\n[6, 4],\n[3, 1]])",
          "extract with arbitrary order");
    check(SS(a.transpose()) ==
              "Matrix([\n[1, 4],\n[2, 5],\n[3, 6]])",
          "transpose");
    check(SS(a.T()) == SS(a.transpose()), "T alias");
    Matrix r = M({{P("1"), P("2"), P("3"), P("4"), P("5"), P("6")}});
    check(SS(r.reshape(3, 2)) ==
              "Matrix([\n[1, 2],\n[3, 4],\n[5, 6]])",
          "reshape");
    check(throws<std::invalid_argument>([&a] { a.reshape(4, 2); }),
          "invalid reshape");
    Matrix z = Matrix::zeros(3, 0);
    check(z.transpose().shape() == std::make_pair(std::size_t(0), std::size_t(3)),
          "transpose 3x0 gives 0x3");
}

void test_arithmetic() {
    Matrix a = M({{P("1"), P("2")}, {P("3"), P("4")}});
    Matrix b = M({{P("x"), P("y")}, {P("0"), P("1")}});
    check(SS(a + b) ==
              "Matrix([\n[x + 1, y + 2],\n[    3,     5]])",
          "addition");
    check(SS(a - b) ==
              "Matrix([\n[1 - x, 2 - y],\n[    3,     3]])",
          "subtraction");
    check(SS(-a) == "Matrix([\n[-1, -2],\n[-3, -4]])", "unary negation");
    check(SS(a * b) ==
              "Matrix([\n[  x,   y + 2],\n[3*x, 3*y + 4]])",
          "matrix multiplication");
    check(SS(a * P("2")) == "Matrix([\n[2, 4],\n[6, 8]])",
          "right scalar multiplication");
    check(SS(P("2") * a) == "Matrix([\n[2, 4],\n[6, 8]])",
          "left scalar multiplication");
    check(SS(a / P("2")) ==
              "Matrix([\n[1/2, 1],\n[3/2, 2]])",
          "scalar division");
    check(SS(a.multiply_elementwise(a)) ==
              "Matrix([\n[1,  4],\n[9, 16]])",
          "Hadamard product");
    check(printing::sstr(a.trace()) == "5", "trace");
    check(printing::sstr(Matrix::eye(2).trace()) == "2", "eye trace");
    check(throws<NonSquareMatrixError>([&a] {
              Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")}).trace();
          }),
          "trace non-square");
    check(throws<MatrixError>([] {
              Matrix::zeros(2, 3).pow(2);
          }),
          "pow non-square");
}

void test_pow_and_predicates() {
    Matrix a = M({{P("x"), P("y")}, {P("y + 1"), P("2*x")}});
    check(SS(a.pow(0)) == "Matrix([\n[1, 0],\n[0, 1]])", "pow zero");
    check(SS(a.pow(1)) == SS(a), "pow one");
    check(SS(a.pow(2)) ==
              "Matrix([\n[x**2 + y**2 + y,             3*x*y],\n"
              "[    3*x*y + 3*x, 4*x**2 + y**2 + y]])",
          "pow 2 uses dotprodsimp expansion");
    check(SS(a.pow(3)) ==
              "Matrix([\n[              x**3 + 4*x*y**2 + 4*x*y,    7*x**2*y + y**3 + y**2],\n"
              "[7*x**2*y + 7*x**2 + y**3 + 2*y**2 + y, 8*x**3 + 5*x*y**2 + 5*x*y]])",
          "pow 3 recursive dotprodsimp");
    check(SS(a.pow(2)) != SS(a * a), "pow differs from raw product");
    check(SS(Matrix::eye(2).pow(100)) == "Matrix([\n[1, 0],\n[0, 1]])",
          "large identity power");
    check(throws<NonSquareMatrixError>([] {
              Matrix::zeros(2, 3).pow(P("2"));
          }),
          "pow Expr non-square");

    Matrix z = Matrix::zeros(2, 2);
    check(z.is_zero_matrix(), "zero predicate true");
    check(!Matrix::eye(2).is_zero_matrix(), "zero predicate false");
    Matrix c = M({{P("x + 1"), P("2")}, {P("3"), P("4")}});
    Matrix d = M({{P("1 + x"), P("2")}, {P("3"), P("4")}});
    check(c == d, "structural equality");
    check(c.same_shape_and_entries(d), "same_shape_and_entries");
    Matrix e = M({{P("x**2 - 1"), P("2")}, {P("3"), P("4")}});
    Matrix e2 = M({{P("(x - 1)*(x + 1)"), P("2")}, {P("3"), P("4")}});
    check(e != e2, "expanded and factored differ structurally");
    check(e.equals(e2), "equals proves element difference zero");
    check(!e.equals(Matrix::zeros(2, 2)), "equals false");

    Matrix f = a.applyfunc([](const ExprPtr& e) { return add(e, P("1")); });
    check(SS(f) ==
              "Matrix([\n[x + 1,   y + 1],\n[y + 2, 2*x + 1]])",
          "applyfunc");
}

void test_exceptions_and_errors() {
    Matrix a = M({{P("1"), P("2")}, {P("3"), P("4")}});
    Matrix b = M({{P("1"), P("2"), P("3")}});
    check(throws<ShapeError>([&a, &b] { (void)(a + b); }),
          "add mismatch ShapeError");
    check(throws<ShapeError>([&a, &b] { (void)(a * b); }),
          "multiply mismatch ShapeError");
    check(throws<MatrixError>([&a] {
              (void)a.multiply_elementwise(Matrix::eye(3));
          }),
          "Hadamard shape error");
    try {
        (void)(a + b);
    } catch (const ShapeError& err) {
        check(std::string(err.what()) ==
                  "Matrix size mismatch: (2, 2) + (1, 3).",
              "add mismatch message");
    }
    try {
        (void)a.multiply_elementwise(Matrix::eye(3));
    } catch (const MatrixError& err) {
        check(std::string(err.what()) ==
                  "Matrix shapes must agree (2, 2) != (3, 3)",
              "Hadamard mismatch message");
    }
    try {
        Matrix::zeros(1, 1).reshape(2, 2);
    } catch (const std::invalid_argument& err) {
        check(std::string(err.what()) == "Invalid reshape parameters 2 2",
              "reshape message");
    }
}

}  // namespace

int main() {
    test_construction_and_shape();
    test_indexing_and_mutation();
    test_shaping();
    test_arithmetic();
    test_pow_and_predicates();
    test_exceptions_and_errors();
    std::cout << "matrices_basic_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
