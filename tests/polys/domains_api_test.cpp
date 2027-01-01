// SymC++ tests/polys/domains_api_test.cpp
// Direct API/error-path tests for the polys.domains slice.
#include <climits>
#include <functional>
#include <iostream>
#include <limits>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/polys/domains.hpp"

using namespace symcpp;
using namespace symcpp::polys;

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

template <typename Exception, typename Fn>
void check_throws(Fn fn, const std::string& label) {
    ++g_checks;
    try {
        fn();
    } catch (const Exception&) {
        return;
    } catch (const std::exception& ex) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw wrong exception: "
                  << ex.what() << "\n";
        return;
    } catch (...) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw a non-standard exception\n";
        return;
    }
    ++g_failures;
    std::cerr << "FAIL: " << label << " did not throw\n";
}

std::string caught_message(const std::function<void()>& fn) {
    try {
        fn();
    } catch (const std::exception& ex) {
        return ex.what();
    }
    return "<no exception>";
}

class DummyDomain : public Domain {
public:
    DomainKind kind() const override { return DomainKind::Unknown; }
    const char* rep() const override { return "DUMMY"; }
    const char* class_name() const override { return "DummyDomain"; }
};

class DummyComposite : public CompositeDomain {
public:
    DummyComposite() : ground_(&ZZ) {}
    DomainKind kind() const override { return DomainKind::Unknown; }
    const char* rep() const override { return "DUMMY[x]"; }
    const char* class_name() const override { return "DummyComposite"; }
    const Domain* get_domain() const override { return ground_; }
    std::size_t ngens() const override { return 1; }

private:
    const Domain* ground_;
};

class DummyElement : public DomainElement {
public:
    explicit DummyElement(const Domain* p) : parent_(p) {}
    const Domain* parent() const override { return parent_; }

private:
    const Domain* parent_;
};

}  // namespace

