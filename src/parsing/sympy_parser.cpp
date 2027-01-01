// SymC++ parsing/sympy_parser.cpp
// Port of sympy/parsing/sympy_parser.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86).
//
// The upstream pipeline tokenizes Python source, applies a configurable
// sequence of token transformations and evaluates the resulting expression
// with Python's eval().  This implementation performs the same token
// transformations and evaluates the transformed token stream directly for
// the expression nodes that have been ported to SymC++.
#include "symcpp/parsing/sympify.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/multiprecision/cpp_int.hpp>

#include "core/rat_internal.hpp"
#include "symcpp/functions/combinatorial/factorials.hpp"
#include "symcpp/functions/elementary/exponential.hpp"
#include "symcpp/logic/boolalg.hpp"
#include "symcpp/sets/sets.hpp"
#include "sympy_global_names.hpp"

namespace symcpp {
namespace parsing {
namespace {

namespace core_detail = ::symcpp::detail;
using core_detail::cpp_int;

const int kMaxRecursionDepth = 512;

thread_local int g_recursion_depth = 0;

class RecursionGuard {
public:
    explicit RecursionGuard(const char* what) : what_(what) {
        if (g_recursion_depth >= kMaxRecursionDepth) {
            throw ParseError(std::string("parsing: maximum recursion depth exceeded in ") +
                             what_);
        }
        ++g_recursion_depth;
    }
    ~RecursionGuard() { --g_recursion_depth; }

private:
    RecursionGuard(const RecursionGuard&) = delete;
    RecursionGuard& operator=(const RecursionGuard&) = delete;
    const char* what_;
};

// ---------------------------------------------------------------------------
// Small string / identifier helpers
// ---------------------------------------------------------------------------

bool is_ascii_alpha(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_ascii_digit(unsigned char c) { return c >= '0' && c <= '9'; }

bool is_ascii_alnum(unsigned char c) {
    return is_ascii_alpha(c) || is_ascii_digit(c);
}

std::string ascii_lower(std::string s) {
    for (std::size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 'A' && c <= 'Z') s[i] = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

std::string ascii_trim(const std::string& s) {
    std::size_t begin = 0;
    std::size_t end = s.size();
    while (begin < end) {
        unsigned char c = static_cast<unsigned char>(s[begin]);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v') {
            ++begin;
        } else {
            break;
        }
    }
    while (end > begin) {
        unsigned char c = static_cast<unsigned char>(s[end - 1]);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v') {
            --end;
        } else {
            break;
        }
    }
    return s.substr(begin, end - begin);
}

bool is_sympy_global_name(const std::string& name) {
    std::size_t lo = 0;
    std::size_t hi = parsing_detail::kSymPyGlobalNamesCount;
    while (lo < hi) {
        std::size_t mid = lo + (hi - lo) / 2;
        int cmp = name.compare(parsing_detail::kSymPyGlobalNames[mid]);
        if (cmp == 0) return true;
        if (cmp < 0) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return false;
}

bool is_builtin_function_name(const std::string& name) {
    static const char* const kNames[] = {
        "__import__", "abs", "aiter", "all", "anext", "any", "ascii", "bin",
        "breakpoint", "callable", "chr", "compile", "delattr", "dir", "divmod",
        "eval", "exec", "format", "getattr", "globals", "hasattr", "hash", "hex",
        "id", "input", "isinstance", "issubclass", "iter", "len", "locals",
        "max", "min", "next", "oct", "open", "ord", "pow", "print", "repr",
        "round", "setattr", "sorted", "sum", "vars"
    };
    const std::size_t n = sizeof(kNames) / sizeof(kNames[0]);
    for (std::size_t i = 0; i < n; ++i) {
        if (name == kNames[i]) return true;
    }
    return false;
}

bool is_known_global_name(const std::string& name) {
    return is_sympy_global_name(name) || is_builtin_function_name(name);
}

bool is_noncallable_constant(const std::string& name) {
    static const char* const kNames[] = {
        "E", "I", "pi", "zoo", "oo", "nan", "Infinity", "NegativeInfinity",
        "ComplexInfinity", "NaN", "EmptySet", "UniversalSet",
        "EulerGamma", "Catalan", "GoldenRatio", "TribonacciConstant",
        "true", "false", "__version__"
    };
    const std::size_t n = sizeof(kNames) / sizeof(kNames[0]);
    for (std::size_t i = 0; i < n; ++i) {
        if (name == kNames[i]) return true;
    }
    return false;
}

bool is_global_callable_name(const std::string& name,
                             const std::map<std::string, ExprPtr>& local_dict) {
    if (local_dict.find(name) != local_dict.end()) return false;
    if (!is_known_global_name(name)) return false;
    if (is_noncallable_constant(name)) return false;
    return true;
}

bool is_python_keyword(const std::string& name) {
    static const char* const kKeywords[] = {
        "False", "None", "True", "and", "as", "assert", "async", "await",
        "break", "class", "continue", "def", "del", "elif", "else", "except",
        "finally", "for", "from", "global", "if", "import", "in", "is",
        "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try",
        "while", "with", "yield"
    };
    const std::size_t n = sizeof(kKeywords) / sizeof(kKeywords[0]);
    for (std::size_t i = 0; i < n; ++i) {
        if (name == kKeywords[i]) return true;
    }
    return false;
}

bool is_greek_small_letter_name(const std::string& token_name) {
    std::string lower = ascii_lower(token_name);
    std::size_t lo = 0;
    std::size_t hi = parsing_detail::kGreekSmallLetterNamesCount;
    while (lo < hi) {
        std::size_t mid = lo + (hi - lo) / 2;
        int cmp = lower.compare(parsing_detail::kGreekSmallLetterNames[mid]);
        if (cmp == 0) return true;
        if (cmp < 0) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return false;
}

bool token_splittable(const std::string& token_name) {
    if (token_name.find('_') != std::string::npos) return false;
    if (is_greek_small_letter_name(token_name)) return false;
    return token_name.size() > 1;
}

// ---------------------------------------------------------------------------
// Tokens and lexer
// ---------------------------------------------------------------------------

enum class TokenType {
    Number,
    Name,
    String,
    Op,
    Newline,
    Endmarker,
    ErrorToken
};

struct Token {
    TokenType type;
    std::string value;
};

typedef std::vector<Token> TokenList;

Token make_number(const std::string& s) {
    Token t;
    t.type = TokenType::Number;
    t.value = s;
    return t;
}

Token make_name(const std::string& s) {
    Token t;
    t.type = TokenType::Name;
    t.value = s;
    return t;
}

Token make_string(const std::string& s) {
    Token t;
    t.type = TokenType::String;
    t.value = s;
    return t;
}

Token make_op(const std::string& s) {
    Token t;
    t.type = TokenType::Op;
    t.value = s;
    return t;
}

bool is_plain_op(const Token& t, const char* op) {
    return t.type == TokenType::Op && t.value == op;
}

bool is_plain_name(const Token& t) { return t.type == TokenType::Name; }

void append_utf8(std::string& out, unsigned long cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

class Lexer {
public:
    explicit Lexer(const std::string& source) : s_(source), pos_(0), bracket_depth_(0) {}

    TokenList tokenize() {
        TokenList tokens;
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_]);
            if (c == ' ' || c == '\t' || c == '\f' || c == '\r') {
                ++pos_;
                continue;
            }
            if (c == '\\' && pos_ + 1 < s_.size() && s_[pos_ + 1] == '\n') {
                pos_ += 2;
                continue;
            }
            if (c == '\\' && pos_ + 2 < s_.size() && s_[pos_ + 1] == '\r' &&
                s_[pos_ + 2] == '\n') {
                pos_ += 3;
                continue;
            }
            if (c == '\n') {
                ++pos_;
                if (bracket_depth_ == 0 && !tokens.empty() &&
                    tokens.back().type != TokenType::Newline) {
                    Token t;
                    t.type = TokenType::Newline;
                    tokens.push_back(t);
                }
                continue;
            }
            if (c == '#') {
                while (pos_ < s_.size() && s_[pos_] != '\n') ++pos_;
                continue;
            }
            // String prefixes: r/R/u/U/b/B (f-strings are not supported).
            if (is_ascii_alpha(c) && pos_ + 1 < s_.size() &&
                (s_[pos_ + 1] == '\'' || s_[pos_ + 1] == '"')) {
                char prefix = static_cast<char>(c);
                if (prefix == 'f' || prefix == 'F') {
                    throw ParseError("parsing: f-strings are not supported");
                }
                if (prefix == 'r' || prefix == 'R' || prefix == 'u' || prefix == 'U' ||
                    prefix == 'b' || prefix == 'B') {
                    bool raw = (prefix == 'r' || prefix == 'R');
                    ++pos_;
                    tokens.push_back(scan_string(raw));
                    continue;
                }
            }
            if (c == '\'' || c == '"') {
                tokens.push_back(scan_string(false));
                continue;
            }
            if (is_ascii_digit(c) || (c == '.' && pos_ + 1 < s_.size() &&
                                      is_ascii_digit(static_cast<unsigned char>(s_[pos_ + 1])))) {
                tokens.push_back(scan_number());
                continue;
            }
            if (is_ascii_alpha(c) || c == '_' || c >= 0x80) {
                tokens.push_back(scan_name());
                continue;
            }
            tokens.push_back(scan_operator());
        }
        if (tokens.empty() || tokens.back().type != TokenType::Newline) {
            Token nl;
            nl.type = TokenType::Newline;
            tokens.push_back(nl);
        }
        Token end;
        end.type = TokenType::Endmarker;
        tokens.push_back(end);
        return tokens;
    }

private:
    const std::string& s_;
    std::size_t pos_;
    int bracket_depth_;

    Token scan_name() {
        std::size_t start = pos_;
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_]);
            if (is_ascii_alnum(c) || c == '_' || c >= 0x80) {
                ++pos_;
            } else {
                break;
            }
        }
        return make_name(s_.substr(start, pos_ - start));
    }

