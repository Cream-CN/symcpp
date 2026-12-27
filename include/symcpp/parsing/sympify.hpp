// SymC++ parsing/sympify.hpp
// Port of sympy/parsing/sympy_parser.py and sympy/core/sympify.py
// (frozen upstream: 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// Slice: Python-style tokenizer, the token transformations defined by
// sympy_parser.py, expression evaluation for the core/function/boolalg nodes
// already ported to SymC++, and the sympify entry points.
//
// Known slice boundaries (see docs/symcpp-mapping.md): evaluate=False,
// custom global_dict, keyword arguments, comparison/relational operators,
// Eq/Lambda/undefined Function, oo/nan, functions from not-yet-ported SymPy
// modules, and non-integer // or % are rejected with ParseError / SympifyError.
// Python `and`/`or` evaluate both operands eagerly and return an operand;
// `not` is only meaningful in boolean call arguments because a top-level
// Python bool has no Expr representation.  No Python runtime or Boost type is
// exposed here.
#ifndef SYMCPP_PARSING_SYMPIFY_HPP
#define SYMCPP_PARSING_SYMPIFY_HPP

#include <cstddef>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"

namespace symcpp {
namespace parsing {

// Raised when tokenisation, token transformations or expression evaluation
// fails (upstream TokenError / SyntaxError / untranslatable token stream).
class ParseError : public BaseCoreError {
public:
    explicit ParseError(const std::string& message) : BaseCoreError(message) {}
};

// Raised when sympify() cannot convert its input
// (sympy.core.sympify.SympifyError).
class SympifyError : public BaseCoreError {
public:
    explicit SympifyError(const std::string& message) : BaseCoreError(message) {}
};

// Names of the transformations in sympy_parser.py::_transformation, in the
// exact upstream order (0..11).
enum class Transformation {
    LambdaNotation = 0,
    AutoSymbol = 1,
    RepeatedDecimals = 2,
    AutoNumber = 3,
    FactorialNotation = 4,
    ImplicitMultiplicationApplication = 5,
    ConvertXor = 6,
    ImplicitApplication = 7,
    ImplicitMultiplication = 8,
    ConvertEqualsSigns = 9,
    FunctionExponentiation = 10,
    Rationalize = 11
};

typedef std::vector<Transformation> TransformationList;

// standard_transformations = (lambda_notation, auto_symbol,
// repeated_decimals, auto_number, factorial_notation)
TransformationList standard_transformations();

// The first six transformations, matching parse_expr(..., transformations="implicit").
TransformationList implicit_transformations();

// All twelve transformations, matching parse_expr(..., transformations="all").
TransformationList all_transformations();

const char* transformation_name(Transformation transformation);

// Options for parse_expr().  Defaults mirror parse_expr() in sympy_parser.py:
// standard_transformations, empty local_dict, evaluate=True.
struct ParseOptions {
    TransformationList transformations;
    std::map<std::string, ExprPtr> local_dict;
    bool evaluate;

    ParseOptions();
};

// Options for sympify() on strings.  Defaults mirror sympify() in
// sympy/core/sympify.py: convert_xor=True, rational=False, evaluate=True.
struct SympifyOptions {
    std::map<std::string, ExprPtr> local_dict;
    bool convert_xor;
    bool rational;
    bool evaluate;

    SympifyOptions();
};

// sympy.parsing.sympy_parser.parse_expr
ExprPtr parse_expr(const std::string& text);
ExprPtr parse_expr(const std::string& text, const ParseOptions& options);

// sympy.core.sympify.sympify on strings.  sympify() strips newlines before
// calling parse_expr(), exactly like upstream.
ExprPtr sympify(const std::string& text);
ExprPtr sympify(const std::string& text, const SympifyOptions& options);

// sympify() for an already constructed SymPy expression.
ExprPtr sympify(const ExprPtr& expr);

// sympify() for C strings.  A null pointer raises SympifyError.
ExprPtr sympify(const char* text);

// sympify() for numbers and booleans (mirrors Python int / float / bool).
ExprPtr sympify(double value);
ExprPtr sympify(bool value);

namespace detail {

inline ExprPtr sympify_integral(long long value, std::true_type) {
    return Integer::make(value);
}

inline ExprPtr sympify_integral(unsigned long long value, std::false_type) {
    return Integer::make_str(std::to_string(value));
}

template <typename T>
ExprPtr sympify_integral(T value) {
    typedef std::integral_constant<bool, std::is_signed<T>::value> IsSigned;
    typedef typename std::conditional<IsSigned::value, long long,
                                      unsigned long long>::type Wide;
    return sympify_integral(static_cast<Wide>(value), IsSigned());
}

}  // namespace detail

template <typename T,
          typename std::enable_if<std::is_integral<T>::value &&
                                      !std::is_same<T, bool>::value,
                                  int>::type = 0>
ExprPtr sympify(T value) {
    return detail::sympify_integral(value);
}

}  // namespace parsing

// Convenience exports matching `from sympy import sympify, parse_expr`.
using parsing::parse_expr;
using parsing::sympify;

}  // namespace symcpp

#endif  // SYMCPP_PARSING_SYMPIFY_HPP