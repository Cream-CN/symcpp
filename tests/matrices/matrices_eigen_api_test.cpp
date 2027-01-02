// SymC++ tests/matrices/matrices_eigen_api_test.cpp
// Direct API checks for characteristic polynomials, eigenvalues,
// eigenvectors, diagonalizability and diagonalize().
#include <iostream>
#include <stdexcept>
#include <string>

#include "symcpp/core/numbers.hpp"
#include "symcpp/matrices/exceptions.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "symcpp/parsing/sympify.hpp"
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

const char* kIncompleteMessage =
    "It is not always possible to express the eigenvalues of a matrix of size "
    "5x5 or higher in radicals. We have CRootOf, but domains other than the "
    "rationals are not currently supported. If there are no symbols in the "
    "matrix, it should still be possible to compute numeric approximations of "
    "the eigenvalues using M.evalf().eigenvals() or M.charpoly().nroots().";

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
Matrix m33_reducible() {
    return M({{P("1"), P("2"), P("0")},
              {P("0"), P("3"), P("0")},
              {P("2"), P("-4"), P("2")}});
}
Matrix m33_irreducible() {
    return M({{P("1"), P("2"), P("3")},
              {P("4"), P("5"), P("6")},
              {P("7"), P("8"), P("10")}});
}

void test_charpoly() {
    check(SS(Matrix().charpoly_expr()) == "1", "charpoly 0x0");
    check(SS(M({{P("5")}}).charpoly_expr()) == "lambda - 5",
          "charpoly 1x1 rational");
    check(SS(m22().charpoly_expr()) == "lambda**2 - 5*lambda - 2",
          "charpoly 2x2");
    check(SS(m33_reducible().charpoly_expr()) ==
              "lambda**3 - 6*lambda**2 + 11*lambda - 6",
          "charpoly 3x3");
    check(SS(Matrix::diag({P("1"), P("2"), P("3"), P("4")})
                 .charpoly_expr()) ==
              "lambda**4 - 10*lambda**3 + 35*lambda**2 - 50*lambda + 24",
          "charpoly 4x4");
    ExprPtr x = P("x");
    check(SS(M({{x}}).charpoly_expr()) == "lambda - x",
          "charpoly 1x1 symbolic");
    check(SS(M({{x, P("1")}, {P("2"), P("3")}}).charpoly_expr()) ==
              "lambda**2 + lambda*(-x - 3) + 3*x - 2",
          "charpoly 2x2 symbolic");
    check(SS(M({{P("1"), P("2")}, {P("2"), P("0")}}).charpoly_expr("lam")) ==
              "lam**2 - lam - 4",
          "charpoly custom generator");
    check(SS(M({{P("1"), P("2")}, {x, P("0")}}).charpoly_expr("x")) ==
              "_x**2 - _x - 2*x",
          "charpoly generator collision renamed");
    check(throws<MatrixError>([&] {
              M({{x, P("1"), P("0")}, {P("0"), x, P("1")},
                 {P("1"), P("0"), x}}).charpoly_expr();
          }),
          "charpoly symbolic larger than 2x2 boundary");
    check(throws<NonSquareMatrixError>([&] {
              Matrix(2, 3, Matrix::FlatList{P("1"), P("2"), P("3"),
                                            P("4"), P("5"), P("6")})
                  .charpoly_expr();
          }),
          "charpoly non-square");
}

