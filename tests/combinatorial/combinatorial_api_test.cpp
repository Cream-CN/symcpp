// SymC++ tests/combinatorial/combinatorial_api_test.cpp
// Direct API tests for the functions.combinatorial factorials slice.
#include <iostream>
#include <string>
#include <tuple>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/assumptions.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/evalf.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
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

void check_str(const ExprPtr& e, const std::string& want,
               const std::string& label) {
    const std::string got = printing::sstr(e);
    check(got == want, label + " str: want [" + want + "] got [" + got + "]");
}

void check_repr(const ExprPtr& e, const std::string& want,
                const std::string& label) {
    const std::string got = printing::srepr(e);
    check(got == want, label + " srepr: want [" + want + "] got [" + got + "]");
}

}  // namespace

int main() {
    const ExprPtr x = symbol("x");
    const ExprPtr y = symbol("y");
    const ExprPtr zero_e = zero();
    const ExprPtr one_e = one();
    const ExprPtr two = Integer::make(2);
    const ExprPtr three = Integer::make(3);
    const ExprPtr five = Integer::make(5);
    const ExprPtr neg1 = Integer::make(-1);
    const ExprPtr neg2 = Integer::make(-2);
    const ExprPtr neg3 = Integer::make(-3);
    const ExprPtr half = Rational::make(1, 2);
    const ExprPtr neg3half = Rational::make(-3, 2);
    const ExprPtr pi = symcpp::pi();
    const ExprPtr I = imaginary_unit();
    const ExprPtr z = zoo();
    const ExprPtr piI = mul(std::vector<ExprPtr>{pi, I});

    // ComplexInfinity singleton and printing.
    check(z->is_ComplexInfinity(), "zoo is_ComplexInfinity");
    check(z->type_name() == std::string("ComplexInfinity"), "zoo type_name");
    check_str(z, "zoo", "zoo");
    check_repr(z, "zoo", "zoo");
    check(ask(z, "commutative") == Tri_True &&
              ask(z, "infinite") == Tri_True &&
              ask(z, "finite") == Tri_False &&
              ask(z, "extended_real") == Tri_False &&
              ask(z, "real") == Tri_False,
          "zoo assumptions");

    // factorial.
    check_str(factorial::make(zero_e), "1", "factorial(0)");
    check_str(factorial::make(one_e), "1", "factorial(1)");
    check_str(factorial::make(five), "120", "factorial(5)");
    check_str(factorial::make(neg1), "zoo", "factorial(-1)");
    const ExprPtr fact_half = factorial::make(half);
    check_str(fact_half, "factorial(1/2)", "factorial(1/2)");
    check_repr(fact_half, "factorial(Rational(1, 2))", "factorial(1/2)");
    check(fact_half->class_key() ==
              std::make_tuple(4, 10000, std::string("factorial")),
          "factorial class_key");
    check(static_cast<const factorial&>(*fact_half).arg() == half,
          "factorial arg");

    // subfactorial.
    check_str(subfactorial::make(zero_e), "1", "subfactorial(0)");
    check_str(subfactorial::make(one_e), "0", "subfactorial(1)");
    check_str(subfactorial::make(Integer::make(4)), "9", "subfactorial(4)");
    check_str(subfactorial::make(neg2), "subfactorial(-2)",
              "subfactorial(-2)");
    check_repr(subfactorial::make(neg2), "subfactorial(Integer(-2))",
               "subfactorial(-2)");

    // factorial2.
    check_str(factorial2::make(zero_e), "1", "factorial2(0)");
    check_str(factorial2::make(five), "15", "factorial2(5)");
    check_str(factorial2::make(Integer::make(6)), "48", "factorial2(6)");
    check_str(factorial2::make(neg3), "-1", "factorial2(-3)");
    bool threw = false;
    std::string err_msg;
    try {
        factorial2::make(Rational::make(3, 2));
    } catch (const BaseCoreError& e) {
        threw = true;
        err_msg = e.what();
    }
    check(threw && err_msg == "argument must be nonnegative integer or negative odd integer",
          "factorial2(3/2) throws BaseCoreError message");
    threw = false;
    try {
        factorial2::make(neg2);
    } catch (const BaseCoreError&) {
        threw = true;
    }
    check(threw, "factorial2(-2) throws BaseCoreError");

    // Rising / Falling factorials.
    check_str(rf::make(one_e, Integer::make(-2)), "zoo", "rf(1,-2)");
    const ExprPtr rf_x_3 = rf::make(x, three);
    check_str(rf_x_3, "x*(x + 1)*(x + 2)", "rf(x,3)");
    check_repr(rf_x_3,
               "Mul(Symbol('x'), Add(Integer(1), Symbol('x')), Add(Integer(2), Symbol('x')))",
               "rf(x,3)");
    const ExprPtr rf_x_m2 = rf::make(x, neg2);
    check_str(rf_x_m2, "1/((x - 2)*(x - 1))", "rf(x,-2)");
    const ExprPtr ff_x_3 = ff::make(x, three);
    check_str(ff_x_3, "x*(x - 2)*(x - 1)", "ff(x,3)");
    const ExprPtr ff_x_m2 = ff::make(x, neg2);
    check_str(ff_x_m2, "1/((x + 1)*(x + 2))", "ff(x,-2)");
    const ExprPtr ff_2_x = ff::make(two, x);
    check_str(ff_2_x, "FallingFactorial(2, x)", "ff(2,x)");
    check_repr(ff_2_x, "FallingFactorial(Integer(2), Symbol('x'))", "ff(2,x)");
    check(static_cast<const FallingFactorial&>(*ff_2_x).x() == two &&
              static_cast<const FallingFactorial&>(*ff_2_x).k() == x,
          "ff accessors");
    const ExprPtr ff_x_x = ff::make(x, x);
    check_str(ff_x_x, "FallingFactorial(x, x)", "ff(x,x)");

    threw = false;
    try {
        rf::make(x, Integer::make(10001));
    } catch (const BaseCoreError&) {
        threw = true;
    }
    check(threw, "rf(x,10001) throws BaseCoreError");
    threw = false;
    try {
        ff::make(x, Integer::make(10001));
    } catch (const BaseCoreError&) {
        threw = true;
    }
    check(threw, "ff(x,10001) throws BaseCoreError");

    // binomial.
    check_str(binomial::make(five, two), "10", "binomial(5,2)");
    check_str(binomial::make(five, three), "10", "binomial(5,3)");
    check_str(binomial::make(five, neg1), "0", "binomial(5,-1)");
    check_str(binomial::make(neg3, two), "6", "binomial(-3,2)");
    check_str(binomial::make(half, two), "-1/8", "binomial(1/2,2)");
    const ExprPtr bin_pi = binomial::make(pi, three);
    check_str(bin_pi, "pi**3/6 - pi**2/2 + pi/3", "binomial(pi,3)");
    check_repr(bin_pi,
               "Add(Mul(Rational(-1, 2), Pow(pi, Integer(2))), Mul(Rational(1, 3), pi), Mul(Rational(1, 6), Pow(pi, Integer(3))))",
               "binomial(pi,3)");
    const ExprPtr bin_pi_i = binomial::make(add(pi, I), two);
    check_str(bin_pi_i, "pi**2/2 - pi/2 + I*pi - 1/2 - I/2",
              "binomial(pi+I,2)");
    check_repr(bin_pi_i,
               "Add(Rational(-1, 2), Mul(Rational(1, 2), Pow(pi, Integer(2))), Mul(Rational(-1, 2), pi), Mul(Rational(-1, 2), I), Mul(pi, I))",
               "binomial(pi+I,2)");
    check_str(binomial::make(zero_e, x), "binomial(0, x)", "binomial(0,x)");
    const ExprPtr bin_const_x = binomial::make(add(pi, I), x);
    check_str(bin_const_x, "binomial(pi + I, x)", "binomial(pi+I,x)");

    // zoo arithmetic.
    check_str(add(z, two), "zoo", "zoo+2");
    check_str(add(z, x), "x + zoo", "zoo+x");
    check_repr(add(z, x), "Add(zoo, Symbol('x'))", "zoo+x");
    check_str(mul(z, two), "zoo", "2*zoo");
    check_str(mul(z, I), "zoo", "I*zoo");
    check_str(mul(z, x), "zoo*x", "zoo*x");
    check_repr(mul(z, x), "Mul(zoo, Symbol('x'))", "zoo*x");
    check_str(add(mul(z, x), x), "zoo*x + x", "zoo*x+x");
    check_str(mul(z, z), "zoo", "zoo*zoo");
    check_str(pow(z, two), "zoo", "zoo**2");
    check_str(pow(z, neg2), "0", "zoo**-2");
    check_str(pow(z, zero_e), "1", "zoo**0");
    check_str(pow(zero_e, neg1), "zoo", "0**-1");
    threw = false;
    try {
        add(z, z);
    } catch (const BaseCoreError&) {
        threw = true;
    }
    check(threw, "zoo+zoo throws BaseCoreError");
    threw = false;
    try {
        mul(z, zero_e);
    } catch (const BaseCoreError&) {
        threw = true;
    }
    check(threw, "zoo*0 throws BaseCoreError");

    // Assumptions.
    const ExprPtr fact_pi = factorial::make(pi);
    check(ask(fact_pi, "positive") == Tri_True &&
              ask(fact_pi, "real") == Tri_True &&
              ask(fact_pi, "zero") == Tri_False,
          "factorial(pi) assumptions");
    const ExprPtr fact_neg3half = factorial::make(neg3half);
    check(ask(fact_neg3half, "negative") == Tri_True &&
              ask(fact_neg3half, "extended_negative") == Tri_True &&
              ask(fact_neg3half, "extended_positive") == Tri_False &&
              ask(fact_neg3half, "real") == Tri_True,
          "factorial(-3/2) assumptions");
    const ExprPtr rf_2_half = rf::make(two, half);
    check(static_cast<const RisingFactorial&>(*rf_2_half).x() == two &&
              static_cast<const RisingFactorial&>(*rf_2_half).k() == half,
          "rf accessors");
    check(ask(rf_2_half, "extended_positive") == Tri_True &&
              ask(rf_2_half, "extended_real") == Tri_True &&
              ask(rf_2_half, "integer") == Tri_False &&
              ask(rf_2_half, "real") == Tri_Unknown,
          "rf(2,1/2) assumptions");
    const ExprPtr ff_neg2_half = ff::make(neg2, half);
    check(ask(ff_neg2_half, "real") == Tri_False &&
              ask(ff_neg2_half, "extended_real") == Tri_False &&
              ask(ff_neg2_half, "extended_positive") == Tri_False &&
              ask(ff_neg2_half, "extended_negative") == Tri_False &&
              ask(ff_neg2_half, "integer") == Tri_False,
          "ff(-2,1/2) assumptions");
    check(ask(bin_pi_i, "complex") == Tri_True &&
              ask(bin_pi_i, "real") == Tri_Unknown &&
              ask(bin_pi_i, "extended_positive") == Tri_Unknown &&
              ask(bin_pi_i, "zero") == Tri_False,
          "binomial(pi+I,2) assumptions");

    // evalf of rational half-integer factorial (gamma(1/2) = sqrt(pi) path).
    check_str(evalf(fact_half, 15), "0.886226925452758",
              "factorial(1/2).evalf(15)");
    check_str(evalf(fact_neg3half, 15), "-3.54490770181103",
              "factorial(-3/2).evalf(15)");
    check_str(evalf(mul(fact_pi, x), 15), "x*factorial(pi)",
              "factorial(pi)*x.evalf(15)");

    std::cout << "combinatorial api: " << (g_checks - g_failures) << "/"
              << g_checks << " passed\n";
    return g_failures == 0 ? 0 : 1;
}