    void scan_digits(const char* what, bool& had_digit) {
        had_digit = false;
        bool last_underscore = false;
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (is_ascii_digit(static_cast<unsigned char>(c))) {
                had_digit = true;
                last_underscore = false;
                ++pos_;
            } else if (c == '_') {
                if (!had_digit || last_underscore || pos_ + 1 >= s_.size() ||
                    !is_ascii_digit(static_cast<unsigned char>(s_[pos_ + 1]))) {
                    throw ParseError(std::string("parsing: invalid ") + what +
                                     " literal (misplaced underscore)");
                }
                last_underscore = true;
                ++pos_;
            } else {
                break;
            }
        }
    }

    Token scan_number() {
        const std::size_t start = pos_;
        if (s_[pos_] == '0' && pos_ + 1 < s_.size() &&
            (s_[pos_ + 1] == 'x' || s_[pos_ + 1] == 'X' || s_[pos_ + 1] == 'o' ||
             s_[pos_ + 1] == 'O' || s_[pos_ + 1] == 'b' || s_[pos_ + 1] == 'B')) {
            char kind = s_[pos_ + 1];
            pos_ += 2;
            const bool hex = (kind == 'x' || kind == 'X');
            const bool oct = (kind == 'o' || kind == 'O');
            bool had_digit = false;
            bool last_underscore = false;
            while (pos_ < s_.size()) {
                char c = s_[pos_];
                bool ok = false;
                if (hex) {
                    ok = hex_value(c) >= 0;
                } else if (oct) {
                    ok = (c >= '0' && c <= '7');
                } else {
                    ok = (c == '0' || c == '1');
                }
                if (ok) {
                    had_digit = true;
                    last_underscore = false;
                    ++pos_;
                } else if (c == '_') {
                    if (!had_digit || last_underscore || pos_ + 1 >= s_.size()) {
                        throw ParseError("parsing: invalid based integer literal");
                    }
                    char next = s_[pos_ + 1];
                    bool next_ok = hex ? (hex_value(next) >= 0)
                                       : (oct ? (next >= '0' && next <= '7')
                                              : (next == '0' || next == '1'));
                    if (!next_ok) {
                        throw ParseError("parsing: invalid based integer literal");
                    }
                    last_underscore = true;
                    ++pos_;
                } else {
                    break;
                }
            }
            if (!had_digit || last_underscore) {
                throw ParseError("parsing: invalid based integer literal");
            }
            return make_number(s_.substr(start, pos_ - start));
        }

        bool had_dot = false;
        bool had_int_digits = false;
        if (s_[pos_] != '.') {
            scan_digits("decimal", had_int_digits);
            if (!had_int_digits) throw ParseError("parsing: invalid decimal literal");
        }
        if (pos_ < s_.size() && s_[pos_] == '.') {
            had_dot = true;
            ++pos_;
            if (pos_ < s_.size() && s_[pos_] == '_') {
                throw ParseError("parsing: invalid decimal literal (misplaced underscore)");
            }
            if (pos_ < s_.size() && is_ascii_digit(static_cast<unsigned char>(s_[pos_]))) {
                bool had_frac = false;
                scan_digits("decimal", had_frac);
            }
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            // Python's number regex only consumes the exponent marker when a
            // digit follows (optionally after a sign); "2exp(x)" tokenizes as
            // NUMBER 2 + NAME exp, not as a malformed exponent.
            std::size_t look = pos_ + 1;
            if (look < s_.size() && (s_[look] == '+' || s_[look] == '-')) ++look;
            if (look < s_.size() &&
                is_ascii_digit(static_cast<unsigned char>(s_[look]))) {
                ++pos_;
                if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
                bool had_exp = false;
                scan_digits("decimal", had_exp);
            }
            (void)had_dot;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'j' || s_[pos_] == 'J')) {
            ++pos_;
        }
        return make_number(s_.substr(start, pos_ - start));
    }

    Token scan_string(bool raw) {
        const char quote = s_[pos_];
        bool triple = false;
        if (pos_ + 2 < s_.size() && s_[pos_ + 1] == quote && s_[pos_ + 2] == quote) {
            triple = true;
            pos_ += 3;
        } else {
            ++pos_;
        }
        std::string out;
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (triple) {
                if (c == quote && pos_ + 2 < s_.size() && s_[pos_ + 1] == quote &&
                    s_[pos_ + 2] == quote) {
                    pos_ += 3;
                    return make_string(out);
                }
            } else {
                if (c == quote) {
                    ++pos_;
                    return make_string(out);
                }
                if (c == '\n' || c == '\r') {
                    throw ParseError("parsing: unterminated string literal");
                }
            }
            if (c == '\\') {
                if (raw) {
                    out.push_back(c);
                    ++pos_;
                    if (pos_ < s_.size()) {
                        out.push_back(s_[pos_]);
                        ++pos_;
                    }
                    continue;
                }
                if (pos_ + 1 < s_.size() && s_[pos_ + 1] == '\n') {
                    pos_ += 2;
                    continue;
                }
                if (pos_ + 2 < s_.size() && s_[pos_ + 1] == '\r' && s_[pos_ + 2] == '\n') {
                    pos_ += 3;
                    continue;
                }
                ++pos_;
                if (pos_ >= s_.size()) {
                    throw ParseError("parsing: unterminated string literal");
                }
                char e = s_[pos_++];
                switch (e) {
                    case '\n': break;
                    case '\\': out.push_back('\\'); break;
                    case '\'': out.push_back('\''); break;
                    case '"': out.push_back('"'); break;
                    case 'a': out.push_back('\a'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'v': out.push_back('\v'); break;
                    case 'x': {
                        if (pos_ + 1 >= s_.size()) {
                            throw ParseError("parsing: truncated \\x escape");
                        }
                        int h1 = hex_value(s_[pos_]);
                        int h2 = hex_value(s_[pos_ + 1]);
                        if (h1 < 0 || h2 < 0) {
                            throw ParseError("parsing: invalid \\x escape");
                        }
                        out.push_back(static_cast<char>((h1 << 4) | h2));
                        pos_ += 2;
                        break;
                    }
                    case 'u':
                    case 'U': {
                        std::size_t n = (e == 'u') ? 4 : 8;
                        if (pos_ + n > s_.size()) {
                            throw ParseError("parsing: truncated unicode escape");
                        }
                        unsigned long cp = 0;
                        for (std::size_t k = 0; k < n; ++k) {
                            int hv = hex_value(s_[pos_ + k]);
                            if (hv < 0) throw ParseError("parsing: invalid unicode escape");
                            cp = (cp << 4) | static_cast<unsigned long>(hv);
                        }
                        pos_ += n;
                        if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
                            throw ParseError("parsing: invalid unicode escape");
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        if (e >= '0' && e <= '7') {
                            unsigned long val = static_cast<unsigned long>(e - '0');
                            for (int k = 0; k < 2 && pos_ < s_.size() &&
                                            s_[pos_] >= '0' && s_[pos_] <= '7';
                                 ++k) {
                                val = val * 8 + static_cast<unsigned long>(s_[pos_] - '0');
                                ++pos_;
                            }
                            out.push_back(static_cast<char>(val & 0xFF));
                        } else {
                            out.push_back('\\');
                            out.push_back(e);
                        }
                        break;
                }
                continue;
            }
            out.push_back(c);
            ++pos_;
        }
        throw ParseError("parsing: unterminated string literal");
    }

    Token scan_operator() {
        char c = s_[pos_];
        if (pos_ + 1 < s_.size()) {
            char d = s_[pos_ + 1];
            if ((c == '*' && d == '*') || (c == '/' && d == '/') || (c == '=' && d == '=') ||
                (c == '!' && d == '=') || (c == '<' && d == '=') ||
                (c == '>' && d == '=') || (c == '<' && d == '<') ||
                (c == '>' && d == '>')) {
                std::string op;
                op.push_back(c);
                op.push_back(d);
                pos_ += 2;
                return make_op(op);
            }
        }
        if (c == '(' || c == '[' || c == '{') {
            ++bracket_depth_;
            ++pos_;
            return make_op(std::string(1, c));
        }
        if (c == ')' || c == ']' || c == '}') {
            if (bracket_depth_ > 0) --bracket_depth_;
            ++pos_;
            return make_op(std::string(1, c));
        }
        if (c == '+' || c == '-' || c == '*' || c == '/' || c == '%' || c == ',' ||
            c == ':' || c == '.' || c == '=' || c == '<' || c == '>' || c == '&' ||
            c == '|' || c == '^' || c == '~' || c == '@') {
            ++pos_;
            return make_op(std::string(1, c));
        }
        ++pos_;
        Token t;
        t.type = TokenType::ErrorToken;
        t.value = std::string(1, c);
        return t;
    }
};

// ---------------------------------------------------------------------------
// Token transformations (sympy_parser.py)
// ---------------------------------------------------------------------------

typedef std::map<std::string, ExprPtr> LocalMap;

TokenList _add_factorial_tokens(const std::string& name, const TokenList& result) {
    if (result.empty() || result.back().value == "(") {
        throw ParseError("parsing: invalid factorial syntax");
    }
    TokenList beginning;
    beginning.push_back(make_name(name));
    beginning.push_back(make_op("("));
    const Token end = make_op(")");

    int diff = 0;
    const int length = static_cast<int>(result.size());
    for (int index = 0; index < length; ++index) {
        const Token& token = result[static_cast<std::size_t>(length - index - 1)];
        int i = length - index - 1;
        if (token.value == ")") {
            ++diff;
        } else if (token.value == "(") {
            --diff;
        }
        if (diff == 0) {
            TokenList out;
            if (i - 1 >= 0 && result[static_cast<std::size_t>(i - 1)].type == TokenType::Name) {
                out.insert(out.end(), result.begin(), result.begin() + (i - 1));
                out.insert(out.end(), beginning.begin(), beginning.end());
                out.insert(out.end(), result.begin() + (i - 1), result.end());
            } else {
                out.insert(out.end(), result.begin(), result.begin() + i);
                out.insert(out.end(), beginning.begin(), beginning.end());
                out.insert(out.end(), result.begin() + i, result.end());
            }
            out.push_back(end);
            return out;
        }
    }
    return result;
}

TokenList transform_factorial_notation(const TokenList& tokens) {
    TokenList result;
    int nfactorial = 0;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const Token& tok = tokens[i];
        if (tok.type == TokenType::Op && tok.value == "!") {
            ++nfactorial;
        } else if (tok.type == TokenType::ErrorToken) {
            if (tok.value == "!") {
                ++nfactorial;
            } else {
                nfactorial = 0;
                result.push_back(make_op(tok.value));
            }
        } else {
            if (nfactorial == 1) {
                result = _add_factorial_tokens("factorial", result);
            } else if (nfactorial == 2) {
                result = _add_factorial_tokens("factorial2", result);
            } else if (nfactorial > 2) {
                throw ParseError("parsing: factorial syntax error");
            }
            nfactorial = 0;
            result.push_back(tok);
        }
    }
    return result;
}