void test_eigenvals() {
    check(Matrix().eigenvals().empty(), "eigenvals 0x0 empty");
    Eigenvalues one = M({{P("5")}}).eigenvals();
    check(one.size() == 1 && SS(one[0].first) == "5" &&
              one[0].second == 1,
          "eigenvals 1x1");

    Eigenvalues q = m22().eigenvals();
    check(q.size() == 2 && SS(q[0].first) == "5/2 - sqrt(33)/2" &&
              q[0].second == 1 && SS(q[1].first) == "sqrt(33)/2 + 5/2" &&
              q[1].second == 1,
          "eigenvals quadratic irrational sorted");

    Eigenvalues rot = M({{P("0"), P("1")}, {P("-1"), P("0")}}).eigenvals();
    check(rot.size() == 2 && SS(rot[0].first) == "-I" &&
              SS(rot[1].first) == "I",
          "eigenvals complex pair sorted");

    Eigenvalues repeated =
        M({{P("1"), P("0"), P("0")}, {P("0"), P("2"), P("0")},
           {P("0"), P("0"), P("2")}}).eigenvals();
    check(repeated.size() == 2 && SS(repeated[0].first) == "1" &&
              repeated[0].second == 1 && SS(repeated[1].first) == "2" &&
              repeated[1].second == 2,
          "eigenvals repeated root multiplicity");

    Eigenvalues tri = m33_reducible().eigenvals();
    check(tri.size() == 3 && SS(tri[0].first) == "1" &&
              SS(tri[1].first) == "2" && SS(tri[2].first) == "3",
          "eigenvals cubic rational roots sorted");

    Eigenvalues zero =
        Matrix::zeros(3, 3).eigenvals();
    check(zero.size() == 1 && SS(zero[0].first) == "0" &&
              zero[0].second == 3,
          "eigenvals zero matrix multiplicity");

    Matrix rect = M({{P("1"), P("2"), P("3")}, {P("4"), P("5"), P("6")}});
    try {
        (void)rect.eigenvals();
        check(false, "eigenvals non-square should throw");
    } catch (const NonSquareMatrixError& e) {
        check(std::string(e.what()) ==
                  "Matrix([[1, 2, 3], [4, 5, 6]]) must be a square matrix.",
              "eigenvals non-square message");
    }

    Matrix sym = M({{P("x"), P("1")}, {P("2"), P("3")}});
    try {
        (void)sym.eigenvals();
        check(false, "symbolic eigenvals should throw boundary");
    } catch (const MatrixError& e) {
        check(std::string(e.what()).find("exact rational numbers") !=
                  std::string::npos,
              "eigenvals symbolic boundary message");
    }
    try {
        (void)m33_irreducible().eigenvals();
        check(false, "irreducible cubic eigenvals should throw");
    } catch (const MatrixError& e) {
        check(std::string(e.what()) == kIncompleteMessage,
              "eigenvals incomplete message");
    }
    check(m33_irreducible().eigenvals(false).empty(),
          "eigenvals error_when_incomplete=false skips irreducible factor");
    check(throws<MatrixError>([&] {
              Matrix({{P("1.0"), P("2.0")}, {P("3.0"), P("4.0")}})
                  .eigenvals();
          }),
          "Float eigenvals boundary");
}

void test_eigenvects() {
    check(Matrix().eigenvects().empty(), "eigenvects 0x0 empty");

    EigenvectList q = m22().eigenvects();
    check(q.size() == 2 && q[0].multiplicity == 1 &&
              q[0].basis.size() == 1 &&
              SM(q[0].basis[0]) ==
                  "Matrix([\n[-sqrt(33)/6 - 1/2],\n[                1]])",
          "eigenvects quadratic first vector");
    check(SM(q[1].basis[0]) ==
              "Matrix([\n[sqrt(33)/6 - 1/2],\n[               1]])",
          "eigenvects quadratic second vector");

    EigenvectList rot =
        M({{P("0"), P("1")}, {P("-1"), P("0")}}).eigenvects();
    check(rot.size() == 2 && SS(rot[0].value) == "-I" &&
              SM(rot[0].basis[0]) == "Matrix([\n[I],\n[1]])" &&
              SS(rot[1].value) == "I" &&
              SM(rot[1].basis[0]) == "Matrix([\n[-I],\n[ 1]])",
          "eigenvects complex pair");

    EigenvectList nil = M({{P("0"), P("1")}, {P("0"), P("0")}}).eigenvects();
    check(nil.size() == 1 && nil[0].multiplicity == 2 &&
              nil[0].basis.size() == 1 &&
              SM(nil[0].basis[0]) == "Matrix([\n[1],\n[0]])",
          "eigenvects defective nilpotent");

    EigenvectList diag3 = m33_reducible().eigenvects();
    check(diag3.size() == 3 && diag3[0].basis.size() == 1 &&
              SM(diag3[0].basis[0]) == "Matrix([\n[-1/2],\n[   0],\n[   1]])",
          "eigenvects 3x3 first basis vector");

    EigenvectList repeated =
        M({{P("1"), P("0"), P("0")}, {P("0"), P("2"), P("0")},
           {P("0"), P("0"), P("2")}}).eigenvects();
    check(repeated.size() == 2 && repeated[1].multiplicity == 2 &&
              repeated[1].basis.size() == 2 &&
              SM(repeated[1].basis[0]) ==
                  "Matrix([\n[0],\n[1],\n[0]])" &&
              SM(repeated[1].basis[1]) ==
                  "Matrix([\n[0],\n[0],\n[1]])",
          "eigenvects repeated eigenvalue two-dimensional eigenspace");

    Matrix rect = M({{P("1"), P("2")}, {P("3"), P("4")}, {P("5"), P("6")}});
    try {
        (void)rect.eigenvects();
        check(false, "eigenvects non-square should throw");
    } catch (const NonSquareMatrixError& e) {
        check(std::string(e.what()) == "not square",
              "eigenvects non-square message");
    }
    check(throws<MatrixError>([&] {
              M({{P("x"), P("1")}, {P("2"), P("3")}}).eigenvects();
          }),
          "eigenvects symbolic boundary");
}

