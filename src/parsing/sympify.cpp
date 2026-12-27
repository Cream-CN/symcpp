// SymC++ parsing/sympify.cpp
// Port of sympy/core/sympify.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86), string and C++ value overloads.
#include "symcpp/parsing/sympify.hpp"

#include <string>

#include "symcpp/logic/boolalg.hpp"

namespace symcpp {
namespace parsing {

ExprPtr sympify(const std::string& text) {
    SympifyOptions options;
    return sympify(text, options);
}

ExprPtr sympify(const std::string& text, const SympifyOptions& options) {
    ParseOptions parse_options;
    parse_options.transformations = standard_transformations();
    if (options.rational) {
        parse_options.transformations.push_back(Transformation::Rationalize);
    }
    if (options.convert_xor) {
        parse_options.transformations.push_back(Transformation::ConvertXor);
    }
    parse_options.local_dict = options.local_dict;
    parse_options.evaluate = options.evaluate;

    std::string normalized;
    normalized.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '\n') normalized.push_back(text[i]);
    }

    try {
        return parse_expr(normalized, parse_options);
    } catch (const ParseError& ex) {
        throw SympifyError(std::string("could not parse input: ") + ex.what());
    }
}

ExprPtr sympify(const ExprPtr& expr) {
    if (!expr) {
        throw SympifyError("sympify: null expression");
    }
    return expr;
}

ExprPtr sympify(const char* text) {
    if (!text) {
        throw SympifyError("sympify: null string");
    }
    return sympify(std::string(text));
}

ExprPtr sympify(double value) {
    try {
        return Float::make_double(value);
    } catch (const BaseCoreError& ex) {
        throw SympifyError(std::string("sympify: ") + ex.what());
    }
}

ExprPtr sympify(bool value) {
    return value ? boolean_true() : boolean_false();
}

}  // namespace parsing
}  // namespace symcpp