TokenList transform_convert_xor(const TokenList& tokens) {
    TokenList result;
    result.reserve(tokens.size());
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const Token& tok = tokens[i];
        if (tok.type == TokenType::Op && tok.value == "^") {
            result.push_back(make_op("**"));
        } else {
            result.push_back(tok);
        }
    }
    return result;
}

bool repeated_decimal_digits(const std::string& s) {
    if (s.empty()) return false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || c == '_')) return false;
    }
    return true;
}

TokenList transform_repeated_decimals(const TokenList& tokens) {
    TokenList result;
    TokenList num;
    for (std::size_t ti = 0; ti < tokens.size(); ++ti) {
        const Token& tok = tokens[ti];
        if (tok.type == TokenType::Number) {
            const std::string lower = ascii_lower(tok.value);
            if (num.empty() && tok.value.find('.') != std::string::npos &&
                lower.find('e') == std::string::npos &&
                lower.find('j') == std::string::npos) {
                num.push_back(tok);
            } else if (repeated_decimal_digits(tok.value) &&
                       (num.size() == 2 ||
                        (num.size() == 3 && repeated_decimal_digits(num.back().value)))) {
                num.push_back(tok);
            } else {
                num.clear();
            }
        } else if (tok.type == TokenType::Op) {
            if (tok.value == "[" && num.size() == 1) {
                num.push_back(make_op("["));
            } else if (tok.value == "]" && num.size() >= 3) {
                num.push_back(make_op("]"));
            } else if (tok.value == "." && num.empty()) {
                num.push_back(make_number("0."));
            } else {
                num.clear();
            }
        } else {
            num.clear();
        }

        result.push_back(tok);

        if (!num.empty() && num.back().value == "]") {
            result.erase(result.end() - static_cast<std::ptrdiff_t>(num.size()), result.end());
            std::string decimal = num[0].value;
            std::size_t dot = decimal.find('.');
            if (dot == std::string::npos) {
                throw ParseError("parsing: invalid repeated decimal");
            }
            std::string pre = decimal.substr(0, dot);
            std::string post = decimal.substr(dot + 1);
            std::string repetend = num[2].value;
            if (num.size() == 5) repetend += num[3].value;

            pre.erase(std::remove(pre.begin(), pre.end(), '_'), pre.end());
            post.erase(std::remove(post.begin(), post.end(), '_'), post.end());
            repetend.erase(std::remove(repetend.begin(), repetend.end(), '_'), repetend.end());

            std::string zeros(post.size(), '0');
            std::size_t post_start = post.find_first_not_of('0');
            post = (post_start == std::string::npos) ? std::string() : post.substr(post_start);
            std::size_t rep_start = repetend.find_first_not_of('0');
            std::string repetends = (rep_start == std::string::npos) ? std::string()
                                                                     : repetend.substr(rep_start);
            std::string a = pre.empty() ? "0" : pre;
            std::string b = post.empty() ? "0" : post;
            std::string c = "1" + zeros;
            std::string d = repetends;
            std::string e = std::string(repetend.size(), '9') + zeros;

            static const char* const kSeq[] = {"(", "Integer", "(", NULL, ")", "+", "Rational",
                                               "(", NULL, ",", NULL, ")", "+", "Rational", "(",
                                               NULL, ",", NULL, ")", ")"};
            TokenList seq;
            const std::string vals[5] = {a, b, c, d, e};
            int number_index = 0;
            for (std::size_t k = 0; k < sizeof(kSeq) / sizeof(kSeq[0]); ++k) {
                if (kSeq[k] == NULL) {
                    seq.push_back(make_number(vals[number_index++]));
                } else {
                    const std::string item = kSeq[k];
                    if (item == "(" || item == ")" || item == "+" || item == ",") {
                        seq.push_back(make_op(item));
                    } else {
                        seq.push_back(make_name(item));
                    }
                }
            }
            result.insert(result.end(), seq.begin(), seq.end());
            num.clear();
        }
    }
    return result;
}

TokenList transform_auto_number(const TokenList& tokens) {
    TokenList result;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const Token& tok = tokens[i];
        if (tok.type != TokenType::Number) {
            result.push_back(tok);
            continue;
        }
        std::string number = tok.value;
        TokenList postfix;
        if (!number.empty() && (number.back() == 'j' || number.back() == 'J')) {
            number.erase(number.end() - 1);
            postfix.push_back(make_op("*"));
            postfix.push_back(make_name("I"));
        }
        const bool hex_prefix = number.size() >= 2 && number[0] == '0' &&
                                (number[1] == 'x' || number[1] == 'X');
        const bool is_float = number.find('.') != std::string::npos ||
                              ((number.find('e') != std::string::npos ||
                                number.find('E') != std::string::npos) &&
                               !hex_prefix);
        TokenList seq;
        if (is_float) {
            seq.push_back(make_name("Float"));
            seq.push_back(make_op("("));
            seq.push_back(make_string(number));
            seq.push_back(make_op(")"));
        } else {
            seq.push_back(make_name("Integer"));
            seq.push_back(make_op("("));
            seq.push_back(make_number(number));
            seq.push_back(make_op(")"));
        }
        result.insert(result.end(), seq.begin(), seq.end());
        result.insert(result.end(), postfix.begin(), postfix.end());
    }
    return result;
}

TokenList transform_rationalize(const TokenList& tokens) {
    TokenList result;
    bool passed_float = false;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        Token tok = tokens[i];
        if (tok.type == TokenType::Name) {
            if (tok.value == "Float") {
                passed_float = true;
                tok.value = "Rational";
            }
            result.push_back(tok);
        } else if (passed_float &&
                   (tok.type == TokenType::Number || tok.type == TokenType::String)) {
            passed_float = false;
            if (tok.type == TokenType::Number) {
                tok.type = TokenType::String;
            }
            result.push_back(tok);
        } else {
            result.push_back(tok);
        }
    }
    return result;
}

bool auto_symbol_reserved(const std::string& name) {
    return name == "True" || name == "False" || name == "None" ||
           is_python_keyword(name);
}

TokenList transform_auto_symbol(const TokenList& tokens, const LocalMap& local_dict) {
    TokenList result;
    Token prev;
    prev.type = TokenType::ErrorToken;
    prev.value = "";
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const Token& tok = tokens[i];
        const Token* next = (i + 1 < tokens.size()) ? &tokens[i + 1] : NULL;
        if (tok.type == TokenType::Name) {
            const std::string& name = tok.value;
            const bool next_is_paren_call =
                next != NULL && next->type == TokenType::Op && next->value == "(";
            const bool prev_is_dot = prev.type == TokenType::Op && prev.value == ".";
            const bool keyword_arg =
                prev.type == TokenType::Op && (prev.value == "(" || prev.value == ",") &&
                next != NULL && next->type == TokenType::Op && next->value == "=";
            if (auto_symbol_reserved(name) || prev_is_dot || keyword_arg ||
                local_dict.find(name) != local_dict.end()) {
                result.push_back(tok);
                continue;
            }
            if (is_known_global_name(name)) {
                result.push_back(tok);
                continue;
            }
            result.push_back(make_name(next_is_paren_call ? "Function" : "Symbol"));
            result.push_back(make_op("("));
            result.push_back(make_string(name));
            result.push_back(make_op(")"));
        } else {
            result.push_back(tok);
        }
        prev = tok;
    }
    return result;
}

TokenList transform_lambda_notation(const TokenList& tokens) {
    if (tokens.empty()) return tokens;
    TokenList result;
    if (tokens[0].type == TokenType::Name && tokens[0].value == "lambda") {
        const std::size_t tok_len = tokens.size();
        if (tok_len == 2 ||
            (tok_len == 3 && tokens[1].type == TokenType::Newline)) {
            result.insert(result.end(), tokens.begin(), tokens.end());
            return result;
        }
        if (tok_len > 2) {
            result.push_back(make_name("Lambda"));
            result.push_back(make_op("("));
            result.push_back(make_op("("));
            result.push_back(make_op(")"));
            result.push_back(make_op(")"));
            bool flag = false;
            for (std::size_t i = 1; i < tokens.size(); ++i) {
                Token tok = tokens[i];
                if (tok.type == TokenType::Op && tok.value == ":") {
                    tok.value = ",";
                    flag = true;
                }
                if (!flag && tok.type == TokenType::Op &&
                    (tok.value == "*" || tok.value == "**")) {
                    throw ParseError("parsing: starred arguments in lambda not supported");
                }
                if (flag) {
                    result.insert(result.end() - 1, tok);
                } else {
                    result.insert(result.end() - 2, tok);
                }
            }
            return result;
        }
    }
    result.insert(result.end(), tokens.begin(), tokens.end());
    return result;
}

TokenList transform_split_symbols(const TokenList& tokens, const LocalMap& local_dict) {
    TokenList result;
    bool split = false;
    bool split_previous = false;
    for (std::size_t ti = 0; ti < tokens.size(); ++ti) {
        const Token& tok = tokens[ti];
        if (split_previous) {
            split_previous = false;
            continue;
        }
        if (tok.type == TokenType::Name && (tok.value == "Symbol" || tok.value == "Function")) {
            split = true;
        } else if (split && tok.type == TokenType::String) {
            const std::string symbol = tok.value;
            if (token_splittable(symbol)) {
                if (result.size() < 2 || result[result.size() - 2].type != TokenType::Name) {
                    throw ParseError("parsing: malformed Symbol token stream");
                }
                const std::string tok_type = result[result.size() - 2].value;
                result.resize(result.size() - 2);

                // Decode UTF-8 code points so global/local single-character
                // names and Unicode digits match Python's per-character loop.
                std::size_t i = 0;
                while (i < symbol.size()) {
                    unsigned char first = static_cast<unsigned char>(symbol[i]);
                    std::size_t len = 1;
                    if (first >= 0xF0 && i + 3 < symbol.size()) len = 4;
                    else if (first >= 0xE0 && i + 2 < symbol.size()) len = 3;
                    else if (first >= 0xC0 && i + 1 < symbol.size()) len = 2;
                    std::string ch = symbol.substr(i, len);
                    if (local_dict.find(ch) != local_dict.end() || is_known_global_name(ch)) {
                        result.push_back(make_name(ch));
                        i += len;
                    } else if (len == 1 && ch[0] >= '0' && ch[0] <= '9') {
                        std::string chars;
                        while (i < symbol.size() && symbol[i] >= '0' && symbol[i] <= '9') {
                            chars.push_back(symbol[i]);
                            ++i;
                        }
                        result.push_back(make_name("Number"));
                        result.push_back(make_op("("));
                        result.push_back(make_string(chars));
                        result.push_back(make_op(")"));
                    } else {
                        const std::string use = (i + len == symbol.size()) ? tok_type : "Symbol";
                        result.push_back(make_name(use));
                        result.push_back(make_op("("));
                        result.push_back(make_string(ch));
                        result.push_back(make_op(")"));
                        i += len;
                    }
                }
                split = false;
                split_previous = true;
                continue;
            } else {
                split = false;
            }
        }
        result.push_back(tok);
    }
    return result;
}