void test_diagonalization() {
    check(Matrix().is_diagonalizable(), "empty diagonalizable");
    Matrix rot = M({{P("0"), P("1")}, {P("-1"), P("0")}});
    check(rot.is_diagonalizable(), "rotation diagonalizable over C");
    check(!rot.is_diagonalizable(true), "rotation not diagonalizable over R");
    check(throws<MatrixError>([&] { rot.diagonalize(true); }),
          "diagonalize reals_only rejects complex");
    check(M({{P("1"), P("0")}, {P("0"), P("2")}}).is_diagonalizable(true),
          "real diagonal matrix diagonalizable over R");

    Matrix nil = M({{P("0"), P("1")}, {P("0"), P("0")}});
    check(!nil.is_diagonalizable(), "nilpotent not diagonalizable");
    try {
        (void)nil.diagonalize();
        check(false, "diagonalize non-diagonalizable should throw");
    } catch (const MatrixError& e) {
        check(std::string(e.what()) == "Matrix is not diagonalizable",
              "diagonalize non-diagonalizable message");
    }

    Matrix tri = M({{P("2"), P("1"), P("0")}, {P("0"), P("2"), P("1")},
                    {P("0"), P("0"), P("2")}});
    check(!tri.is_diagonalizable(), "single Jordan block not diagonalizable");

    std::pair<Matrix, Matrix> empty_pd = Matrix().diagonalize();
    check(SM(empty_pd.first) == "Matrix(0, 0, [])" &&
              SM(empty_pd.second) == "Matrix(0, 0, [])",
          "diagonalize empty");

    std::pair<Matrix, Matrix> pd = m33_reducible().diagonalize();
    check(SM(pd.first) ==
              "Matrix([\n[-1, 0, -1],\n[ 0, 0, -1],\n[ 2, 1,  2]])",
          "diagonalize P diag3");
    check(SM(pd.second) ==
              "Matrix([\n[1, 0, 0],\n[0, 2, 0],\n[0, 0, 3]])",
          "diagonalize D diag3");

    Matrix half = M({{P("1/2"), P("1/2")}, {P("1/2"), P("1/2")}});
    std::pair<Matrix, Matrix> half_pd = half.diagonalize();
    check(SM(half_pd.first) ==
              "Matrix([\n[-1, 1],\n[ 1, 1]])" &&
              SM(half_pd.second) == "Matrix([\n[0, 0],\n[0, 1]])",
          "diagonalize primitive normalization");

    Matrix rect = M({{P("1"), P("2"), P("3")}, {P("4"), P("5"), P("6")}});
    check(!rect.is_diagonalizable(), "is_diagonalizable non-square false");
    check(throws<NonSquareMatrixError>([&] { rect.diagonalize(); }),
          "diagonalize non-square");
}

void test_eigenvector_basis_properties() {
    EigenvectList fib = M({{P("1"), P("1")}, {P("1"), P("0")}}).eigenvects();
    check(fib.size() == 2 && fib[0].basis.size() == 1 &&
              fib[1].basis.size() == 1,
          "fibonacci two distinct eigenspaces");
    check(SS(fib[0].basis[0](0, 0)) == "1/2 - sqrt(5)/2" &&
              SS(fib[0].basis[0](1, 0)) == "1" &&
              SS(fib[1].basis[0](0, 0)) == "sqrt(5)/2 + 1/2" &&
              SS(fib[1].basis[0](1, 0)) == "1",
          "fibonacci eigenvectors");
    EigenvectList rank1 =
        M({{P("1"), P("1")}, {P("1"), P("1")}}).eigenvects();
    check(rank1.size() == 2 && SS(rank1[0].value) == "0" &&
              SS(rank1[1].value) == "2" &&
              rank1[0].basis.size() == 1 && rank1[1].basis.size() == 1,
          "rank one matrix eigenspaces");
}

}  // namespace

int main() {
    test_charpoly();
    test_eigenvals();
    test_eigenvects();
    test_diagonalization();
    test_eigenvector_basis_properties();
    std::cout << "matrices_eigen_api: " << (g_checks - g_failures) << "/"
              << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
