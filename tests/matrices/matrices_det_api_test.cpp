// SymC++ tests/matrices/matrices_det_api_test.cpp
// Direct API checks for determinant, adjugate, cofactors and inverse.
#include <iostream>
#include <stdexcept>
#include <string>

#include "symcpp/core/numbers.hpp"
#include "symcpp/matrices/exceptions.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "symcpp/parsing/sympify.hpp"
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
std::string SS(const ExprPtr& e) { return printing::sstr(e); }
std::string SM(const Matrix& m) { return printing::sstr(m); }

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

Matrix m22() { return M({{P("1"), P("2")}, {P("3"), P("4")}}); }
Matrix m33() { return M({{P("1"), P("2"), P("3")},
                        {P("4"), P("5"), P("6")},
                        {P("7"), P("8"), P("10")}}); }
Matrix m44() { return M({{P("1"), P("2"), P("3"), P("4")},
                        {P("5"), P("6"), P("7"), P("8")},
                        {P("9"), P("10"), P("12"), P("12")},
                        {P("13"), P("14"), P("15"), P("17")}}); }

void test_det() {
    check(SS(Matrix().det()) == "1", "det 0x0 is one");
    check(SS(M({{P("x")}}).det()) == "x", "det 1x1");
    check(SS(m22().det()) == "-2", "det 2x2");
    check(SS(M({{P("x"), P("1")}, {P("2"), P("3")}}).det()) == "3*x - 2",
          "det 2x2 symbolic");
    check(SS(M({{P("0"), P("1")}, {P("2"), P("3")}}).det()) == "-2",
          "det 2x2 zero first entry");
    check(SS(m33().det()) == "-3", "det 3x3");
    check(SS(M({{P("x"), P("1"), P("0")}, {P("2"), P("y"), P("1")},
               {P("0"), P("3"), P("z")}}).det()) ==
              "x*y*z - 3*x - 2*z",
          "det 3x3 symbolic");
    check(SS(M({{P("1"), P("2"), P("3")}, {P("4"), P("5"), P("6")},
               {P("7"), P("8"), P("9")}}).det()) == "0",
          "det 3x3 singular");
    check(SS(m44().det()) == "-4", "det 4x4 Bareiss");
    check(SS(M({{P("0"), P("1"), P("0"), P("0")},
               {P("1"), P("0"), P("0"), P("0")},
               {P("0"), P("0"), P("0"), P("1")},
               {P("0"), P("0"), P("1"), P("0")}}).det()) == "1",
          "det 4x4 row swap sign");
    check(SS(M({{P("1"), P("2"), P("3"), P("4")},
               {P("5"), P("6"), P("7"), P("8")},
               {P("9"), P("10"), P("12"), P("12")},
               {P("13"), P("14"), P("15"), P("17")}}).det()) == "-4",
          "det 4x4 singular-free repeat");
    check(SS(M({{P("x"), P("1"), P("0"), P("2")},
               {P("0"), P("y"), P("3"), P("0")},
               {P("0"), P("0"), P("z"), P("1")},
               {P("0"), P("0"), P("0"), P("2")}}).det()) == "2*x*y*z",
          "det 4x4 triangular symbolic");
    check(SS(m33().det("bareiss")) == "-3", "det bareiss method");
    check(SS(m33().det("BAREIS")) == "-3", "det bareis alias");
    check(SS(m33().det("lu")) == "-3", "det lu method");
    check(SS(m33().det("domain-ge")) == "-3", "det domain-ge method");
    check(SS(m44().det("berkowitz")) == "-4", "det berkowitz routed value");
    check(SS(M({{P("1.0"), P("2.0")}, {P("3.0"), P("4.0")}}).det()) ==
              "-2.00000000000000",
          "det Float matrix");
}