// Item used by the implicit_* helpers (mirrors ParenthesisGroup and
// AppliedFunction in sympy_parser.py).
struct Item {
    enum Kind { Plain, Group, Applied } kind;
    Token token;          // Plain or Applied.function
    TokenList tokens;     // Group contents (including outer parens)
    TokenList args;       // Applied args (including outer parens)

    static Item plain(const Token& t) {
        Item item;
        item.kind = Plain;
        item.token = t;
        return item;
    }
    static Item group(const TokenList& t) {
        Item item;
        item.kind = Group;
        item.tokens = t;
        return item;
    }
    static Item applied(const Token& function, const TokenList& a) {
        Item item;
        item.kind = Applied;
        item.token = function;
        item.args = a;
        return item;
    }

    TokenList expand() const {
        TokenList out;
        if (kind == Applied) {
            out.push_back(token);
            out.insert(out.end(), args.begin(), args.end());
        } else if (kind == Plain) {
            out.push_back(token);
        } else {
            out.insert(out.end(), tokens.begin(), tokens.end());
        }
        return out;
    }
};

typedef std::vector<Item> ItemList;

bool item_is_plain_op(const Item& item, const char* op) {
    return item.kind == Item::Plain && item.token.type == TokenType::Op &&
           item.token.value == op;
}

bool item_is_plain_name(const Item& item) {
    return item.kind == Item::Plain && item.token.type == TokenType::Name;
}

TokenList flatten_items(const ItemList& items) {
    TokenList out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        TokenList part = items[i].expand();
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

ItemList group_parentheses_items(
    const TokenList& tokens, const LocalMap& local_dict,
    const std::function<TokenList(const TokenList&)>& recursor) {
    RecursionGuard guard("parenthesis grouping");
    (void)local_dict;
    ItemList result;
    std::vector<TokenList> stacks;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const Token& token = tokens[i];
        if (token.type == TokenType::Op) {
            if (token.value == "(") {
                stacks.push_back(TokenList());
            } else if (token.value == ")") {
                if (stacks.empty()) {
                    throw ParseError("parsing: Mismatched parentheses");
                }
                stacks.back().push_back(token);
                TokenList stack = stacks.back();
                stacks.pop_back();
                if (!stacks.empty()) {
                    stacks.back().insert(stacks.back().end(), stack.begin(), stack.end());
                } else {
                    TokenList inner(stack.begin() + 1, stack.end() - 1);
                    inner = recursor(inner);
                    TokenList paren_group;
                    paren_group.push_back(stack.front());
                    paren_group.insert(paren_group.end(), inner.begin(), inner.end());
                    paren_group.push_back(stack.back());
                    result.push_back(Item::group(paren_group));
                }
                continue;
            }
        }
        if (!stacks.empty()) {
            stacks.back().push_back(token);
        } else {
            result.push_back(Item::plain(token));
        }
    }
    if (!stacks.empty()) {
        throw ParseError("parsing: Mismatched parentheses");
    }
    return result;
}

bool token_callable(const Token& tok, const LocalMap& local_dict) {
    if (tok.type != TokenType::Name) return false;
    return is_global_callable_name(tok.value, local_dict);
}

ItemList apply_functions(const ItemList& tokens, const LocalMap& local_dict) {
    ItemList result;
    bool has_symbol = false;
    Token symbol;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const Item& tok = tokens[i];
        if (tok.kind == Item::Group) {
            if (has_symbol && token_callable(symbol, local_dict)) {
                if (result.empty() || result.back().kind != Item::Plain) {
                    throw ParseError("parsing: malformed implicit function stream");
                }
                result.back() = Item::applied(symbol, tok.tokens);
                has_symbol = false;
            } else {
                for (std::size_t k = 0; k < tok.tokens.size(); ++k) {
                    result.push_back(Item::plain(tok.tokens[k]));
                }
            }
        } else {
            if (tok.kind == Item::Plain && tok.token.type == TokenType::Name) {
                has_symbol = true;
                symbol = tok.token;
            } else {
                has_symbol = false;
            }
            result.push_back(tok);
        }
    }
    return result;
}

TokenList implicit_multiplication_impl(const TokenList& tokens, const LocalMap& local_dict) {
    std::function<TokenList(const TokenList&)> recursor =
        [&local_dict](const TokenList& inner) {
            return implicit_multiplication_impl(inner, local_dict);
        };
    ItemList grouped = group_parentheses_items(tokens, local_dict, recursor);
    ItemList applied = apply_functions(grouped, local_dict);

    ItemList result;
    bool skip = false;
    for (std::size_t i = 0; i + 1 < applied.size(); ++i) {
        const Item& tok = applied[i];
        const Item& next = applied[i + 1];
        result.push_back(tok);
        if (skip) {
            skip = false;
            continue;
        }
        if (item_is_plain_op(tok, ".") && item_is_plain_name(next)) {
            skip = true;
            continue;
        }
        if (tok.kind == Item::Applied) {
            if (next.kind == Item::Applied) {
                result.push_back(Item::plain(make_op("*")));
            } else if (item_is_plain_op(next, "(")) {
                if (tok.token.value == "Function") {
                    result.back().token.value = "Symbol";
                }
                result.push_back(Item::plain(make_op("*")));
            } else if (item_is_plain_name(next)) {
                result.push_back(Item::plain(make_op("*")));
            }
        } else {
            if (item_is_plain_op(tok, ")")) {
                if (next.kind == Item::Applied) {
                    result.push_back(Item::plain(make_op("*")));
                } else if (item_is_plain_name(next)) {
                    result.push_back(Item::plain(make_op("*")));
                } else if (item_is_plain_op(next, "(")) {
                    result.push_back(Item::plain(make_op("*")));
                }
            } else if (item_is_plain_name(tok) && !token_callable(tok.token, local_dict)) {
                if (next.kind == Item::Applied) {
                    result.push_back(Item::plain(make_op("*")));
                } else if (item_is_plain_name(next) && token_callable(next.token, local_dict)) {
                    result.push_back(Item::plain(make_op("*")));
                } else if (item_is_plain_op(next, "(")) {
                    result.push_back(Item::plain(make_op("*")));
                } else if (item_is_plain_name(next)) {
                    result.push_back(Item::plain(make_op("*")));
                }
            }
        }
    }
    if (!applied.empty()) result.push_back(applied.back());
    return flatten_items(result);
}

TokenList implicit_application_impl(const TokenList& tokens, const LocalMap& local_dict) {
    std::function<TokenList(const TokenList&)> recursor =
        [&local_dict](const TokenList& inner) {
            return implicit_application_impl(inner, local_dict);
        };
    ItemList grouped = group_parentheses_items(tokens, local_dict, recursor);
    ItemList applied = apply_functions(grouped, local_dict);

    ItemList result;
    int append_paren = 0;
    int skip = 0;
    bool exponent_skip = false;
    for (std::size_t i = 0; i + 1 < applied.size(); ++i) {
        const Item& tok = applied[i];
        const Item& next = applied[i + 1];
        result.push_back(tok);
        const bool tok_plain_name = item_is_plain_name(tok);
        const bool next_is_op_or_end =
            next.kind == Item::Plain &&
            (next.token.type == TokenType::Op || next.token.type == TokenType::Endmarker ||
             next.token.type == TokenType::Newline);
        if (tok_plain_name && !next_is_op_or_end) {
            if (token_callable(tok.token, local_dict)) {
                result.push_back(Item::plain(make_op("(")));
                ++append_paren;
            }
        } else if (tok_plain_name && item_is_plain_op(next, "**")) {
            if (token_callable(tok.token, local_dict)) {
                exponent_skip = true;
            }
        } else if (exponent_skip) {
            if (tok.kind == Item::Applied || item_is_plain_op(tok, "*")) {
                if (!item_is_plain_op(next, "*")) {
                    if (!item_is_plain_op(next, "(")) {
                        result.push_back(Item::plain(make_op("(")));
                        ++append_paren;
                    }
                    exponent_skip = false;
                }
            }
        } else if (append_paren) {
            if (next.kind == Item::Plain && next.token.type == TokenType::Op &&
                (next.token.value == "^" || next.token.value == "**" ||
                 next.token.value == "*")) {
                skip = 1;
                continue;
            }
            if (skip) {
                --skip;
                continue;
            }
            result.push_back(Item::plain(make_op(")")));
            --append_paren;
        }
    }
    if (!applied.empty()) result.push_back(applied.back());
    for (int k = 0; k < append_paren; ++k) {
        result.push_back(Item::plain(make_op(")")));
    }
    return flatten_items(result);
}

TokenList function_exponentiation_impl(const TokenList& tokens, const LocalMap& local_dict) {
    TokenList result;
    TokenList exponent;
    bool consuming_exponent = false;
    int level = 0;
    for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
        Token tok = tokens[i];
        const Token& next = tokens[i + 1];
        if (tok.type == TokenType::Name && is_plain_op(next, "**")) {
            if (token_callable(tok, local_dict)) consuming_exponent = true;
        } else if (consuming_exponent) {
            if (tok.type == TokenType::Name && tok.value == "Function") {
                tok.value = "Symbol";
            }
            exponent.push_back(tok);
            if (tok.type == TokenType::Op && next.type == TokenType::Op &&
                tok.value == ")" && next.value == "(") {
                consuming_exponent = false;
            }
            if (tok.type == TokenType::Op && next.type == TokenType::Op &&
                tok.value == "*" && next.value == "(") {
                consuming_exponent = false;
                if (!exponent.empty()) exponent.pop_back();
            }
            continue;
        } else if (!exponent.empty() && !consuming_exponent) {
            if (tok.type == TokenType::Op) {
                if (tok.value == "(") ++level;
                else if (tok.value == ")") --level;
            }
            if (level == 0) {
                result.push_back(tok);
                result.insert(result.end(), exponent.begin(), exponent.end());
                exponent.clear();
                continue;
            }
        }
        result.push_back(tok);
    }
    if (!tokens.empty()) result.push_back(tokens.back());
    if (!exponent.empty()) result.insert(result.end(), exponent.begin(), exponent.end());
    return result;
}