int main() {
    typedef std::numeric_limits<long long> LL;

    // Type relationships and mixins.
    check((std::is_base_of<Domain, Ring<long long>>::value),
          "Ring derives Domain");
    check((std::is_base_of<Ring<PythonRational>, Field<PythonRational>>::value),
          "Field derives Ring");
    check((std::is_base_of<SimpleDomain, IntegerRing>::value),
          "IntegerRing is SimpleDomain");
    check((std::is_base_of<CharacteristicZero, RationalField>::value),
          "RationalField is CharacteristicZero");
    check((std::is_base_of<ConjugateDomain, IntegerRing>::value),
          "IntegerRing is ConjugateDomain");
    DummyElement elem(&ZZ);
    check(elem.parent() == &ZZ, "DomainElement parent");

    // Domain metadata, equality, unify and base exceptions.
    check(ZZ == ZZ && QQ == QQ && ZZ != QQ, "domain equality");
    check(ZZ.is_Ring() && !ZZ.is_Field() && ZZ.is_IntegerRing() && ZZ.is_ZZ(),
          "ZZ flags");
    check(QQ.is_Ring() && QQ.is_Field() && QQ.is_RationalField() &&
              QQ.is_QQ(),
          "QQ flags");
    check(!QQ.is_IntegerRing() && !ZZ.is_RationalField(), "flags separated");
    check(ZZ.get_ring() == &ZZ && ZZ.get_field() == &QQ,
          "ZZ ring/field links");
    check(QQ.get_ring() == &ZZ && QQ.get_field() == &QQ,
          "QQ ring/field links");
    check(ZZ.unify(QQ) == &QQ && QQ.unify(ZZ) == &QQ,
          "ZZ/QQ unification to QQ");
    check(ZZ.unify(ZZ) == &ZZ && QQ.unify(QQ) == &QQ,
          "self unification");
    check(ZZ.str() == "ZZ" && QQ.str() == "QQ", "domain str");
    check(std::string(ZZ.class_name()) == "IntegerRing" &&
              std::string(QQ.class_name()) == "RationalField",
          "domain class names");
    check(ZZ.get_exact() == &ZZ, "get_exact identity");
    check(ground_type() == GroundType::Python &&
              std::string(ground_type_name()) == "python",
          "ground type");

    DummyDomain dummy;
    check(dummy == dummy && dummy != ZZ, "dummy domain equality");
    check_throws<DomainError>([&]() { dummy.characteristic(); },
                              "base characteristic");
    check_throws<DomainError>([&]() { dummy.get_ring(); }, "base get_ring");
    check_throws<DomainError>([&]() { dummy.get_field(); }, "base get_field");
    check_throws<UnificationFailed>([&]() { dummy.unify(ZZ); },
                                    "dummy unify left");
    check_throws<UnificationFailed>([&]() { ZZ.unify(dummy); },
                                    "dummy unify right");
    DummyComposite composite;
    check(composite.is_Composite() && !composite.is_Ring(),
          "composite flag");
    check(composite.get_domain() == &ZZ && composite.ngens() == 1,
          "composite accessors");

    // ExactQuotientFailed message/accessors.
    const std::string eq_msg =
        caught_message([]() { (void)ZZ.exquo(5, 2); });
    check(eq_msg == "2 does not divide 5 in ZZ",
          "ExactQuotientFailed message");
    ExactQuotientFailed eqf("7", "3");
    check(std::string(eqf.what()) == "3 does not divide 7" &&
              eqf.f() == "7" && eqf.g() == "3" && !eqf.has_domain(),
          "ExactQuotientFailed without domain");
    ExactQuotientFailed eqd("7", "3", "ZZ");
    check(eqd.has_domain() && eqd.domain() == "ZZ", "ExactQuotientFailed dom");

    // ZZ conversion/call/contains.
    check(ZZ(5) == 5, "ZZ call int");
    check(ZZ(Integer::make(7)) == 7, "ZZ call expr");
    check(ZZ.from_sympy(Rational::make(4, 2)) == 2, "ZZ from integer rational");
    check(ZZ.from_sympy(Float::make("2.0")) == 2, "ZZ from integral Float");
    check(ZZ.from_sympy(Float::make("0.0")) == 0, "ZZ from zero Float");
    check(caught_message([]() {
              (void)ZZ.from_sympy(Rational::make(3, 2));
          }) == "expected an integer, got 3/2",
          "ZZ from non-integer rational message");
    check_throws<CoercionFailed>([]() { (void)ZZ.from_sympy(symbol("x")); },
                                 "ZZ from symbol");
    check_throws<CoercionFailed>([]() {
        (void)ZZ.from_sympy(Float::make("2.5"));
    }, "ZZ from non-integral Float");
    check_throws<BaseCoreError>([]() {
        (void)ZZ.from_sympy(Integer::make_str("9223372036854775808"));
    }, "ZZ from out-of-range Integer");
    check_throws<BaseCoreError>([]() {
        (void)ZZ.from_sympy(Float::make("1e30"));
    }, "ZZ from overflowing Float");
    check_throws<CoercionFailed>([]() { (void)ZZ.from_sympy(ExprPtr()); },
                                 "ZZ from null");
    check(ZZ.contains(7LL), "ZZ contains integer");
    check(ZZ.contains(PythonRational(6, 3)) && !ZZ.contains(PythonRational(1, 2)),
          "ZZ contains PythonRational");
    check(ZZ.contains(Integer::make(3)) &&
              !ZZ.contains(Rational::make(3, 2)) &&
              ZZ.contains(Float::make("2.0")) &&
              !ZZ.contains(Float::make("2.5")) && !ZZ.contains(symbol("x")) &&
              !ZZ.contains(ExprPtr()),
          "ZZ contains ExprPtr");

    // QQ conversion/call/contains.
    check(QQ(5).str() == "5" && QQ(5, 2).str() == "5/2" &&
              QQ(PythonRational(6, 3)).str() == "2" && QQ().str() == "0",
          "QQ call overloads");
    check(QQ(Integer::make(4)).str() == "4", "QQ call expr");
    check(QQ.from_sympy(Rational::make(-6, 10)).str() == "-3/5",
          "QQ from normalized rational");
    check(QQ.from_sympy(Float::make("2.5")).str() == "5/2",
          "QQ from Float 2.5");
    check(QQ.from_sympy(Float::make("0.5")).str() == "1/2",
          "QQ from Float 0.5");
    check(QQ.from_sympy(Float::make("0.0")).str() == "0",
          "QQ from zero Float");
    check(caught_message([]() { (void)QQ.from_sympy(symbol("x")); }) ==
              "expected `Rational` object, got x",
          "QQ from symbol message");
    check_throws<BaseCoreError>([]() {
        (void)QQ.from_sympy(Integer::make_str("9223372036854775808"));
    }, "QQ from out-of-range Integer");
    check_throws<BaseCoreError>([]() {
        (void)QQ.from_sympy(Float::make("1e30"));
    }, "QQ from overflowing Float");
    check_throws<CoercionFailed>([]() { (void)QQ.from_sympy(ExprPtr()); },
                                 "QQ from null");
    check(QQ.contains(Integer::make(3)) &&
              QQ.contains(Rational::make(3, 2)) &&
              QQ.contains(Float::make("2.5")) && !QQ.contains(symbol("x")) &&
              !QQ.contains(ExprPtr()),
          "QQ contains ExprPtr");

    // Cross-domain conversion.
    check(ZZ.convert_from(5, ZZ) == 5, "ZZ convert_from ZZ");
    check(ZZ.convert_from(PythonRational(6, 3), QQ) == 2,
          "ZZ convert_from integral QQ");
    check_throws<CoercionFailed>([]() {
        (void)ZZ.convert_from(PythonRational(1, 2), QQ);
    }, "ZZ convert_from non-integral QQ");
    check_throws<CoercionFailed>([]() {
        (void)ZZ.convert_from(PythonRational(2, 1), ZZ);
    }, "ZZ convert_from wrong base");
    check_throws<CoercionFailed>([]() { (void)ZZ.convert_from(5, QQ); },
                                 "ZZ convert_from int wrong base");
    check(QQ.convert_from(-7, ZZ).str() == "-7", "QQ convert_from ZZ");
    check(QQ.convert_from(PythonRational(6, 3), QQ).str() == "2",
          "QQ convert_from QQ");
    check_throws<CoercionFailed>([]() { (void)QQ.convert_from(-7, QQ); },
                                 "QQ convert_from int wrong base");
    check_throws<CoercionFailed>([]() {
        (void)QQ.convert_from(PythonRational(2, 1), ZZ);
    }, "QQ convert_from rational wrong base");

    // ZZ arithmetic and overflow guards.
    check(ZZ.add(LL::max(), 0) == LL::max(), "ZZ add identity");
    check(ZZ.sub(LL::min(), 0) == LL::min(), "ZZ sub identity");
    check(ZZ.mul(LL::max(), 0) == 0, "ZZ mul zero");
    check_throws<BaseCoreError>([]() { (void)ZZ.add(LL::max(), 1); },
                                "ZZ add overflow");
    check_throws<BaseCoreError>([]() { (void)ZZ.sub(LL::min(), 1); },
                                "ZZ sub overflow");
    check_throws<BaseCoreError>([]() { (void)ZZ.mul(LL::min(), -1); },
                                "ZZ mul overflow");
    check_throws<BaseCoreError>([]() { (void)ZZ.neg(LL::min()); },
                                "ZZ neg overflow");
    check_throws<BaseCoreError>([]() { (void)ZZ.abs(LL::min()); },
                                "ZZ abs overflow");
    check_throws<DomainError>([]() { (void)ZZ.pow(2, -1); },
                              "ZZ negative power");
    check_throws<BaseCoreError>([]() { (void)ZZ.pow(2, 63); },
                                "ZZ pow overflow");
    check(ZZ.pow(0, 0) == 1 && ZZ.pow(0, 5) == 0 && ZZ.pow(1, 100) == 1 &&
              ZZ.pow(-1, LL::max()) == -1,
          "ZZ pow special bases");
    check(ZZ.quo(LL::min(), 1) == LL::min() &&
              ZZ.rem(LL::min(), -1) == 0,
          "ZZ division LLONG_MIN edge");
    check_throws<BaseCoreError>([]() { (void)ZZ.quo(LL::min(), -1); },
                                "ZZ quotient overflow");
    check_throws<DomainError>([]() { (void)ZZ.quo(1, 0); },
                              "ZZ quo zero");
    check_throws<DomainError>([]() { (void)ZZ.rem(1, 0); },
                              "ZZ rem zero");
    check_throws<DomainError>([]() { (void)ZZ.exquo(4, 0); },
                              "ZZ exquo zero");
    check_throws<ExactQuotientFailed>([]() { (void)ZZ.exquo(5, 2); },
                                      "ZZ exquo inexact");
    check(ZZ.gcd(0, 0) == 0 && ZZ.lcm(0, 5) == 0 &&
              ZZ.gcd(-4, 6) == 2 && ZZ.lcm(-4, 6) == 12,
          "ZZ gcd/lcm basics");
    check_throws<BaseCoreError>([]() { (void)ZZ.gcd(LL::min(), 0); },
                                "ZZ gcd overflow");
    check_throws<BaseCoreError>([]() {
        (void)ZZ.lcm(LL::max(), LL::max() - 1);
    }, "ZZ lcm overflow");
    long long s, t, g;
    std::tie(s, t, g) = ZZ.gcdex(0, 0);
    check(s == 0 && t == 0 && g == 0, "ZZ gcdex 0,0");
    std::tie(s, t, g) = ZZ.gcdex(0, 6);
    check(s == 0 && t == 1 && g == 6, "ZZ gcdex 0,6");
    std::tie(s, t, g) = ZZ.gcdex(6, 0);
    check(s == 1 && t == 0 && g == 6, "ZZ gcdex 6,0");
    std::tie(s, t, g) = ZZ.gcdex(-6, 0);
    check(s == -1 && t == 0 && g == 6, "ZZ gcdex -6,0");
    std::tie(s, t, g) = ZZ.gcdex(100, 2004);
    check(s == -20 && t == 1 && g == 4, "ZZ gcdex 100,2004");
    check(ZZ.invert(3, -5) == -3, "ZZ invert negative modulus");
    check_throws<NotInvertible>([]() { (void)ZZ.invert(2, 4); },
                                "ZZ invert zero divisor");
    check(caught_message([]() { (void)ZZ.invert(2, 4); }) == "zero divisor",
          "ZZ invert message");
    check(ZZ.revert(1) == 1 && ZZ.revert(-1) == -1,
          "ZZ revert units");
    check_throws<NotReversible>([]() { (void)ZZ.revert(2); },
                                "ZZ revert non-unit");
    check(ZZ.is_unit(1) && ZZ.is_unit(-1) && !ZZ.is_unit(2) &&
              !ZZ.is_unit(0),
          "ZZ is_unit");
    check(ZZ.half_gcdex(12, 8).first == 1 &&
              ZZ.half_gcdex(12, 8).second == 4,
          "ZZ half_gcdex");
    std::tie(g, s, t) = ZZ.cofactors(12, 8);
    check(g == 4 && s == 3 && t == 2, "ZZ cofactors");
    check(ZZ.sqrt(LL::max()) == 3037000499LL, "ZZ isqrt LLONG_MAX");
    check_throws<DomainError>([]() { (void)ZZ.sqrt(-1); }, "ZZ sqrt negative");
    check(!ZZ.is_square(-1) && ZZ.is_square(0) &&
              ZZ.is_square(3037000499LL * 3037000499LL) &&
              !ZZ.is_square(LL::max()),
          "ZZ is_square edges");
    long long root = 99;
    check(!ZZ.exsqrt(-4, root), "ZZ exsqrt negative");
    check(!ZZ.exsqrt(2, root), "ZZ exsqrt non-square");
    check(ZZ.exsqrt(9, root) && root == 3, "ZZ exsqrt square");
    check(ZZ.factorial(20) == 2432902008176640000LL, "ZZ factorial 20");
    check_throws<DomainError>([]() { (void)ZZ.factorial(-1); },
                              "ZZ factorial negative");
    check_throws<BaseCoreError>([]() { (void)ZZ.factorial(21); },
                                "ZZ factorial overflow");

    // PythonRational basics and error paths.
    PythonRational pr(6, 3);
    check(pr.numerator() == 2 && pr.denominator() == 1 && pr.str() == "2" &&
              pr.repr() == "MPQ(2,1)",
          "PythonRational normalization");
    check(PythonRational(5, -10).str() == "-1/2" &&
              PythonRational(-5, -10).str() == "1/2",
          "PythonRational sign normalization");
    check(PythonRational(-7, 3).int_value() == -2 &&
              PythonRational(-7, 3).floor_value() == -3 &&
              PythonRational(-7, 3).ceil_value() == -2,
          "PythonRational negative conversions");
    check(PythonRational(7, 3).int_value() == 2 &&
              PythonRational(7, 3).floor_value() == 2 &&
              PythonRational(7, 3).ceil_value() == 3,
          "PythonRational positive conversions");
    check_throws<BaseCoreError>([]() { PythonRational(1, 0); },
                                "PythonRational zero denominator");
    check_throws<BaseCoreError>([]() {
        PythonRational(LL::min(), -1);
    }, "PythonRational normalization overflow");
    check_throws<BaseCoreError>([]() {
        PythonRational(LL::max(), 1) + PythonRational(1, 1);
    }, "PythonRational add overflow");
    check_throws<BaseCoreError>([]() {
        PythonRational(LL::max(), 1) * PythonRational(2, 1);
    }, "PythonRational mul overflow");
    check_throws<BaseCoreError>([]() {
        PythonRational(1, 2) / PythonRational(0, 1);
    }, "PythonRational division by zero");
    check_throws<BaseCoreError>([]() { (void)PythonRational(LL::min()).neg(); },
                                "PythonRational neg overflow");
    check_throws<BaseCoreError>([]() { (void)PythonRational(LL::min()).abs(); },
                                "PythonRational abs overflow");
    check(PythonRational(2, 3).pow(-2).str() == "9/4",
          "PythonRational negative power");
    check(PythonRational(0, 1).pow(0).str() == "1" &&
              PythonRational(0, 1).pow(5).str() == "0",
          "PythonRational zero power");
    check(PythonRational(1, 1).pow(LL::min()).str() == "1" &&
              PythonRational(-1, 1).pow(LL::min()).str() == "1",
          "PythonRational unit huge power");
    check_throws<BaseCoreError>([]() { PythonRational(0, 1).pow(-1); },
                                "PythonRational zero negative power");
    check_throws<BaseCoreError>([]() { (void)PythonRational(2, 3).pow(40); },
                                "PythonRational power overflow");
    check_throws<BaseCoreError>([]() {
        (void)PythonRational(2, 3).pow(LL::min());
    }, "PythonRational LLONG_MIN power overflow");
    check_throws<BaseCoreError>([]() {
        (void)PythonRational(1, 3).pow(65);
    }, "PythonRational huge exponent guard");
    check(PythonRational(LL::max(), 1) > PythonRational(LL::max() - 1, 1) &&
              PythonRational(LL::max(), 1) > LL::max() - 1 &&
              !(LL::min() < PythonRational(LL::min(), 1)),
          "PythonRational overflow-safe comparisons");

    // QQ arithmetic/errors.
    check(QQ.zero().str() == "0" && QQ.one().str() == "1",
          "QQ zero/one");
    check(QQ.add(QQ(1, 2), QQ(1, 3)).str() == "5/6", "QQ add");
    check(QQ.exquo(QQ(2, 3), QQ(4, 9)).str() == "3/2", "QQ exquo");
    check(QQ.quo(QQ(2, 3), QQ(4, 9)).str() == "3/2", "QQ quo");
    check(QQ.rem(QQ(2, 3), QQ(4, 9)).str() == "0", "QQ rem zero");
    check(QQ.div(QQ(2, 3), QQ(4, 9)).first.str() == "3/2" &&
              QQ.div(QQ(2, 3), QQ(4, 9)).second.str() == "0",
          "QQ div");
    check_throws<BaseCoreError>([]() { (void)QQ.quo(QQ(1, 2), QQ(0)); },
                                "QQ quo zero");
    check_throws<BaseCoreError>([]() { (void)QQ.exquo(QQ(0), QQ(0)); },
                                "QQ exquo zero");
    check_throws<BaseCoreError>([]() { (void)QQ.div(QQ(1, 2), QQ(0)); },
                                "QQ div zero");
    check(QQ.numer(QQ(-6, 10)) == -3 && QQ.denom(QQ(-6, 10)) == 5,
          "QQ numer/denom");
    check(QQ.gcd(QQ(2, 3), QQ(4, 9)).str() == "2/9" &&
              QQ.lcm(QQ(2, 3), QQ(4, 9)).str() == "4/3",
          "QQ gcd/lcm");
    check(QQ.gcd(QQ(0), QQ(0)).str() == "0" &&
              QQ.lcm(QQ(0), QQ(3, 2)).str() == "0",
          "QQ zero gcd/lcm");
    std::tuple<PythonRational, PythonRational, PythonRational> qg =
        QQ.gcdex(QQ(0), QQ(3, 2));
    check(std::get<2>(qg).str() == "3/2", "QQ gcdex zero branch");
    check(QQ.is_square(QQ(9, 4)) && !QQ.is_square(QQ(11, 4)) &&
              !QQ.is_square(QQ(-9, 4)),
          "QQ is_square");
    PythonRational qroot;
    check(QQ.exsqrt(QQ(18, 8), qroot) && qroot.str() == "3/2",
          "QQ exsqrt");
    check(!QQ.exsqrt(QQ(-4, 9), qroot) && !QQ.exsqrt(QQ(2, 3), qroot),
          "QQ exsqrt None cases");
    check(QQ.revert(QQ(2, 3)).str() == "3/2", "QQ revert");
    check_throws<NotReversible>([]() { (void)QQ.revert(QQ(0)); },
                                "QQ revert zero");
    check(caught_message([]() { (void)QQ.revert(QQ(0)); }) ==
              "zero is not reversible",
          "QQ revert zero message");
    check(QQ.is_unit(QQ(2, 3)) && !QQ.is_unit(QQ(0)), "QQ is_unit");
    check_throws<NotInvertible>([]() {
        (void)QQ.invert(QQ(2, 3), QQ(4, 9));
    }, "QQ invert nonunit");
    check(QQ.canonical_unit(QQ(-2, 3)).str() == "-1" &&
              QQ.canonical_unit(QQ(2, 3)).str() == "1" &&
              QQ.canonical_unit(QQ(0)).str() == "1",
          "QQ canonical_unit");
    check(QQ.conjugate(QQ(-2, 3)).str() == "-2/3", "QQ conjugate");
    check_throws<DomainError>([]() { (void)QQ.sqrt(QQ(9, 4)); },
                              "QQ sqrt boundary");
    check_throws<BaseCoreError>([]() {
        (void)QQ.gcd(QQ(0), QQ(0));
        (void)QQ.gcd(QQ(1, LL::max()), QQ(1, LL::max() - 1));
    }, "QQ gcd denominator lcm overflow");
    check_throws<BaseCoreError>([]() {
        (void)QQ.lcm(QQ(LL::max(), 1), QQ(LL::max() - 1, 1));
    }, "QQ lcm numerator overflow");

    if (g_failures != 0) {
        std::cerr << "domains api failures: " << g_failures << "/" << g_checks
                  << "\n";
        return 1;
    }
    std::cout << "domains api: " << g_checks << " checks passed\n";
    return 0;
}