void test_det_errors() {
    check(throws<NonSquareMatrixError>([&] {
              Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")}).det();
          }),
          "det non-square");
    try {
        (void)Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")}).det();
    } catch (const NonSquareMatrixError& e) {
        check(std::string(e.what()) == "", "det non-square empty message");
    }
    try {
        (void)m22().det("BAD");
        check(false, "det bad method should throw");
    } catch (const std::invalid_argument& e) {
        check(std::string(e.what()) ==
                  "Determinant method 'bad' unrecognized",
              "det bad method message");
    }
}

void test_adjugate_cofactors() {
    Matrix a = m22();
    check(SM(a.adjugate()) == "Matrix([\n[ 4, -2],\n[-3,  1]])",
          "adjugate 2x2");
    check(SM(a.cofactor_matrix()) == "Matrix([\n[ 4, -3],\n[-2,  1]])",
          "cofactor matrix 2x2");
    check(SS(a.minor(0, 0)) == "4", "minor 2x2");
    check(SS(a.cofactor(0, 1)) == "-3", "cofactor sign");
    check(SS(a.minor(-1, -1)) == "1", "minor negative indices");
    check(SM(a.minor_submatrix(0, 1)) == "Matrix([[3]])",
          "minor submatrix 2x2");
    Matrix b = m33();
    check(SM(b.adjugate()) ==
              "Matrix([\n[ 2,   4, -3],\n[ 2, -11,  6],\n[-3,   6, -3]])",
          "adjugate 3x3");
    check(SM(b.cofactor_matrix()) ==
              "Matrix([\n[ 2,   2, -3],\n[ 4, -11,  6],\n[-3,   6, -3]])",
          "cofactor matrix 3x3");
    check(SS(b.cofactor(0, 1)) == "2", "cofactor 3x3");
    check(SS(b.minor(1, 1)) == "-11", "minor 3x3");
    check(SM(b.minor_submatrix(1, 1)) ==
              "Matrix([\n[1,  3],\n[7, 10]])",
          "minor submatrix 3x3");
    check(throws<NonSquareMatrixError>([&] { b.cofactor(0, 0); }) == false,
          "cofactor square ok");
    check(throws<NonSquareMatrixError>([&] {
              Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")})
                  .adjugate();
          }),
          "adjugate non-square");
}

void test_cofactor_edge_errors() {
    Matrix rect = M({{P("1"), P("2"), P("3")}, {P("4"), P("5"), P("6")}});
    check(throws<NonSquareMatrixError>([&] { rect.cofactor_matrix(); }),
          "cofactor matrix non-square");
    check(throws<NonSquareMatrixError>([&] { rect.minor(0, 0); }),
          "minor non-square");
    check(throws<NonSquareMatrixError>([&] { rect.cofactor(0, 0); }),
          "cofactor non-square");
    Matrix empty;
    check(throws<NonSquareMatrixError>([&] { empty.cofactor(0, 0); }),
          "cofactor 0x0");
    check(SM(empty.adjugate()) == "Matrix(0, 0, [])", "adjugate 0x0");
    check(SM(empty.cofactor_matrix()) == "Matrix(0, 0, [])",
          "cofactor matrix 0x0");
    check(throws<std::invalid_argument>([&] { empty.minor(0, 0); }),
          "minor 0x0 bounds");
    try {
        (void)rect.minor_submatrix(2, 0);
        check(false, "minor_submatrix out of range should throw");
    } catch (const std::invalid_argument& e) {
        check(std::string(e.what()) ==
                  "`i` and `j` must satisfy 0 <= i < ``M.rows`` (2)and 0 <= j < "
                  "``M.cols`` (3).",
              "minor_submatrix bounds message");
    }
    check(SM(rect.minor_submatrix(1, 2)) == "Matrix([[1, 2]])",
          "minor_submatrix rectangular");
}