TokenList transform_implicit_multiplication(const TokenList& tokens, const LocalMap& local_dict) {
    return implicit_multiplication_impl(tokens, local_dict);
}

TokenList transform_implicit_application(const TokenList& tokens, const LocalMap& local_dict) {
    return implicit_application_impl(tokens, local_dict);
}

TokenList transform_implicit_multiplication_application(const TokenList& tokens,
                                                        const LocalMap& local_dict) {
    TokenList result = transform_split_symbols(tokens, local_dict);
    result = transform_implicit_multiplication(result, local_dict);
    result = transform_implicit_application(result, local_dict);
    result = function_exponentiation_impl(result, local_dict);
    return result;
}

TokenList transform_function_exponentiation(const TokenList& tokens,
                                            const LocalMap& local_dict) {
    return function_exponentiation_impl(tokens, local_dict);
}

TokenList transform_convert_equals_signs(const TokenList& tokens, const LocalMap& local_dict) {
    std::function<TokenList(const TokenList&)> recursor =
        [&local_dict](const TokenList& inner) {
            return transform_convert_equals_signs(inner, local_dict);
        };
    ItemList grouped = group_parentheses_items(tokens, local_dict, recursor);
    ItemList applied = apply_functions(grouped, local_dict);

    bool found_equal = false;
    for (std::size_t i = 0; i < applied.size(); ++i) {
        if (item_is_plain_op(applied[i], "=")) {
            found_equal = true;
            break;
        }
    }
    TokenList flat = flatten_items(applied);
    if (!found_equal) return flat;
    TokenList wrapped;
    wrapped.push_back(make_name("Eq"));
    wrapped.push_back(make_op("("));
    for (std::size_t i = 0; i < flat.size(); ++i) {
        if (is_plain_op(flat[i], "=")) {
            wrapped.push_back(make_op(","));
        } else {
            wrapped.push_back(flat[i]);
        }
    }
    wrapped.push_back(make_op(")"));
    return wrapped;
}

TokenList apply_transformation(Transformation transformation, const TokenList& tokens,
                               const LocalMap& local_dict) {
    switch (transformation) {
        case Transformation::LambdaNotation:
            return transform_lambda_notation(tokens);
        case Transformation::AutoSymbol:
            return transform_auto_symbol(tokens, local_dict);
        case Transformation::RepeatedDecimals:
            return transform_repeated_decimals(tokens);
        case Transformation::AutoNumber:
            return transform_auto_number(tokens);
        case Transformation::FactorialNotation:
            return transform_factorial_notation(tokens);
        case Transformation::ImplicitMultiplicationApplication:
            return transform_implicit_multiplication_application(tokens, local_dict);
        case Transformation::ConvertXor:
            return transform_convert_xor(tokens);
        case Transformation::ImplicitApplication:
            return transform_implicit_application(tokens, local_dict);
        case Transformation::ImplicitMultiplication:
            return transform_implicit_multiplication(tokens, local_dict);
        case Transformation::ConvertEqualsSigns:
            return transform_convert_equals_signs(tokens, local_dict);
        case Transformation::FunctionExponentiation:
            return transform_function_exponentiation(tokens, local_dict);
        case Transformation::Rationalize:
            return transform_rationalize(tokens);
    }
    throw ParseError("parsing: unknown transformation");
}

// ---------------------------------------------------------------------------
// Numeric literal helpers
// ---------------------------------------------------------------------------

cpp_int pow_base_cpp(int base, std::size_t exp) {
    cpp_int result = 1;
    cpp_int b = base;
    while (exp > 0) {
        if (exp & 1u) result *= b;
        exp >>= 1u;
        if (exp) b *= b;
    }
    return result;
}

cpp_int parse_cpp_int_base_rec(const std::string& digits, std::size_t lo,
                               std::size_t hi, int base) {
    const std::size_t len = hi - lo;
    if (len <= 12) {
        cpp_int value = 0;
        for (std::size_t i = lo; i < hi; ++i) {
            char c = digits[i];
            if (c == '_') continue;
            int d = hex_value(c);
            if (d < 0 || d >= base) {
                throw ParseError("parsing: invalid integer literal");
            }
            value *= base;
            value += d;
        }
        return value;
    }
    const std::size_t mid = lo + len / 2;
    cpp_int left = parse_cpp_int_base_rec(digits, lo, mid, base);
    cpp_int right = parse_cpp_int_base_rec(digits, mid, hi, base);
    std::size_t underscores = 0;
    for (std::size_t i = mid; i < hi; ++i) {
        if (digits[i] == '_') ++underscores;
    }
    const std::size_t ndig_right = (hi - mid) - underscores;
    return left * pow_base_cpp(base, ndig_right) + right;
}

cpp_int parse_cpp_int_base(const std::string& digits, int base) {
    return parse_cpp_int_base_rec(digits, 0, digits.size(), base);
}

cpp_int pow10_cpp(unsigned long long exponent) {
    cpp_int result = 1;
    cpp_int base = 10;
    while (exponent > 0) {
        if (exponent & 1ULL) result *= base;
        exponent >>= 1ULL;
        if (exponent) base *= base;
    }
    return result;
}

std::string strip_decimal_underscores(const std::string& text, const char* what) {
    std::string out;
    out.reserve(text.size());
    bool prev_digit = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == '_') {
            bool next_digit = (i + 1 < text.size() &&
                               is_ascii_digit(static_cast<unsigned char>(text[i + 1])));
            if (!prev_digit || !next_digit) {
                throw ParseError(std::string("parsing: invalid ") + what +
                                 " literal (misplaced underscore)");
            }
            continue;
        }
        out.push_back(c);
        prev_digit = is_ascii_digit(static_cast<unsigned char>(c));
    }
    return out;
}

cpp_int parse_int_literal_cpp(const std::string& text) {
    if (text.empty()) throw ParseError("parsing: empty integer literal");
    if (text.size() >= 2 && text[0] == '0' &&
        (text[1] == 'x' || text[1] == 'X' || text[1] == 'o' || text[1] == 'O' ||
         text[1] == 'b' || text[1] == 'B')) {
        int base = 10;
        if (text[1] == 'x' || text[1] == 'X') base = 16;
        else if (text[1] == 'o' || text[1] == 'O') base = 8;
        else base = 2;
        std::string body = text.substr(2);
        if (body.empty()) throw ParseError("parsing: invalid integer literal");
        bool has_digit = false;
        for (std::size_t i = 0; i < body.size(); ++i) {
            if (body[i] != '_') {
                has_digit = true;
                break;
            }
        }
        if (!has_digit) throw ParseError("parsing: invalid integer literal");
        bool prev_digit = false;
        for (std::size_t i = 0; i < body.size(); ++i) {
            char c = body[i];
            if (c == '_') {
                if (!prev_digit || i + 1 >= body.size()) {
                    throw ParseError("parsing: invalid integer literal");
                }
                continue;
            }
            int hv = hex_value(c);
            if (hv < 0 || hv >= base) throw ParseError("parsing: invalid integer literal");
            prev_digit = true;
        }
        if (body.back() == '_') throw ParseError("parsing: invalid integer literal");
        return parse_cpp_int_base(body, base);
    }
    for (std::size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (!(is_ascii_digit(static_cast<unsigned char>(c)) || c == '_')) {
            throw ParseError("parsing: invalid integer literal");
        }
    }
    std::string digits = strip_decimal_underscores(text, "decimal");
    if (digits.empty()) throw ParseError("parsing: invalid integer literal");
    if (digits.size() > 4300u) {
        throw ParseError("parsing: integer literal exceeds 4300-digit conversion limit");
    }
    if (digits.size() > 1 && digits[0] == '0') {
        for (std::size_t i = 1; i < digits.size(); ++i) {
            if (digits[i] != '0') {
                throw ParseError(
                    "parsing: leading zeros in decimal integer literals are not permitted");
            }
        }
    }
    return parse_cpp_int_base(digits, 10);
}

cpp_int parse_integer_string_cpp(const std::string& raw) {
    std::string s = ascii_trim(raw);
    if (s.empty()) throw ParseError("parsing: invalid integer string");
    bool negative = false;
    std::size_t pos = 0;
    if (s[pos] == '+' || s[pos] == '-') {
        negative = (s[pos] == '-');
        ++pos;
    }
    if (pos >= s.size()) throw ParseError("parsing: invalid integer string");
    if (pos + 1 < s.size() && s[pos] == '0' &&
        (s[pos + 1] == 'x' || s[pos + 1] == 'X' || s[pos + 1] == 'o' ||
         s[pos + 1] == 'O' || s[pos + 1] == 'b' || s[pos + 1] == 'B')) {
        throw ParseError("parsing: invalid integer string (base prefixes require an int literal)");
    }
    std::string body = s.substr(pos);
    for (std::size_t i = 0; i < body.size(); ++i) {
        char c = body[i];
        if (!(is_ascii_digit(static_cast<unsigned char>(c)) || c == '_')) {
            throw ParseError("parsing: invalid integer string");
        }
    }
    std::string digits = strip_decimal_underscores(body, "integer string");
    if (digits.empty()) throw ParseError("parsing: invalid integer string");
    if (digits.size() > 4300u) {
        throw ParseError("parsing: integer string exceeds 4300-digit conversion limit");
    }
    cpp_int value = parse_cpp_int_base(digits, 10);
    return negative ? -value : value;
}

