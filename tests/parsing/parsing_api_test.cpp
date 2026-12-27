// SymC++ tests/parsing/parsing_api_test.cpp
// Direct API tests for the parsing.sympify slice.
#include <cstddef>
#include <iostream>
#include <limits>
#include <map>
#include <string>

#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/symbol.hpp"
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

template <typename Exception, typename Fn>
void check_throws(Fn fn, const std::string& label) {
    ++g_checks;
    try {
        fn();
    } catch (const Exception&) {
        return;
    } catch (const std::exception& ex) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw wrong exception: " << ex.what()
                  << "\n";
        return;
    } catch (...) {
        ++g_failures;
        std::cerr << "FAIL: " << label << " threw a non-standard exception\n";
        return;
    }
    ++g_failures;
    std::cerr << "FAIL: " << label << " did not throw\n";
}

std::string nested_parens(std::size_t depth) {
    return std::string(depth, '(') + "x" + std::string(depth, ')');
}

}  // namespace

int main() {
    using namespace symcpp::parsing;

    // Transformation tables and names.
    {
        TransformationList standard = standard_transformations();
        check(standard.size() == 5, "standard_transformations size");
        check(standard[0] == Transformation::LambdaNotation &&
                  standard[1] == Transformation::AutoSymbol &&
                  standard[2] == Transformation::RepeatedDecimals &&
                  standard[3] == Transformation::AutoNumber &&
                  standard[4] == Transformation::FactorialNotation,
              "standard transformation order");
        TransformationList implicit = implicit_transformations();
        check(implicit.size() == 6 &&
                  implicit.back() ==
                      Transformation::ImplicitMultiplicationApplication,
              "implicit_transformations contents");
        TransformationList all = all_transformations();
        check(all.size() == 12 &&
                  all.back() == Transformation::Rationalize &&
                  all[9] == Transformation::ConvertEqualsSigns &&
                  all[10] == Transformation::FunctionExponentiation,
              "all_transformations contents");
        check(std::string(transformation_name(Transformation::LambdaNotation)) ==
                  "lambda_notation",
              "transformation_name lambda_notation");
        check(std::string(transformation_name(Transformation::AutoSymbol)) ==
                  "auto_symbol",
              "transformation_name auto_symbol");
        check(std::string(transformation_name(
                  Transformation::ImplicitMultiplicationApplication)) ==
                  "implicit_multiplication_application",
              "transformation_name implicit_multiplication_application");
        check(std::string(transformation_name(Transformation::Rationalize)) ==
                  "rationalize",
              "transformation_name rationalize");
    }

    // sympify overloads.
    {
        const ExprPtr x = symbol("x");
        check(sympify(x) == x, "sympify(ExprPtr) returns same expression");
        check_str(sympify("x+1"), "x + 1", "sympify(std::string)");
        check_str(sympify("x\n+1"), "x + 1", "sympify strips newlines");
        check_repr(sympify("x\ny"), "Symbol('xy')",
                   "sympify removes embedded newline");
        check_str(sympify("2*x+1"), "2*x + 1", "sympify 2*x+1");
        check_str(sympify("1/2"), "1/2", "sympify 1/2");
        check_str(sympify(42), "42", "sympify(int)");
        check_str(sympify(-7), "-7", "sympify(negative int)");
        const unsigned long long umax =
            std::numeric_limits<unsigned long long>::max();
        check_str(sympify(umax), "18446744073709551615", "sympify(unsigned max)");
        const long long lmin = std::numeric_limits<long long>::min();
        check_str(sympify(lmin), "-9223372036854775808", "sympify(long long min)");
        check_str(sympify(true), "True", "sympify(bool true)");
        check_str(sympify(false), "False", "sympify(bool false)");
        check_str(sympify(0.5), "0.500000000000000", "sympify(double)");
        check_str(sympify("x"), "x", "sympify(const char*)");
        const char* null_text = NULL;
        check_throws<SympifyError>([&] { sympify(null_text); },
                                   "sympify(null char*)");
        check_throws<SympifyError>([&] { sympify(std::string("1+")); },
                                   "sympify malformed");
        check_throws<SympifyError>([&] { sympify(std::string("")); },
                                   "sympify empty");
    }

    // Options and overloads.
    {
        SympifyOptions no_xor;
        no_xor.convert_xor = false;
        check_repr(sympify("x^y", no_xor), "Xor(Symbol('x'), Symbol('y'))",
                   "sympify convert_xor=false");
        SympifyOptions rational;
        rational.rational = true;
        check_str(sympify("0.1", rational), "1/10", "sympify rational 0.1");
        check_str(sympify("1.2[3]", rational), "37/30",
                  "sympify rational repeated decimal");
        SympifyOptions locals;
        locals.local_dict["x"] = Integer::make(2);
        locals.local_dict["pi"] = symbol("pi");
        check_str(sympify("x + pi", locals), "pi + 2", "sympify local_dict");
        SympifyOptions no_eval;
        no_eval.evaluate = false;
        check_throws<SympifyError>([&] { sympify("x+1", no_eval); },
                                   "sympify evaluate=false unsupported");
        ParseOptions parse_no_eval;
        parse_no_eval.evaluate = false;
        check_throws<ParseError>([&] { parse_expr("x+1", parse_no_eval); },
                                 "parse_expr evaluate=false unsupported");
        ParseOptions parse_locals;
        parse_locals.local_dict["x"] = Integer::make(3);
        check_str(parse_expr("x*y", parse_locals), "3*y", "parse_expr local_dict");
    }

    // parse_expr defaults and standard transformations.
    {
        check_str(parse_expr("x+y"), "x + y", "parse_expr x+y");
        check_str(parse_expr("2*x+1"), "2*x + 1", "parse_expr 2*x+1");
        check_repr(parse_expr("x^y"), "Xor(Symbol('x'), Symbol('y'))",
                   "parse_expr xor");
        check_str(parse_expr("2**3**2"), "512", "parse_expr right-assoc pow");
        check_str(parse_expr("2**-3"), "1/8", "parse_expr negative power");
        check_str(parse_expr("x!"), "factorial(x)", "parse_expr factorial");
        check_str(parse_expr("x!!"), "factorial2(x)", "parse_expr double factorial");
        check_str(parse_expr("1.2[3]"), "37/30", "parse_expr repeated decimal");
        check_str(parse_expr("2j"), "2*I", "parse_expr imaginary literal");
        check_str(parse_expr("log(x, 2)"), "log(x)/log(2)",
                  "parse_expr two-argument log");
        check_str(parse_expr("exp(log(x))"), "x", "parse_expr exp(log(x))");
        check_str(parse_expr("7 // 2"), "3", "parse_expr floor division");
        check_str(parse_expr("-7 // 2"), "-4", "parse_expr floor division negative");
        check_str(parse_expr("-7 % 2"), "1", "parse_expr modulo negative lhs");
        check_str(parse_expr("7 % -2"), "-1", "parse_expr modulo negative rhs");
        check_str(parse_expr("-7 % -2"), "-1", "parse_expr modulo both negative");
        check_str(parse_expr("~2"), "-3", "parse_expr bitwise invert int");
        check_str(parse_expr("~0"), "-1", "parse_expr bitwise invert zero");
        check_str(parse_expr("-1 & 3"), "3", "parse_expr bitwise and negative");
        check_str(parse_expr("-2 & -3"), "-4", "parse_expr bitwise and both negative");
        check_str(parse_expr("1 | 2"), "3", "parse_expr bitwise or");
        check_str(parse_expr("1 ^ 3"), "2", "parse_expr integer xor");
        check_repr(parse_expr("~x"), "Not(Symbol('x'))", "parse_expr ~x");
        check_repr(parse_expr("x & y"), "And(Symbol('x'), Symbol('y'))",
                   "parse_expr symbolic and");
        check_repr(parse_expr("x and y"), "Symbol('y')",
                   "parse_expr Python and returns operand");
        check_repr(parse_expr("x or y"), "Symbol('x')",
                   "parse_expr Python or returns operand");
        check_str(parse_expr("true"), "True", "parse_expr true");
        check_str(parse_expr("And()"), "True", "parse_expr And()");
        check_str(parse_expr("Or()"), "False", "parse_expr Or()");
        check_str(parse_expr("Not(True)"), "False", "parse_expr Not(True)");
        check_str(parse_expr("x # trailing comment"), "x",
                  "parse_expr skips comment");
        check_str(parse_expr("999999999999999999999999999999999999999999 + 1"),
                  "1000000000000000000000000000000000000000000",
                  "parse_expr big integer arithmetic");
    }

    // Implicit / all transformations.
    {
        ParseOptions implicit;
        implicit.transformations = implicit_transformations();
        check_str(parse_expr("2x+1", implicit), "2*x + 1",
                  "parse_implicit 2x+1");
        check_str(parse_expr("xy", implicit), "x*y", "parse_implicit xy");
        check_str(parse_expr("2(x+1)", implicit), "2*x + 2",
                  "parse_implicit 2(x+1)");
        check_repr(parse_expr("xI", implicit), "Symbol('xI')",
                   "parse_implicit xI is Greek name symbol");
        check_repr(parse_expr("exp x", implicit), "exp(Symbol('x'))",
                   "parse_implicit exp x");
        check_str(parse_expr("sqrt2", implicit), "2*q*r*s*t",
                  "parse_implicit sqrt2 split");
        check_str(parse_expr("exp**2 x", implicit), "exp(2*x)",
                  "parse_implicit exp**2 x");
        check_str(parse_expr("x y z", implicit), "x*y*z",
                  "parse_implicit x y z");
        ParseOptions all;
        all.transformations = all_transformations();
        check_str(parse_expr(".3x", all), "3*x/10",
                  "parse_all .3x rationalized");
        check_str(parse_expr("2x^2 + 1", all), "2*x**2 + 1",
                  "parse_all 2x^2 + 1");
        check_throws<ParseError>([&] { parse_expr("x = 1", all); },
                                 "parse_all equals sign Eq unsupported");
        check_throws<ParseError>([&] { parse_expr("lambda x: x", all); },
                                 "parse_all lambda unsupported");
    }

    // Constructors and numeric entry points through the parser.
    {
        check_str(sympify("Integer('5')"), "5", "parser Integer('5')");
        check_str(sympify("Integer(-5)"), "-5", "parser Integer(-5)");
        check_str(sympify("Rational(1, 0)"), "zoo", "parser Rational(1,0)");
        check_str(sympify("Rational('0.1')"), "1/10", "parser Rational('0.1')");
        check_str(sympify("Float('0.1')"), "0.100000000000000",
                  "parser Float('0.1')");
        check_repr(sympify("Float(2, 30)"), "Float('2.0', precision=103)",
                   "parser Float(2, 30)");
        check_str(sympify("Symbol('x y')"), "x y", "parser Symbol with space");
        check_repr(sympify("Symbol('x y')"), "Symbol('x y')",
                   "parser Symbol with space repr");
        {
            const ExprPtr escaped = parse_expr("Symbol('x\\n')");
            check_str(escaped, "x\n", "parser Symbol newline escape str");
            check_repr(escaped, "Symbol('x\\n')", "parser Symbol newline escape repr");
        }
        check_throws<ParseError>([&] { parse_expr("Integer('0x10')"); },
                                 "parser Integer('0x10') rejected");
        check_throws<SympifyError>([&] { sympify("Integer('0x10')"); },
                                   "sympify Integer('0x10') wraps");
        ParseOptions empty;
        empty.transformations.clear();
        check_throws<ParseError>([&] { parse_expr("x", empty); },
                                 "parse_expr without auto_symbol fails");
    }

    // Error boundary checks.
    {
        check_throws<ParseError>([&] { parse_expr("1+"); },
                                 "parse_expr trailing operator");
        check_throws<ParseError>([&] { parse_expr("01"); },
                                 "parse_expr leading zero literal");
        check_throws<ParseError>([&] { parse_expr("x y"); },
                                 "parse_expr adjacent names without implicit");
        check_throws<ParseError>([&] { parse_expr("x\ny"); },
                                 "parse_expr newline between expressions");
        check_throws<ParseError>([&] { parse_expr("sin(x)"); },
                                 "parse_expr unported callable");
        check_throws<ParseError>([&] { parse_expr("oo"); },
                                 "parse_expr oo unsupported");
        check_throws<ParseError>([&] { parse_expr("nan"); },
                                 "parse_expr nan unsupported");
        check_throws<ParseError>([&] { parse_expr("Symbol(x)"); },
                                 "parse_expr Symbol(non-string)");
        check_throws<ParseError>([&] { parse_expr("not x"); },
                                 "parse_expr top-level Python bool rejected");
        check_throws<ParseError>([&] { parse_expr("x < 1"); },
                                 "parse_expr comparison unsupported");
        check_throws<ParseError>([&] { parse_expr("x // 2"); },
                                 "parse_expr symbolic floor division");
        check_throws<ParseError>([&] { parse_expr("1 // 0"); },
                                 "parse_expr floor division by zero");
        check_throws<SympifyError>([&] { sympify("1+"); },
                                   "sympify wraps parse failure");
        check_throws<SympifyError>([&] { sympify("01"); },
                                   "sympify wraps leading zero failure");
        check_throws<ParseError>([&] { parse_expr("x = 1"); },
                                 "parse_expr bare equals unsupported");
        check_throws<ParseError>([&] { parse_expr("x!!!"); },
                                 "parse_expr triple factorial rejected");
        check_throws<ParseError>([&] { parse_expr("x***2"); },
                                 "parse_expr bad power operator");
        check_throws<ParseError>([&] { parse_expr("(x"); },
                                 "parse_expr unmatched paren");
        check_throws<ParseError>([&] { parse_expr("(x,) "); },
                                 "parse_expr tuple rejected");
        check_throws<ParseError>([&] { parse_expr("'hello'"); },
                                 "parse_expr top-level string rejected");
    }

    // Recursion guard: hostile nesting must throw, not overflow the stack.
    {
        check_throws<ParseError>([&] { parse_expr(nested_parens(1500)); },
                                 "parse_expr deep parentheses guard");
        std::string deep_unary(1500, '-');
        deep_unary += "x";
        check_throws<ParseError>([&] { parse_expr(deep_unary); },
                                 "parse_expr deep unary guard");
        std::string deep_calls;
        for (int i = 0; i < 700; ++i) deep_calls += "exp(";
        deep_calls += "x";
        deep_calls += std::string(700, ')');
        check_throws<ParseError>([&] { parse_expr(deep_calls); },
                                 "parse_expr deep call guard");
        check_str(parse_expr(nested_parens(32)), "x",
                  "parse_expr moderate parentheses accepted");
    }

    std::cout << "parsing api: " << (g_checks - g_failures) << "/" << g_checks
              << " passed\n";
    return g_failures == 0 ? 0 : 1;
}