void test_inv() {
    Matrix empty;
    check(SM(empty.inv()) == "Matrix(0, 0, [])", "inv 0x0");
    check(SM(M({{P("5")}}).inv()) == "Matrix([[1/5]])", "inv 1x1");
    Matrix a = m22();
    check(SM(a.inv()) == "Matrix([\n[ -2,    1],\n[3/2, -1/2]])",
          "inv 2x2");
    check(SM(a.inverse_ADJ()) == SM(a.inv()), "inverse_ADJ alias");
    check(SM(M({{P("x"), P("1")}, {P("2"), P("3")}}).inv()) ==
              "Matrix([\n[ 3/(3*x - 2), -1/(3*x - 2)],\n"
              "[-2/(3*x - 2),  x/(3*x - 2)]])",
          "inv 2x2 symbolic");
    check(SM(m33().inv()) ==
              "Matrix([\n[-2/3, -4/3,  1],\n[-2/3, 11/3, -2],\n"
              "[   1,   -2,  1]])",
          "inv 3x3");
    check(SM(M({{P("I"), P("1")}, {P("0"), P("2")}}).inv()) ==
              "Matrix([\n[-I, I/2],\n[ 0, 1/2]])",
          "inv complex");
    check(SM(M({{P("sqrt(2)"), P("1")}, {P("1"), P("sqrt(2)")}}).inv()) ==
              "Matrix([\n[sqrt(2),      -1],\n[     -1, sqrt(2)]])",
          "inv radical");
    check((a.adjugate() == M({{P("4"), P("-2")}, {P("-3"), P("1")}})),
          "adjugate equals expected");
    check(SM(a.adjugate() * a) == SM(Matrix::eye(2) * P("-2")),
          "adjugate times A equals det*I");
    Matrix prod = a * a.inv();
    check(SM(prod) == "Matrix([\n[1, 0],\n[0, 1]])",
          "A * inv(A) equals identity");
}

void test_inv_errors_and_pow() {
    check(throws<NonSquareMatrixError>([&] {
              Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")})
                  .inv();
          }),
          "inv non-square");
    try {
        (void)Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")})
            .inv();
    } catch (const NonSquareMatrixError& e) {
        check(std::string(e.what()) ==
                  "A Matrix must be square to invert.",
              "inv non-square message");
    }
    Matrix sing = M({{P("1"), P("2")}, {P("2"), P("4")}});
    check(throws<NonInvertibleMatrixError>([&] { sing.inv(); }),
          "inv singular");
    try {
        (void)sing.inv();
    } catch (const NonInvertibleMatrixError& e) {
        check(std::string(e.what()) ==
                  "Matrix det == 0; not invertible.",
              "inv singular message");
    }
    check(throws<NonInvertibleMatrixError>([&] { sing.pow(-1); }),
          "negative pow singular");
    check(throws<NonSquareMatrixError>([&] {
              Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")})
                  .pow(-1);
          }),
          "negative pow non-square");
    Matrix a = m22();
    check(SM(a.pow(-1)) == SM(a.inv()), "pow -1 equals inv");
    check(SM(a.pow(-2)) ==
              "Matrix([\n[ 11/2, -5/2],\n[-15/4,  7/4]])",
          "pow -2");
    check(SM(a.pow(-3)) == SM(a.inv().pow(3)), "pow -3");
    Matrix ax = M({{P("x"), P("1")}, {P("2"), P("3")}});
    check(SM(ax.pow(-1)) == SM(ax.inv()), "symbolic pow -1");
}

void test_float_matrix_printing() {
    Matrix f = M({{Float::make("1.0"), Float::make("2.5")},
                  {Float::make("-0.5"), Float::make("3.0")}});
    check(SM(f) == "Matrix([\n[ 1.0, 2.5],\n[-0.5, 3.0]])",
          "Float cells use nested StrPrinter stripping");
    check(printing::srepr(f) ==
              "MutableDenseMatrix([[Float('1.0', precision=53), "
              "Float('2.5', precision=53)], [Float('-0.5', precision=53), "
              "Float('3.0', precision=53)]])",
          "Float matrix srepr");
}

}  // namespace

int main() {
    test_det();
    test_det_errors();
    test_adjugate_cofactors();
    test_cofactor_edge_errors();
    test_inv();
    test_inv_errors_and_pow();
    test_float_matrix_printing();
    std::cout << "matrices_det_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
