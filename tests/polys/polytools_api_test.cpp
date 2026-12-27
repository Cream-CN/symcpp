// SymC++ tests/polys/polytools_api_test.cpp
// Direct API and error-path tests for the polys.polytools slice.
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/polys/polyerrors.hpp"
#include "symcpp/polys/polytools.hpp"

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

void check_eq(const std::string& got, const std::string& want,
              const std::string& what) {
    check(got == want, what + " (got [" + got + "], want [" + want + "])");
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
        std::cerr << "FAIL: " << label << " threw non-standard exception\n";
        return;
    }
    ++g_failures;
    std::cerr << "FAIL: " << label << " did not throw\n";
}

ExprPtr ex(const std::string& text) { return parsing::parse_expr(text); }

Poly P(const std::string& text, const std::vector<std::string>& gens = {},
       const std::string& domain = "") {
    return Poly::from_expr(ex(text), gens, domain);
}

std::string s(const PolyOrExpr& r) { return r.str(); }

}  // namespace

int main() {
    // Construction, generators, domain and term views.
    Poly f = P("x**2 + 2*x + 3", {"x"});
    check(f.gens().size() == 1 && f.gens()[0] == "x", "gens");
    check_eq(f.domain_name(), "ZZ", "auto domain ZZ");
    check(f.domain() != nullptr && f.domain()->is_IntegerRing(), "domain ptr");
    check_eq(f.str(), "Poly(x**2 + 2*x + 3, x, domain='ZZ')", "str");
    check_eq(f.repr(), f.str(), "repr alias");
    check_eq(printing::sstr(f.as_expr()), "x**2 + 2*x + 3", "as_expr");
    check(f.terms().size() == 3 && f.terms()[0].first[0] == 2,
          "terms lead monom");
    check(f.coeffs().size() == 3 && f.monoms()[0][0] == 2, "coeffs/monoms");
    check(f.as_dict().size() == 3 && f.as_dict()[std::vector<int>(1, 0)] == 3,
          "as_dict");
    check(f.length() == 3, "length");
    check(f.degree() == 2 && f.degree("x") == 2 && f.total_degree() == 2,
          "degrees");
    check(f.degree_list().size() == 1 && f.degree_list()[0] == 2,
          "degree_list");
    check_eq(printing::sstr(f.LC()), "1", "LC");
    check_eq(printing::sstr(f.TC()), "3", "TC");
    check(f.LM() == std::vector<int>(1, 2), "LM");
    check(f.LT().first == std::vector<int>(1, 2) &&
              printing::sstr(f.LT().second) == "1", "LT");
    check_eq(printing::sstr(f.coeff_monomial({1})), "2", "coeff_monomial");
    check_eq(printing::sstr(f.coeff_monomial({0})), "3", "coeff_monomial 0");
    check_eq(printing::sstr(f.coeff_monomial({5})), "0",
             "coeff_monomial missing");
    check(f.all_coeffs().size() == 3 && f.all_monoms().size() == 3 &&
              f.all_terms().size() == 3, "all_* sizes");
    check(f.all_monoms()[0] == std::vector<int>(1, 2), "all_monoms order");
    check(f.is_primitive() && f.is_sqf() && f.is_univariate() &&
              !f.is_multivariate() && !f.is_zero() && !f.is_one(),
          "basic flags");

    Poly g = P("y + x + y*x");
    check(g.gens() == std::vector<std::string>({"x", "y"}), "auto gens order");
    Poly h = P("z + b + a + x + y");
    check(h.gens() == std::vector<std::string>({"x", "y", "z", "a", "b"}),
          "auto gens priority");
    Poly yn = P("x*y + y", {"y", "x"});
    check_eq(yn.str(), "Poly(y*x + y, y, x, domain='ZZ')",
             "Poly printer uses generator order");
    Poly frac = P("x/2 + 1", {"x"});
    check_eq(frac.domain_name(), "QQ", "rational auto domain");
    check_eq(frac.str(), "Poly(1/2*x + 1, x, domain='QQ')", "poly str 1/2*x");
    check_eq(P("x + 1", {"x"}, "QQ").domain_name(), "QQ", "explicit QQ");
    check_eq(P("x + 1", {"x"}, "Q").domain_name(), "QQ", "Q alias");
    check_eq(P("x + 1", {"x"}, "Z").domain_name(), "ZZ", "Z alias");

    // Zero polynomial and constants.
    Poly z = P("0", {"x"});
    check(z.is_zero() && z.length() == 0 && z.as_dict().empty(), "zero flags");
    check(z.degree() == -1 && z.total_degree() == 0, "zero degrees");
    check(z.degree_list().size() == 1 && z.degree_list()[0] == -1,
          "zero degree_list");
    check(z.terms().size() == 1 &&
              z.terms()[0].first == std::vector<int>(1, 0) &&
              printing::sstr(z.terms()[0].second) == "0", "zero terms");
    check(z.coeffs().size() == 1 && printing::sstr(z.coeffs()[0]) == "0" &&
              z.monoms().size() == 1 &&
              z.monoms()[0] == std::vector<int>(1, 0),
          "zero coeffs/monoms");
    check(z.all_coeffs().size() == 1 && z.all_terms().size() == 1 &&
              z.all_monoms().size() == 1, "zero all_*");
    check_eq(printing::sstr(z.LC()), "0", "zero LC");
    check(z.is_ground() && z.is_linear() && z.is_sqf() && z.is_homogeneous(),
          "zero positive flags");
    check(!z.is_one() && !z.is_monic() && !z.is_primitive(), "zero negative");
    long long order = 0;
    check(z.homogeneous_order(order) && order == -1, "zero hom order -oo");
    check_eq(z.str(), "Poly(0, x, domain='ZZ')", "zero str");
    Poly c5 = P("5", {"x"});
    check(c5.degree() == 0 && c5.total_degree() == 0 && c5.is_ground() &&
              c5.is_linear() && c5.is_quadratic() && c5.is_monomial() &&
              c5.is_homogeneous() && c5.is_sqf(), "constant flags");
    check_eq(printing::sstr(c5.LC()), "5", "const LC");
    check(c5.homogeneous_order(order) && order == 0, "const hom order");
    Poly nothom = P("x**2 + 1", {"x"});
    check(!nothom.is_homogeneous() && !nothom.homogeneous_order(order),
          "nonhomogeneous");
    check(P("x*y + 2", {"x", "y"}).is_quadratic(), "quadratic total degree");
    check(!P("x*y*z", {"x", "y", "z"}).is_quadratic(),
          "cubic not quadratic");
    check(P("x*y", {"x", "y"}).is_multivariate() &&
              !P("x*y", {"x", "y"}).is_univariate(),
          "multivariate flags");

    // Static factories and from_dict.
    Poly dz = Poly::zero({"x"}, "QQ");
    check(dz.is_zero() && dz.domain_name() == "QQ", "Poly::zero");
    Poly one = Poly::one({"x"});
    check(one.is_one() && one.is_monic() && one.is_primitive(), "Poly::one");
    std::map<std::vector<int>, PythonRational> rep;
    rep[std::vector<int>{1}] = PythonRational(2);
    rep[std::vector<int>{0}] = PythonRational(3);
    Poly fd = Poly::from_dict({"x"}, rep);
    check_eq(fd.str(), "Poly(2*x + 3, x, domain='ZZ')", "from_dict");
    check_throws<PolynomialError>(
        []() {
            std::map<std::vector<int>, PythonRational> r;
            r[std::vector<int>{0, 0}] = PythonRational(1);
            (void)Poly::from_dict({"x"}, r);
        },
        "from_dict monom length");
    check_throws<PolynomialError>(
        []() {
            std::map<std::vector<int>, PythonRational> r;
            r[std::vector<int>{-1}] = PythonRational(1);
            (void)Poly::from_dict({"x"}, r);
        },
        "from_dict negative exponent");
    check_throws<GeneratorsNeeded>(
        []() {
            std::map<std::vector<int>, PythonRational> r;
            (void)Poly::from_dict({}, r);
        },
        "from_dict no gens");
    check_throws<GeneratorsNeeded>([]() { (void)Poly::zero({}); },
                                   "Poly::zero needs gens");
    check_throws<GeneratorsNeeded>([]() { (void)P("1 + 2"); },
                                   "from_expr no symbols");
    check_throws<GeneratorsError>([]() { (void)P("x", {"x", "x"}); },
                                  "duplicate gens");
    check_throws<GeneratorsError>([]() { (void)P("x", {""}); },
                                  "empty gen name");
    check_throws<OptionError>([]() { (void)P("x", {"x"}, "RR"); },
                              "unknown domain");
    check_throws<CoercionFailed>([]() { (void)P("x/2", {"x"}, "ZZ"); },
                                 "fraction in ZZ");
    check_throws<PolynomialError>([]() { (void)P("x**(-1)", {"x"}); },
                                  "negative power");
    check_throws<PolynomialError>([]() { (void)P("x**y", {"x", "y"}); },
                                  "symbolic power");
    check_throws<PolynomialError>([]() { (void)P("x + y", {"x"}); },
                                  "non-generator symbol");
    check_eq(P("(x + 1)*(x - 1)", {"x"}).str(),
             "Poly(x**2 - 1, x, domain='ZZ')", "expand product");
    check_eq(P("(x + y)**2", {"x", "y"}).str(),
             "Poly(x**2 + 2*x*y + y**2, x, y, domain='ZZ')", "expand square");
    check_eq(P("(x - 2)**3", {"x"}).str(),
             "Poly(x**3 - 6*x**2 + 12*x - 8, x, domain='ZZ')",
             "expand cube");

    // Arithmetic and domain unification.
    Poly a = P("x**2 + 1", {"x"});
    Poly b = P("2*x - 4", {"x"});
    check_eq(a.add(b).str(), "Poly(x**2 + 2*x - 3, x, domain='ZZ')", "add");
    check_eq(a.sub(b).str(), "Poly(x**2 - 2*x + 5, x, domain='ZZ')", "sub");
    check_eq(a.mul(b).str(),
             "Poly(2*x**3 - 4*x**2 + 2*x - 4, x, domain='ZZ')", "mul");
    check_eq(a.neg().str(), "Poly(-x**2 - 1, x, domain='ZZ')", "neg");
    check_eq(a.neg().abs().str(), "Poly(x**2 + 1, x, domain='ZZ')", "abs");
    check_eq(b.sqr().str(), "Poly(4*x**2 - 16*x + 16, x, domain='ZZ')",
             "sqr");
    check_eq(a.pow(2).str(), "Poly(x**4 + 2*x**2 + 1, x, domain='ZZ')",
             "pow");
    check_eq(P("x", {"x"}).pow(0).str(), "Poly(1, x, domain='ZZ')", "pow 0");
    check_throws<DomainError>(
        [&]() { (void)a.pow(-1); }, "pow negative");
    check_eq(a.add_ground(ex("1/2")).str(),
             "Poly(x**2 + 3/2, x, domain='QQ')", "add_ground escalates QQ");
    check_eq(a.sub_ground(ex("2")).str(), "Poly(x**2 - 1, x, domain='ZZ')",
             "sub_ground");
    check_eq(a.mul_ground(ex("3")).str(),
             "Poly(3*x**2 + 3, x, domain='ZZ')", "mul_ground");
    Poly qq = P("1/2*x - 2", {"x"});
    check_eq(a.add(qq).str(), "Poly(x**2 + 1/2*x - 1, x, domain='QQ')",
             "add promotes QQ");
    Poly yy = P("y + 1", {"y"});
    check_eq(P("x", {"x"}).add(yy).str(),
             "Poly(x + y + 1, x, y, domain='ZZ')", "add unify gens");

    // Division family.
    std::pair<Poly, Poly> qr = a.div(b);
    check_eq(qr.first.str(), "Poly(1/2*x + 1, x, domain='QQ')", "div q");
    check_eq(qr.second.str(), "Poly(5, x, domain='QQ')", "div r");
    check_eq(a.rem(b).str(), "Poly(5, x, domain='ZZ')",
             "rem retains ZZ when retractable");
    check_eq(a.quo(b).str(), "Poly(1/2*x + 1, x, domain='QQ')", "quo");
    check_eq(a.div(b, false).first.str(), "Poly(0, x, domain='ZZ')",
             "div auto false q");
    check_eq(a.div(b, false).second.str(), "Poly(x**2 + 1, x, domain='ZZ')",
             "div auto false r");
    check_eq(P("x**2 - 1", {"x"}).exquo(P("x - 1", {"x"})).str(),
             "Poly(x + 1, x, domain='ZZ')", "exquo ZZ");
    check_throws<ExactQuotientFailed>([&]() { (void)a.exquo(b); },
                                      "exquo failure type");
    try {
        (void)a.exquo(b);
        check(false, "exquo failure message missing");
    } catch (const ExactQuotientFailed& err) {
        check_eq(err.what(), "2*x - 4 does not divide x**2 + 1",
                 "exquo failure message");
    }
    Poly mf = P("x**2*y + x*y**2 + y", {"x", "y"});
    Poly mg = P("x*y + 1", {"x", "y"});
    std::pair<Poly, Poly> mqr = mf.div(mg);
    check_eq(mqr.first.str(), "Poly(x, x, y, domain='ZZ')", "multi div q");
    check_eq(mqr.second.str(), "Poly(x*y**2 - x + y, x, y, domain='ZZ')",
             "multi div r");
    check_eq(mf.rem(mg).str(), "Poly(x*y**2 - x + y, x, y, domain='ZZ')",
             "multi rem");
    check_eq(mf.quo(mg).str(), "Poly(x, x, y, domain='ZZ')", "multi quo");
    check_throws<DomainError>([&]() { (void)a.div(P("0", {"x"})); },
                              "div by zero");

    // gcd/lcm/cofactors/content/primitive/monic.
    Poly p1 = P("x**2 - 1", {"x"});
    Poly p2 = P("x**2 - 3*x + 2", {"x"});
    check_eq(p1.gcd(p2).str(), "Poly(x - 1, x, domain='ZZ')", "gcd");
    check_eq(p1.lcm(p2).str(),
             "Poly(x**3 - 2*x**2 - x + 2, x, domain='ZZ')", "lcm");
    std::pair<Poly, Poly> cf = p1.cofactors(p2);
    check_eq(cf.first.str(), "Poly(x + 1, x, domain='ZZ')", "cofactor f");
    check_eq(cf.second.str(), "Poly(x - 2, x, domain='ZZ')", "cofactor g");
    Poly qzero = P("0", {"x"}, "QQ");
    Poly qlin = P("2*x - 2", {"x"}, "QQ");
    check_eq(qzero.gcd(qlin).str(), "Poly(x - 1, x, domain='QQ')",
             "QQ zero gcd monic");
    std::pair<Poly, Poly> zcf = qzero.cofactors(qlin);
    check_eq(zcf.first.str(), "Poly(0, x, domain='QQ')",
             "QQ zero cofactors f");
    check_eq(zcf.second.str(), "Poly(2, x, domain='QQ')",
             "QQ zero cofactors g");
    Poly zzlin = P("2*x - 2", {"x"});
    check_eq(zzlin.gcd(P("0", {"x"})).str(),
             "Poly(2*x - 2, x, domain='ZZ')", "ZZ zero gcd keeps content");
    std::pair<Poly, Poly> zcf2 = zzlin.cofactors(P("0", {"x"}));
    check_eq(zcf2.first.str(), "Poly(1, x, domain='ZZ')", "ZZ zero cf f");
    check_eq(zcf2.second.str(), "Poly(0, x, domain='ZZ')", "ZZ zero cf g");
    check_eq(p1.lcm(P("0", {"x"})).str(), "Poly(0, x, domain='ZZ')",
             "lcm zero");
    check_throws<OperationNotSupported>(
        [&]() { (void)mf.gcd(mg); }, "multivariate gcd boundary");
    check_throws<OperationNotSupported>(
        [&]() { (void)mf.lcm(mg); }, "multivariate lcm boundary");
    check_throws<OperationNotSupported>(
        [&]() { (void)mf.cofactors(mg); }, "multivariate cofactors boundary");

    check_eq(printing::sstr(P("-6*x - 8", {"x"}).content()), "2",
             "content ZZ");
    std::pair<ExprPtr, Poly> prim = P("-6*x - 8", {"x"}).primitive();
    check_eq(printing::sstr(prim.first), "2", "primitive content");
    check_eq(prim.second.str(), "Poly(-3*x - 4, x, domain='ZZ')",
             "primitive part");
    Poly qcont = P("6/5*x + 4/5", {"x"}, "QQ");
    check_eq(printing::sstr(qcont.content()), "2/5", "content QQ");
    std::pair<ExprPtr, Poly> qprim = qcont.primitive();
    check_eq(qprim.second.str(), "Poly(3*x + 2, x, domain='QQ')",
             "primitive QQ");
    std::pair<ExprPtr, Poly> zprim = z.primitive();
    check_eq(printing::sstr(zprim.first), "0", "zero primitive content");
    check(zprim.second.is_zero(), "zero primitive part");
    check(!P("2*x + 2", {"x"}, "QQ").is_primitive(), "QQ is_primitive");
    check_eq(P("2*x - 2", {"x"}).monic().str(),
             "Poly(x - 1, x, domain='QQ')", "monic auto QQ");
    check_eq(P("2*x - 2", {"x"}).monic(false).str(),
             "Poly(x - 1, x, domain='ZZ')", "monic auto false integral");
    check_throws<ExactQuotientFailed>(
        [&]() { (void)P("3*x**2 + 4*x + 2", {"x"}).monic(false); },
        "monic auto false ring failure");
    check_eq(P("0", {"x"}, "QQ").monic().str(),
             "Poly(0, x, domain='QQ')", "zero monic QQ");
    check_eq(P("0", {"x"}).monic(false).str(),
             "Poly(0, x, domain='ZZ')", "zero monic ZZ");

    // diff / eval / homogenize.
    check_eq(a.diff().str(), "Poly(2*x, x, domain='ZZ')", "diff default");
    check_eq(a.diff(0, 2).str(), "Poly(2, x, domain='ZZ')", "diff second");
    check_eq(a.diff("x", 0).str(), "Poly(x**2 + 1, x, domain='ZZ')",
             "diff zero order");
    check_throws<PolynomialError>([&]() { (void)a.diff(3); },
                                  "diff invalid gen");
    check_throws<DomainError>([&]() { (void)a.diff(0, -1); },
                              "diff negative order");
    check_eq(P("x**2*y + y", {"x", "y"}).diff("x").str(),
             "Poly(2*x*y, x, y, domain='ZZ')", "multi diff x");
    check_eq(P("x**2*y + y", {"x", "y"}).diff("y").str(),
             "Poly(x**2 + 1, x, y, domain='ZZ')", "multi diff y");

    Poly e1 = P("x**2 + y", {"x", "y"});
    PolyOrExpr er = e1.eval("x", 2LL);
    check(er.is_poly(), "eval partial returns Poly");
    check_eq(er.as_poly().str(), "Poly(y + 4, y, domain='ZZ')", "eval partial");
    check_eq(printing::sstr(er.as_expr()), "y + 4", "eval as_expr");
    PolyOrExpr er2 = er.as_poly().eval("y", ex("3"));
    check(!er2.is_poly() && s(er2) == "7", "eval fully returns Expr");
    check_throws<DomainError>([&]() { (void)er2.as_poly(); },
                              "as_poly on Expr result");
    check_eq(s(P("x + y", {"x", "y"}).eval("x", ex("1/2"))),
             "Poly(y + 1/2, y, domain='QQ')", "eval fraction promotes QQ");
    check_throws<DomainError>(
        [&]() { (void)e1.eval("x", ex("1/2"), false); },
        "eval auto false fraction error");
    check_throws<PolynomialError>([&]() { (void)e1.eval("z", 1LL); },
                                  "eval invalid gen");

    check_eq(P("x**2 + y", {"x", "y"}).homogenize("z").str(),
             "Poly(x**2 + y*z, x, y, z, domain='ZZ')", "homogenize new gen");
    check_eq(P("x**2 + 1", {"x"}).homogenize("x").str(),
             "Poly(x**2, x, domain='ZZ')",
             "homogenize existing gen overwrite collision");
    check_eq(P("0", {"x", "y"}).homogenize("z").str(),
             "Poly(0, x, y, z, domain='ZZ')", "homogenize zero");

    // Square-free part and predicates.
    Poly sf1 = P("x**2 - 1", {"x"});
    Poly sf2 = P("x**2 - 2*x + 1", {"x"});
    Poly sf3 = P("x**3 - 2*x**2 + x", {"x"});
    check(sf1.is_sqf() && !sf2.is_sqf() && !sf3.is_sqf(), "is_sqf values");
    check(z.is_sqf() && c5.is_sqf(), "zero/const is_sqf");
    check(P("x*y", {"x", "y"}).is_sqf(), "monomial multivariate is_sqf");
    check_eq(sf2.sqf_part().str(), "Poly(x - 1, x, domain='ZZ')",
             "sqf_part repeated root");
    check_eq(sf3.sqf_part().str(), "Poly(x**2 - x, x, domain='ZZ')",
             "sqf_part cubic");
    check_eq(c5.sqf_part().str(), "Poly(1, x, domain='ZZ')",
             "sqf_part constant");
    check_eq(z.sqf_part().str(), "Poly(0, x, domain='ZZ')",
             "sqf_part zero");
    check_eq(P("x**3 - 2*x**2 + x", {"x"}, "QQ").sqf_part().str(),
             "Poly(x**2 - x, x, domain='QQ')", "sqf_part QQ monic");
    check_throws<OperationNotSupported>([&]() { (void)e1.sqf_part(); },
                                        "multivariate sqf_part boundary");
    check_throws<OperationNotSupported>([&]() { (void)e1.is_sqf(); },
                                        "multivariate is_sqf boundary");
    Poly e1zero = P("0", {"x", "y"});
    check(e1zero.is_sqf() && e1zero.sqf_part().is_zero(),
          "multivariate zero sqf no throw");

    // Resultant and discriminant (univariate).
    check_eq(printing::sstr(P("x**2 - 1", {"x"}).resultant(
                 P("x + 2", {"x"}))),
             "3", "resultant");
    check_eq(printing::sstr(P("x**2 - 1", {"x"}).discriminant()), "4",
             "discriminant quadratic");
    check_eq(printing::sstr(P("x**2 + 1", {"x"}).discriminant()), "-4",
             "discriminant x^2+1");
    check_eq(printing::sstr(P("x**3 - 6*x**2 + 11*x - 6", {"x"})
                                .discriminant()),
             "4", "discriminant cubic");
    check_eq(printing::sstr(P("x - 1", {"x"}).discriminant()), "1",
             "discriminant linear");
    check_eq(printing::sstr(c5.discriminant()), "0",
             "discriminant constant");
    check_eq(printing::sstr(z.discriminant()), "0", "discriminant zero");
    check_eq(printing::sstr(z.resultant(P("x - 1", {"x"}))), "0",
             "resultant zero");
    check_eq(printing::sstr(P("3", {"x"}).resultant(P("5", {"x"}))), "1",
             "resultant constants");
    check_throws<MultivariatePolynomialError>(
        [&]() { (void)mf.resultant(mg); }, "multivariate resultant boundary");
    check_throws<MultivariatePolynomialError>(
        [&]() { (void)mf.discriminant(); },
        "multivariate discriminant boundary");

    // Equality, hash, wrapper and PolyOrExpr construction.
    check(f.eq(ex("x**2 + 2*x + 3")) && !f.eq(ex("x + 1")), "eq Expr");
    check(f == P("3 + 2*x + x**2", {"x"}), "operator== expanded");
    check(f != P("x**2 + 2*x + 3", {"x"}, "QQ"), "domain matters in ==");
    check(f.hash() == P("x**2 + 2*x + 3", {"x"}).hash(), "hash stable");
    check_eq(poly(ex("x**2 + 1"), {"x"}).str(), a.str(), "poly wrapper");
    PolyOrExpr wrapped(ex("x + 1"));
    check(!wrapped.is_poly() && wrapped.str() == "x + 1", "PolyOrExpr expr");
    check_eq(printing::sstr(wrapped.as_expr()), "x + 1",
             "PolyOrExpr as_expr");
    PolyOrExpr wpoly(P("x + 1", {"x"}));
    check(wpoly.is_poly() &&
              wpoly.as_poly().str() == "Poly(x + 1, x, domain='ZZ')",
          "PolyOrExpr poly");

    if (g_failures != 0) {
        std::cerr << "polytools api failures: " << g_failures << "/"
                  << g_checks << "\n";
        return 1;
    }
    std::cout << "polytools api: " << g_checks << " checks passed\n";
    return 0;
}