void parse_rational_string(const std::string& raw, cpp_int& numerator, cpp_int& denominator) {
    std::string s = ascii_trim(raw);
    if (s.empty()) throw ParseError("parsing: invalid Rational string");
    std::size_t slash = s.find('/');
    if (slash != std::string::npos) {
        if (s.find('/', slash + 1) != std::string::npos) {
            throw ParseError("parsing: invalid Rational string");
        }
        numerator = parse_integer_string_cpp(s.substr(0, slash));
        denominator = parse_integer_string_cpp(s.substr(slash + 1));
        return;
    }

    // Decimal / exponent string, e.g. "0.1", ".5", "2e-3".
    std::string t = strip_decimal_underscores(s, "Rational");
    std::size_t i = 0;
    bool negative = false;
    if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
        negative = (t[i] == '-');
        ++i;
    }
    std::size_t int_start = i;
    while (i < t.size() && is_ascii_digit(static_cast<unsigned char>(t[i]))) ++i;
    std::string int_part = t.substr(int_start, i - int_start);
    std::string frac_part;
    if (i < t.size() && t[i] == '.') {
        ++i;
        std::size_t frac_start = i;
        while (i < t.size() && is_ascii_digit(static_cast<unsigned char>(t[i]))) ++i;
        frac_part = t.substr(frac_start, i - frac_start);
    }
    if (int_part.empty() && frac_part.empty()) {
        throw ParseError("parsing: invalid Rational string");
    }
    long long exponent = 0;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        ++i;
        bool exp_neg = false;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
            exp_neg = (t[i] == '-');
            ++i;
        }
        if (i >= t.size()) throw ParseError("parsing: invalid Rational string");
        std::size_t exp_start = i;
        while (i < t.size() && is_ascii_digit(static_cast<unsigned char>(t[i]))) ++i;
        if (exp_start == i) throw ParseError("parsing: invalid Rational string");
        try {
            exponent = std::stoll(t.substr(exp_start, i - exp_start));
        } catch (...) {
            throw ParseError("parsing: Rational exponent out of range");
        }
        if (exponent > 1000000LL) {
            throw ParseError("parsing: Rational exponent out of range");
        }
        if (exp_neg) exponent = -exponent;
    }
    if (i != t.size()) throw ParseError("parsing: invalid Rational string");

    std::string digits = int_part + frac_part;
    if (digits.empty()) throw ParseError("parsing: invalid Rational string");
    if (digits.size() > 4300u) {
        throw ParseError("parsing: Rational string exceeds 4300-digit conversion limit");
    }
    cpp_int p = parse_cpp_int_base(digits, 10);
    long long scale = exponent - static_cast<long long>(frac_part.size());
    if (scale > 1000000LL || scale < -1000000LL) {
        throw ParseError("parsing: Rational decimal exponent out of range");
    }
    cpp_int q = 1;
    if (scale > 0) {
        p *= pow10_cpp(static_cast<unsigned long long>(scale));
    } else if (scale < 0) {
        q = pow10_cpp(static_cast<unsigned long long>(-scale));
    }
    if (negative) p = -p;
    numerator = p;
    denominator = q;
}

long long cpp_int_to_ll(const cpp_int& value, const char* what) {
    const cpp_int lo = std::numeric_limits<long long>::min();
    const cpp_int hi = std::numeric_limits<long long>::max();
    if (value < lo || value > hi) {
        throw ParseError(std::string("parsing: ") + what + " out of range");
    }
    return value.convert_to<long long>();
}

cpp_int bitwise_integer(const cpp_int& a, const cpp_int& b, char op) {
    cpp_int abs_a = a < 0 ? -a : a;
    cpp_int abs_b = b < 0 ? -b : b;
    unsigned bits = 0;
    if (abs_a != 0) {
        bits = std::max(bits,
                        static_cast<unsigned>(boost::multiprecision::msb(abs_a)) + 1u);
    }
    if (abs_b != 0) {
        bits = std::max(bits,
                        static_cast<unsigned>(boost::multiprecision::msb(abs_b)) + 1u);
    }
    const unsigned width = bits + 2u;
    const cpp_int mod = cpp_int(1) << width;
    const cpp_int half = cpp_int(1) << (width - 1u);
    cpp_int ua = a < 0 ? a + mod : a;
    cpp_int ub = b < 0 ? b + mod : b;
    cpp_int res;
    if (op == '&') res = ua & ub;
    else if (op == '|') res = ua | ub;
    else res = ua ^ ub;
    if (res >= half) res -= mod;
    return res;
}

// ---------------------------------------------------------------------------
// Expression evaluator
// ---------------------------------------------------------------------------

struct Value {
    enum Kind { ExprVal, StringVal, NumberVal, PythonBoolVal } kind;
    ExprPtr expr;
    std::string text;
    bool bool_value;

    static Value from_expr(const ExprPtr& e) {
        Value v;
        v.kind = ExprVal;
        v.expr = e;
        v.bool_value = false;
        return v;
    }
    static Value from_string(const std::string& s) {
        Value v;
        v.kind = StringVal;
        v.text = s;
        v.bool_value = false;
        return v;
    }
    static Value from_number(const std::string& s) {
        Value v;
        v.kind = NumberVal;
        v.text = s;
        v.bool_value = false;
        return v;
    }
    static Value python_bool(bool b) {
        Value v;
        v.kind = PythonBoolVal;
        v.bool_value = b;
        return v;
    }
};

ExprPtr number_value_to_expr(const std::string& text) {
    if (!text.empty() && (text.back() == 'j' || text.back() == 'J')) {
        throw ParseError("parsing: complex literal without auto_number is not supported");
    }
    const bool hex_prefix = text.size() >= 2 && text[0] == '0' &&
                            (text[1] == 'x' || text[1] == 'X');
    if (text.find('.') != std::string::npos ||
        ((text.find('e') != std::string::npos || text.find('E') != std::string::npos) &&
         !hex_prefix)) {
        return Float::make(text);
    }
    cpp_int value = parse_int_literal_cpp(text);
    return core_detail::make_int(value);
}

ExprPtr value_to_expr(const Value& value) {
    if (value.kind == Value::ExprVal) {
        if (!value.expr) throw ParseError("parsing: null expression value");
        return value.expr;
    }
    if (value.kind == Value::NumberVal) {
        return number_value_to_expr(value.text);
    }
    if (value.kind == Value::PythonBoolVal) {
        throw ParseError("parsing: Python bool result is not an Expr in this slice");
    }
    throw ParseError("parsing: expression evaluates to a string, not an Expr");
}

ExprPtr value_to_bool_expr(const Value& value) {
    if (value.kind == Value::PythonBoolVal) {
        return value.bool_value ? boolean_true() : boolean_false();
    }
    return value_to_expr(value);
}

class Evaluator {
public:
    Evaluator(const TokenList& tokens, const LocalMap& local_dict)
        : tokens_(tokens), local_dict_(local_dict), pos_(0) {}

    ExprPtr evaluate() {
        // Drop trailing Newline/Endmarker tokens (Python's eval accepts a
        // trailing newline).
        while (!tokens_.empty() && pos_ < tokens_.size() &&
               (tokens_[pos_].type == TokenType::Endmarker ||
                tokens_[pos_].type == TokenType::Newline) &&
               all_trailing_newlines(pos_)) {
            ++pos_;
        }
        if (pos_ >= tokens_.size()) {
            throw ParseError("parsing: empty expression");
        }
        Value v = parse_expression();
        while (pos_ < tokens_.size() &&
               (tokens_[pos_].type == TokenType::Endmarker ||
                tokens_[pos_].type == TokenType::Newline)) {
            ++pos_;
        }
        if (pos_ != tokens_.size()) {
            throw ParseError("parsing: unexpected token '" + tokens_[pos_].value +
                             "' at end of expression");
        }
        return value_to_expr(v);
    }

private:
    const TokenList& tokens_;
    const LocalMap& local_dict_;
    std::size_t pos_;

    bool all_trailing_newlines(std::size_t from) const {
        for (std::size_t i = from; i < tokens_.size(); ++i) {
            const TokenType t = tokens_[i].type;
            if (t != TokenType::Newline && t != TokenType::Endmarker) return false;
        }
        return true;
    }

    const Token& peek() const {
        if (pos_ >= tokens_.size()) {
            throw ParseError("parsing: unexpected end of expression");
        }
        return tokens_[pos_];
    }

    const Token* peek2() const {
        if (pos_ + 1 >= tokens_.size()) return NULL;
        return &tokens_[pos_ + 1];
    }

    bool match_op(const char* op) {
        if (pos_ >= tokens_.size()) return false;
        const Token& t = tokens_[pos_];
        if (t.type == TokenType::Op && t.value == op) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool match_keyword(const char* keyword) {
        if (pos_ >= tokens_.size()) return false;
        const Token& t = tokens_[pos_];
        if (t.type == TokenType::Name && t.value == keyword) {
            ++pos_;
            return true;
        }
        return false;
    }

    // Token transformations can move the original NEWLINE token inside
    // generated parentheses.  Python ignores newlines inside brackets, so the
    // evaluator skips them there.
    void skip_newlines() {
        while (pos_ < tokens_.size() && tokens_[pos_].type == TokenType::Newline) {
            ++pos_;
        }
    }

    bool truthy(const Value& value) const {
        if (value.kind == Value::PythonBoolVal) return value.bool_value;
        if (value.kind == Value::StringVal) return !value.text.empty();
        if (value.kind == Value::NumberVal) {
            return truthy(Value::from_expr(number_value_to_expr(value.text)));
        }
        const ExprPtr& e = value.expr;
        if (!e) throw ParseError("parsing: null value in boolean context");
        if (e->kind() == NodeKind_BooleanFalse) return false;
        if (e->kind() == NodeKind_BooleanTrue) return true;
        if (e->kind() == NodeKind_Integer) {
            return core_detail::rat_data(e).p != 0;
        }
        return true;
    }

    void expect_op(const char* op) {
        if (!match_op(op)) {
            throw ParseError(std::string("parsing: expected '") + op + "'");
        }
    }

    bool is_end_token(const Token& t) const {
        return t.type == TokenType::Endmarker || t.type == TokenType::Newline;
    }

    Value parse_expression() {
        RecursionGuard guard("expression");
        return parse_python_or();
    }

    // Python's boolean keywords.  Note: both sides are parsed/evaluated
    // eagerly here (no side effects exist in the supported expression
    // language, but an error in a short-circuited branch can still surface).
    Value parse_python_or() {
        Value value = parse_python_and();
        while (match_keyword("or")) {
            Value rhs = parse_python_and();
            if (!truthy(value)) value = rhs;
        }
        return value;
    }

    Value parse_python_and() {
        Value value = parse_python_not();
        while (match_keyword("and")) {
            Value rhs = parse_python_not();
            if (truthy(value)) value = rhs;
        }
        return value;
    }

    Value parse_python_not() {
        if (match_keyword("not")) {
            RecursionGuard guard("not expression");
            Value v = parse_python_not();
            return Value::python_bool(!truthy(v));
        }
        return parse_bit_or();
    }

    Value parse_bit_or() {
        Value value = parse_bit_xor();
        while (match_op("|")) {
            Value rhs = parse_bit_xor();
            value = apply_binary_bitwise('|', value, rhs);
        }
        return value;
    }

    Value parse_bit_xor() {
        Value value = parse_bit_and();
        while (match_op("^")) {
            Value rhs = parse_bit_and();
            value = apply_binary_bitwise('^', value, rhs);
        }
        return value;
    }

    Value parse_bit_and() {
        Value value = parse_additive();
        while (match_op("&")) {
            Value rhs = parse_additive();
            value = apply_binary_bitwise('&', value, rhs);
        }
        return value;
    }

    Value parse_additive() {
        Value value = parse_multiplicative();
        while (true) {
            if (match_op("+")) {
                ExprPtr rhs = value_to_expr(parse_multiplicative());
                value = Value::from_expr(symcpp::add(value_to_expr(value), rhs));
            } else if (match_op("-")) {
                ExprPtr rhs = value_to_expr(parse_multiplicative());
                value = Value::from_expr(symcpp::sub(value_to_expr(value), rhs));
            } else {
                break;
            }
        }
        return value;
    }

    Value parse_multiplicative() {
        Value value = parse_unary();
        while (true) {
            if (match_op("*")) {
                ExprPtr rhs = value_to_expr(parse_unary());
                value = Value::from_expr(symcpp::mul(value_to_expr(value), rhs));
            } else if (match_op("/")) {
                ExprPtr rhs = value_to_expr(parse_unary());
                value = Value::from_expr(symcpp::div(value_to_expr(value), rhs));
            } else if (match_op("//")) {
                Value rhs = parse_unary();
                value = apply_integer_division(value, rhs, false);
            } else if (match_op("%")) {
                Value rhs = parse_unary();
                value = apply_integer_division(value, rhs, true);
            } else {
                break;
            }
        }
        return value;
    }

    Value parse_unary() {
        RecursionGuard guard("unary expression");
        if (match_op("+")) {
            Value v = parse_unary();
            return Value::from_expr(value_to_expr(v));
        }
        if (match_op("-")) {
            Value v = parse_unary();
            ExprPtr expr = value_to_expr(v);
            return Value::from_expr(symcpp::sub(zero(), expr));
        }
        if (match_op("~")) {
            Value v = parse_unary();
            ExprPtr expr = value_to_expr(v);
            if (expr->kind() == NodeKind_Integer) {
                cpp_int p = core_detail::rat_data(expr).p;
                return Value::from_expr(core_detail::make_int(-p - 1));
            }
            return Value::from_expr(symcpp::Not::make(expr));
        }
        return parse_power();
    }

    Value parse_power() {
        Value base = parse_primary();
        if (match_op("**")) {
            Value exponent = parse_unary();
            return Value::from_expr(symcpp::pow(value_to_expr(base), value_to_expr(exponent)));
        }
        return base;
    }

    Value parse_primary() {
        const Token& tok = peek();
        if (tok.type == TokenType::Number) {
            ++pos_;
            return Value::from_number(tok.value);
        }
        if (tok.type == TokenType::String) {
            ++pos_;
            return Value::from_string(tok.value);
        }
        if (tok.type == TokenType::Op && tok.value == "(") {
            ++pos_;
            skip_newlines();
            if (match_op(")")) {
                throw ParseError("parsing: empty tuple is not supported");
            }
            Value v = parse_expression();
            skip_newlines();
            if (match_op(",")) {
                throw ParseError("parsing: tuples are not supported");
            }
            expect_op(")");
            return v;
        }
        if (tok.type == TokenType::Name) {
            const std::string name = tok.value;
            ++pos_;
            if (name == "True" || name == "False") {
                return Value::python_bool(name == "True");
            }
            if (name == "None") {
                throw ParseError("parsing: Python None is not supported in this slice");
            }
            if (is_python_keyword(name)) {
                throw ParseError("parsing: Python keyword '" + name +
                                 "' is not supported in this slice");
            }
            if (match_op("(")) {
                std::vector<Value> args = parse_call_args_after_open();
                return evaluate_call(name, args);
            }
            LocalMap::const_iterator it = local_dict_.find(name);
            if (it != local_dict_.end()) {
                return Value::from_expr(it->second);
            }
            if (name == "true") return Value::from_expr(boolean_true());
            if (name == "false") return Value::from_expr(boolean_false());
            if (name == "E") return Value::from_expr(exp1());
            if (name == "I") return Value::from_expr(imaginary_unit());
            if (name == "pi") return Value::from_expr(pi());
            if (name == "zoo") return Value::from_expr(zoo());
            if (name == "EmptySet") return Value::from_expr(empty_set());
            if (name == "UniversalSet") return Value::from_expr(universal_set());
            if (name == "oo" || name == "nan" || name == "Infinity" ||
                name == "NegativeInfinity" || name == "ComplexInfinity" ||
                name == "NaN") {
                throw ParseError("parsing: '" + name +
                                 "' is not supported by this slice (Infinity/NaN nodes are absent)");
            }
            if (is_known_global_name(name)) {
                throw ParseError("parsing: SymPy name '" + name +
                                 "' is not supported by this slice");
            }
            throw ParseError("parsing: name '" + name + "' is not defined");
        }
        if (tok.type == TokenType::ErrorToken || tok.type == TokenType::Newline ||
            tok.type == TokenType::Endmarker) {
            throw ParseError("parsing: unexpected token '" + tok.value + "'");
        }
        throw ParseError("parsing: unexpected token '" + tok.value + "'");
    }

    std::vector<Value> parse_call_args_after_open() {
        std::vector<Value> args;
        skip_newlines();
        if (match_op(")")) return args;
        while (true) {
            skip_newlines();
            const Token* p = peek2();
            if (is_plain_name(peek()) && p != NULL && p->type == TokenType::Op &&
                p->value == "=") {
                throw ParseError(
                    "parsing: keyword arguments are not supported in this slice");
            }
            args.push_back(parse_expression());
            skip_newlines();
            if (match_op(",")) {
                skip_newlines();
                if (match_op(")")) break;
                continue;
            }
            expect_op(")");
            break;
        }
        return args;
    }

    Value apply_binary_bitwise(char op, const Value& lhs, const Value& rhs) {
        ExprPtr a = value_to_expr(lhs);
        ExprPtr b = value_to_expr(rhs);
        if (a->kind() == NodeKind_Integer && b->kind() == NodeKind_Integer) {
            cpp_int x = core_detail::rat_data(a).p;
            cpp_int y = core_detail::rat_data(b).p;
            return Value::from_expr(core_detail::make_int(bitwise_integer(x, y, op)));
        }
        if (op == '&') return Value::from_expr(symcpp::And::make(std::vector<ExprPtr>{a, b}));
        if (op == '|') return Value::from_expr(symcpp::Or::make(std::vector<ExprPtr>{a, b}));
        return Value::from_expr(symcpp::Xor::make(std::vector<ExprPtr>{a, b}));
    }

    Value apply_integer_division(const Value& lhs, const Value& rhs, bool modulo) {
        ExprPtr a = value_to_expr(lhs);
        ExprPtr b = value_to_expr(rhs);
        if (a->kind() != NodeKind_Integer || b->kind() != NodeKind_Integer) {
            throw ParseError(std::string("parsing: operator '") + (modulo ? "%" : "//") +
                             "' is only supported for integers in this slice");
        }
        cpp_int x = core_detail::rat_data(a).p;
        cpp_int y = core_detail::rat_data(b).p;
        if (y == 0) {
            throw ParseError("parsing: integer division or modulo by zero");
        }
        cpp_int q = x / y;
        cpp_int r = x % y;
        if (r != 0 && ((r < 0) != (y < 0))) {
            q -= 1;
            r += y;
        }
        return Value::from_expr(core_detail::make_int(modulo ? r : q));
    }

    cpp_int arg_to_integer_cpp(const Value& v, const char* context) const {
        if (v.kind == Value::NumberVal) {
            return parse_int_literal_cpp(v.text);
        }
        if (v.kind == Value::StringVal) {
            return parse_integer_string_cpp(v.text);
        }
        ExprPtr e = value_to_expr(v);
        if (e->kind() == NodeKind_Integer) {
            return core_detail::rat_data(e).p;
        }
        (void)context;
        throw ParseError(std::string("parsing: ") + context + " expects an integer argument");
    }

    static void require_args(const std::string& name, const std::vector<Value>& args,
                             std::size_t expected) {
        if (args.size() != expected) {
            throw ParseError("parsing: " + name + " expected " + std::to_string(expected) +
                             " argument(s), got " + std::to_string(args.size()));
        }
    }

    static void require_args_range(const std::string& name, const std::vector<Value>& args,
                                   std::size_t lo, std::size_t hi) {
        if (args.size() < lo || args.size() > hi) {
            throw ParseError("parsing: " + name + " expected between " + std::to_string(lo) +
                             " and " + std::to_string(hi) + " arguments, got " +
                             std::to_string(args.size()));
        }
    }

    Value evaluate_call(const std::string& name, const std::vector<Value>& args) {
        if (name == "Symbol") {
            require_args(name, args, 1);
            if (args[0].kind != Value::StringVal) {
                throw ParseError("parsing: Symbol expects a string argument");
            }
            return Value::from_expr(symbol(args[0].text));
        }
        if (name == "Integer" || name == "Number") {
            require_args(name, args, 1);
            const Value& arg = args[0];
            if (arg.kind == Value::StringVal || arg.kind == Value::NumberVal) {
                cpp_int value = (arg.kind == Value::StringVal)
                                    ? parse_integer_string_cpp(arg.text)
                                    : parse_int_literal_cpp(arg.text);
                return Value::from_expr(core_detail::make_int(value));
            }
            ExprPtr e = value_to_expr(arg);
            if (e->kind() == NodeKind_Integer) return Value::from_expr(e);
            if (e->kind() == NodeKind_Rational) {
                cpp_int p, q;
                core_detail::rat_parts(e, p, q);
                return Value::from_expr(core_detail::make_int(p / q));
            }
            throw ParseError("parsing: " + name +
                             " currently supports integers and rationals, not this argument");
        }
        if (name == "Rational") {
            require_args_range(name, args, 1, 2);
            if (args.size() == 2) {
                cpp_int p = arg_to_integer_cpp(args[0], "Rational");
                cpp_int q = arg_to_integer_cpp(args[1], "Rational");
                if (q == 0) {
                    if (p == 0) {
                        throw ParseError(
                            "parsing: Rational(0, 0) produces nan, which is not supported in this slice");
                    }
                    return Value::from_expr(zoo());
                }
                return Value::from_expr(core_detail::make_rat(p, q));
            }
            const Value& arg = args[0];
            if (arg.kind == Value::StringVal) {
                cpp_int p, q;
                parse_rational_string(arg.text, p, q);
                if (q == 0) {
                    if (p == 0) {
                        throw ParseError(
                            "parsing: Rational(\'0/0\') produces nan, which is not supported in this slice");
                    }
                    return Value::from_expr(zoo());
                }
                return Value::from_expr(core_detail::make_rat(p, q));
            }
            if (arg.kind == Value::NumberVal) {
                cpp_int p, q;
                parse_rational_string(arg.text, p, q);
                if (q == 0) {
                    if (p == 0) {
                        throw ParseError("parsing: Rational 0/0 produces unsupported nan");
                    }
                    return Value::from_expr(zoo());
                }
                return Value::from_expr(core_detail::make_rat(p, q));
            }
            ExprPtr e = value_to_expr(arg);
            if (e->kind() == NodeKind_Integer || e->kind() == NodeKind_Rational) {
                return Value::from_expr(e);
            }
            throw ParseError("parsing: Rational(Float) is not supported in this slice");
        }
        if (name == "Float") {
            require_args_range(name, args, 1, 2);
            bool has_dps = args.size() == 2;
            long long dps = 0;
            if (has_dps) {
                cpp_int d = arg_to_integer_cpp(args[1], "Float");
                dps = cpp_int_to_ll(d, "Float dps");
                if (dps < 1) throw ParseError("parsing: Float dps must be positive");
            }
            const Value& arg = args[0];
            if (arg.kind == Value::StringVal || arg.kind == Value::NumberVal) {
                return Value::from_expr(has_dps ? Float::make(arg.text, dps)
                                                : Float::make(arg.text));
            }
            ExprPtr e = value_to_expr(arg);
            if (e->kind() == NodeKind_Integer || e->kind() == NodeKind_Rational ||
                e->kind() == NodeKind_Float) {
                return Value::from_expr(has_dps ? Float::make_from(e, dps)
                                                : Float::make_from(e));
            }
            throw ParseError("parsing: Float expects a number or string argument");
        }
        if (name == "exp") {
            require_args(name, args, 1);
            return Value::from_expr(symcpp::exp::make(value_to_expr(args[0])));
        }
        if (name == "log") {
            require_args_range(name, args, 1, 2);
            ExprPtr a = value_to_expr(args[0]);
            if (args.size() == 1) return Value::from_expr(symcpp::log::make(a));
            ExprPtr b = value_to_expr(args[1]);
            return Value::from_expr(
                symcpp::div(symcpp::log::make(a), symcpp::log::make(b)));
        }
        if (name == "sqrt") {
            require_args(name, args, 1);
            return Value::from_expr(symcpp::sqrt(value_to_expr(args[0])));
        }
        if (name == "factorial" || name == "factorial2" || name == "subfactorial") {
            require_args(name, args, 1);
            ExprPtr a = value_to_expr(args[0]);
            if (name == "factorial") return Value::from_expr(symcpp::factorial::make(a));
            if (name == "factorial2") return Value::from_expr(symcpp::factorial2::make(a));
            return Value::from_expr(symcpp::subfactorial::make(a));
        }
        if (name == "RisingFactorial" || name == "rf" || name == "FallingFactorial" ||
            name == "ff") {
            require_args(name, args, 2);
            ExprPtr a = value_to_expr(args[0]);
            ExprPtr b = value_to_expr(args[1]);
            if (name == "RisingFactorial" || name == "rf") {
                return Value::from_expr(symcpp::RisingFactorial::make(a, b));
            }
            return Value::from_expr(symcpp::FallingFactorial::make(a, b));
        }
        if (name == "binomial") {
            require_args(name, args, 2);
            return Value::from_expr(
                symcpp::binomial::make(value_to_expr(args[0]), value_to_expr(args[1])));
        }
        if (name == "And" || name == "Or" || name == "Xor" || name == "Nand" ||
            name == "Nor" || name == "Xnor" || name == "Exclusive" ||
            name == "Equivalent") {
            std::vector<ExprPtr> exprs;
            exprs.reserve(args.size());
            for (std::size_t i = 0; i < args.size(); ++i) {
                exprs.push_back(value_to_bool_expr(args[i]));
            }
            if (name == "And") return Value::from_expr(symcpp::And::make(exprs));
            if (name == "Or") return Value::from_expr(symcpp::Or::make(exprs));
            if (name == "Xor") return Value::from_expr(symcpp::Xor::make(exprs));
            if (name == "Nand") return Value::from_expr(symcpp::Nand::make(exprs));
            if (name == "Nor") return Value::from_expr(symcpp::Nor::make(exprs));
            if (name == "Xnor") return Value::from_expr(symcpp::Xnor::make(exprs));
            if (name == "Exclusive") return Value::from_expr(symcpp::Exclusive::make(exprs));
            return Value::from_expr(symcpp::Equivalent::make(exprs));
        }
        if (name == "Not") {
            require_args(name, args, 1);
            return Value::from_expr(symcpp::Not::make(value_to_bool_expr(args[0])));
        }
        if (name == "Implies") {
            require_args(name, args, 2);
            return Value::from_expr(symcpp::Implies::make(value_to_bool_expr(args[0]),
                                                          value_to_bool_expr(args[1])));
        }
        if (name == "ITE") {
            require_args(name, args, 3);
            return Value::from_expr(symcpp::ITE::make(value_to_bool_expr(args[0]),
                                                      value_to_expr(args[1]),
                                                      value_to_expr(args[2])));
        }
        if (name == "FiniteSet") {
            std::vector<ExprPtr> items;
            items.reserve(args.size());
            for (std::size_t i = 0; i < args.size(); ++i) {
                items.push_back(value_to_expr(args[i]));
            }
            return Value::from_expr(finite_set(items));
        }
        if (name == "Interval") {
            require_args_range(name, args, 2, 4);
            ExprPtr start = value_to_expr(args[0]);
            ExprPtr end = value_to_expr(args[1]);
            bool left_open = false;
            bool right_open = false;
            if (args.size() >= 3) {
                ExprPtr b = value_to_bool_expr(args[2]);
                if (!b->is_BooleanTrue() && !b->is_BooleanFalse()) {
                    throw ParseError("parsing: Interval open flags must be boolean");
                }
                left_open = b->is_BooleanTrue();
            }
            if (args.size() >= 4) {
                ExprPtr b = value_to_bool_expr(args[3]);
                if (!b->is_BooleanTrue() && !b->is_BooleanFalse()) {
                    throw ParseError("parsing: Interval open flags must be boolean");
                }
                right_open = b->is_BooleanTrue();
            }
            return Value::from_expr(Interval::make(start, end, left_open, right_open));
        }
        if (name == "Union" || name == "Intersection") {
            std::vector<ExprPtr> sets;
            sets.reserve(args.size());
            for (std::size_t i = 0; i < args.size(); ++i) {
                sets.push_back(value_to_expr(args[i]));
            }
            if (name == "Union") return Value::from_expr(set_union(sets));
            return Value::from_expr(set_intersection(sets));
        }
        if (name == "Complement" || name == "SymmetricDifference") {
            require_args(name, args, 2);
            ExprPtr a = value_to_expr(args[0]);
            ExprPtr b = value_to_expr(args[1]);
            if (name == "Complement") return Value::from_expr(set_complement(a, b));
            return Value::from_expr(symmetric_difference(a, b));
        }
        if (name == "Eq" || name == "Lambda" || name == "Function") {
            throw ParseError("parsing: '" + name + "' is not supported by this slice");
        }
        if (is_known_global_name(name)) {
            throw ParseError("parsing: callable '" + name +
                             "' is not implemented in this slice");
        }
        throw ParseError("parsing: unknown callable '" + name + "'");
    }
};

}  // namespace

TransformationList standard_transformations() {
    return TransformationList{Transformation::LambdaNotation, Transformation::AutoSymbol,
                              Transformation::RepeatedDecimals, Transformation::AutoNumber,
                              Transformation::FactorialNotation};
}

TransformationList implicit_transformations() {
    TransformationList list = standard_transformations();
    list.push_back(Transformation::ImplicitMultiplicationApplication);
    return list;
}

TransformationList all_transformations() {
    return TransformationList{
        Transformation::LambdaNotation,
        Transformation::AutoSymbol,
        Transformation::RepeatedDecimals,
        Transformation::AutoNumber,
        Transformation::FactorialNotation,
        Transformation::ImplicitMultiplicationApplication,
        Transformation::ConvertXor,
        Transformation::ImplicitApplication,
        Transformation::ImplicitMultiplication,
        Transformation::ConvertEqualsSigns,
        Transformation::FunctionExponentiation,
        Transformation::Rationalize
    };
}

const char* transformation_name(Transformation transformation) {
    switch (transformation) {
        case Transformation::LambdaNotation: return "lambda_notation";
        case Transformation::AutoSymbol: return "auto_symbol";
        case Transformation::RepeatedDecimals: return "repeated_decimals";
        case Transformation::AutoNumber: return "auto_number";
        case Transformation::FactorialNotation: return "factorial_notation";
        case Transformation::ImplicitMultiplicationApplication:
            return "implicit_multiplication_application";
        case Transformation::ConvertXor: return "convert_xor";
        case Transformation::ImplicitApplication: return "implicit_application";
        case Transformation::ImplicitMultiplication: return "implicit_multiplication";
        case Transformation::ConvertEqualsSigns: return "convert_equals_signs";
        case Transformation::FunctionExponentiation: return "function_exponentiation";
        case Transformation::Rationalize: return "rationalize";
    }
    return "unknown";
}

ParseOptions::ParseOptions()
    : transformations(standard_transformations()), local_dict(), evaluate(true) {}

SympifyOptions::SympifyOptions()
    : local_dict(), convert_xor(true), rational(false), evaluate(true) {}

ExprPtr parse_expr(const std::string& text) {
    ParseOptions options;
    return parse_expr(text, options);
}

ExprPtr parse_expr(const std::string& text, const ParseOptions& options) {
    if (text.size() > 4000000u) {
        throw ParseError("parsing: input string exceeds slice length limit");
    }
    if (!options.evaluate) {
        throw ParseError(
            "parse_expr(..., evaluate=False) is not supported in this slice");
    }
    Lexer lexer(text);
    TokenList tokens = lexer.tokenize();
    for (std::size_t i = 0; i < options.transformations.size(); ++i) {
        tokens = apply_transformation(options.transformations[i], tokens, options.local_dict);
    }
    Evaluator evaluator(tokens, options.local_dict);
    return evaluator.evaluate();
}

}  // namespace parsing
}  // namespace symcpp