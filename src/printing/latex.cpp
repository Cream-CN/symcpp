// SymC++ printing/latex.cpp
// Direct port of sympy/printing/latex.py (frozen upstream:
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86), plus the precedence rules of
// sympy/printing/precedence.py and the super/subscript splitting of
// sympy/printing/conventions.py.  Slice: the expression kinds currently
// implemented in SymC++.
#include "symcpp/printing/latex.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/sets/sets.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "core/internal.hpp"
#include "core/numval_internal.hpp"
#include "core/rat_internal.hpp"
#include "printing/unicode_classes.hpp"

namespace symcpp {
namespace printing {

namespace {

typedef detail::cpp_int cpp_int;

const int kPrecXor = 10;
const int kPrecOr = 20;
const int kPrecAnd = 30;
const int kPrecAdd = 40;
const int kPrecMul = 50;
const int kPrecPow = 60;
const int kPrecFunc = 70;
const int kPrecNot = 100;
const int kPrecAtom = 1000;

// ---------------------------------------------------------------------------
// Name translation (sympy/printing/latex.py: latex_escape, translate)

std::string to_lower_ascii(const std::string& s) {
    std::string out(s);
    for (std::size_t i = 0; i < out.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(out[i]);
        if (c < 128) {
            out[i] = static_cast<char>(std::tolower(c));
        }
    }
    return out;
}

const std::map<std::string, std::string>& tex_greek_dictionary() {
    static const std::map<std::string, std::string> kTable = {
        {"Alpha", "\\mathrm{A}"},
        {"Beta", "\\mathrm{B}"},
        {"Gamma", "\\Gamma"},
        {"Delta", "\\Delta"},
        {"Epsilon", "\\mathrm{E}"},
        {"Zeta", "\\mathrm{Z}"},
        {"Eta", "\\mathrm{H}"},
        {"Theta", "\\Theta"},
        {"Iota", "\\mathrm{I}"},
        {"Kappa", "\\mathrm{K}"},
        {"Lambda", "\\Lambda"},
        {"Mu", "\\mathrm{M}"},
        {"Nu", "\\mathrm{N}"},
        {"Xi", "\\Xi"},
        {"omicron", "o"},
        {"Omicron", "\\mathrm{O}"},
        {"Pi", "\\Pi"},
        {"Rho", "\\mathrm{P}"},
        {"Sigma", "\\Sigma"},
        {"Tau", "\\mathrm{T}"},
        {"Upsilon", "\\Upsilon"},
        {"Phi", "\\Phi"},
        {"Chi", "\\mathrm{X}"},
        {"Psi", "\\Psi"},
        {"Omega", "\\Omega"},
        {"lamda", "\\lambda"},
        {"Lamda", "\\Lambda"},
        {"khi", "\\chi"},
        {"Khi", "\\mathrm{X}"},
        {"varepsilon", "\\varepsilon"},
        {"varkappa", "\\varkappa"},
        {"varphi", "\\varphi"},
        {"varpi", "\\varpi"},
        {"varrho", "\\varrho"},
        {"varsigma", "\\varsigma"},
        {"vartheta", "\\vartheta"},
    };
    return kTable;
}

bool is_greek_letter(const std::string& lower) {
    static const char* const kGreeks[] = {
        "alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta",
        "theta", "iota", "kappa", "lambda", "mu", "nu", "xi", "omicron",
        "pi", "rho", "sigma", "tau", "upsilon", "phi", "chi", "psi",
        "omega",
    };
    for (std::size_t i = 0; i < sizeof(kGreeks) / sizeof(kGreeks[0]); ++i) {
        if (lower == kGreeks[i]) return true;
    }
    return false;
}

bool is_other_symbol(const std::string& s) {
    static const char* const kOther[] = {
        "aleph", "beth", "daleth", "gimel", "ell", "eth", "hbar",
        "hslash", "mho", "wp",
    };
    for (std::size_t i = 0; i < sizeof(kOther) / sizeof(kOther[0]); ++i) {
        if (s == kOther[i]) return true;
    }
    return false;
}

struct ModifierEntry {
    const char* key;
    int kind;
};

// Longest suffix first; stable among equal lengths like Python's
// sorted(modifier_dict.keys(), key=len, reverse=True).
const ModifierEntry* modifiers_begin(std::size_t& count) {
    static const ModifierEntry kMods[] = {
        {"mathring", 0},
        {"ddddot", 0},
        {"dddot", 0},
        {"check", 0},
        {"breve", 0},
        {"acute", 0},
        {"grave", 0},
        {"tilde", 0},
        {"prime", 1},
        {"ddot", 0},
        {"bold", 2},
        {"frak", 4},
        {"norm", 5},
        {"dot", 0},
        {"hat", 0},
        {"bar", 0},
        {"vec", 0},
        {"prm", 1},
        {"cal", 3},
        {"scr", 8},
        {"avg", 6},
        {"abs", 7},
        {"mag", 7},
        {"bm", 2},
    };
    count = sizeof(kMods) / sizeof(kMods[0]);
    return kMods;
}

bool ends_with_case_insensitive(const std::string& s, const std::string& suffix) {
    if (suffix.size() > s.size()) return false;
    const std::size_t off = s.size() - suffix.size();
    for (std::size_t i = 0; i < suffix.size(); ++i) {
        unsigned char a = static_cast<unsigned char>(s[off + i]);
        unsigned char b = static_cast<unsigned char>(suffix[i]);
        if (a < 128) a = static_cast<unsigned char>(std::tolower(a));
        if (a != b) return false;
    }
    return true;
}

std::string modifier_prefix(int kind, const std::string& key) {
    switch (kind) {
        case 1: return "{";
        case 2: return "\\boldsymbol{";
        case 3: return "\\mathcal{";
        case 4: return "\\mathfrak{";
        case 5: return "\\left\\|{";
        case 6: return "\\left\\langle{";
        case 7: return "\\left|{";
        case 8: return "\\mathscr{";
        default: return "\\" + key + "{";
    }
}

std::string modifier_suffix(int kind) {
    switch (kind) {
        case 1: return "}'";
        case 5: return "}\\right\\|";
        case 6: return "}\\right\\rangle";
        case 7: return "}\\right|";
        default: return "}";
    }
}

// Iterative form of upstream translate(): recursively peeling suffix modifiers
// with a 100k-deep chain used to overflow the C++ stack (and copy the
// remaining name at every level).  The order of suffix checks and the output
// shape are identical to the recursive version.
std::string translate(const std::string& s) {
    const std::map<std::string, std::string>& greek = tex_greek_dictionary();
    std::size_t n = 0;
    const ModifierEntry* mods = modifiers_begin(n);
    struct AppliedModifier {
        const char* key;
        int kind;
    };
    std::vector<AppliedModifier> chain;
    std::string cur = s;
    std::string result;
    for (;;) {
        std::map<std::string, std::string>::const_iterator it = greek.find(cur);
        if (it != greek.end()) {
            result = it->second;
            break;
        }
        if (cur.size() <= 64) {
            const std::string lower = to_lower_ascii(cur);
            if (is_greek_letter(lower)) {
                result = "\\" + lower;
                break;
            }
        }
        if (is_other_symbol(cur)) {
            result = "\\" + cur;
            break;
        }
        bool matched = false;
        for (std::size_t i = 0; i < n; ++i) {
            const std::string key(mods[i].key);
            if (cur.size() > key.size() && ends_with_case_insensitive(cur, key)) {
                cur.resize(cur.size() - key.size());
                chain.push_back(AppliedModifier{mods[i].key, mods[i].kind});
                matched = true;
                break;
            }
        }
        if (!matched) {
            result = cur;
            break;
        }
    }
    // Build the nested wrappers in one pass: prefix outer-to-inner and
    // suffix inner-to-outer, then concatenate once.  Repeatedly wrapping
    // `result` made a 100k-modifier name take quadratic time and memory.
    std::string prefix;
    std::string suffix;
    for (std::vector<AppliedModifier>::const_iterator it = chain.begin();
         it != chain.end(); ++it) {
        prefix += modifier_prefix(it->kind, it->key);
    }
    for (std::vector<AppliedModifier>::const_reverse_iterator it = chain.rbegin();
         it != chain.rend(); ++it) {
        suffix += modifier_suffix(it->kind);
    }
    return prefix + result + suffix;
}

struct NameParts {
    std::string name;
    std::vector<std::string> supers;
    std::vector<std::string> subs;
};

bool is_ascii_digit(unsigned char c) { return c >= '0' && c <= '9'; }

struct Utf8Unit {
    std::size_t offset;
    std::uint32_t cp;
    bool valid;
};

// Decode UTF-8 code units for Unicode-aware symbol splitting.  Invalid bytes
// are kept as one-byte units with valid=false (neither digit nor word).
std::vector<Utf8Unit> decode_utf8_units(const std::string& s) {
    std::vector<Utf8Unit> out;
    const std::size_t len = s.size();
    std::size_t i = 0;
    while (i < len) {
        const unsigned char c0 = static_cast<unsigned char>(s[i]);
        std::size_t need = 0;
        std::uint32_t cp = 0xFFFFFFFFu;
        bool ok = false;
        if (c0 < 0x80) {
            cp = c0;
            ok = true;
        } else if (c0 >= 0xC2 && c0 <= 0xDF && i + 1 < len) {
            const unsigned char c1 = static_cast<unsigned char>(s[i + 1]);
            if (c1 >= 0x80 && c1 <= 0xBF) {
                cp = (static_cast<std::uint32_t>(c0 & 0x1F) << 6) |
                     static_cast<std::uint32_t>(c1 & 0x3F);
                ok = true;
                need = 1;
            }
        } else if (c0 >= 0xE0 && c0 <= 0xEF && i + 2 < len) {
            const unsigned char c1 = static_cast<unsigned char>(s[i + 1]);
            const unsigned char c2 = static_cast<unsigned char>(s[i + 2]);
            const bool c1_ok =
                (c0 == 0xE0) ? (c1 >= 0xA0 && c1 <= 0xBF)
                : (c0 == 0xED) ? (c1 >= 0x80 && c1 <= 0x9F)
                               : (c1 >= 0x80 && c1 <= 0xBF);
            if (c1_ok && c2 >= 0x80 && c2 <= 0xBF) {
                cp = (static_cast<std::uint32_t>(c0 & 0x0F) << 12) |
                     (static_cast<std::uint32_t>(c1 & 0x3F) << 6) |
                     static_cast<std::uint32_t>(c2 & 0x3F);
                ok = true;
                need = 2;
            }
        } else if (c0 >= 0xF0 && c0 <= 0xF4 && i + 3 < len) {
            const unsigned char c1 = static_cast<unsigned char>(s[i + 1]);
            const unsigned char c2 = static_cast<unsigned char>(s[i + 2]);
            const unsigned char c3 = static_cast<unsigned char>(s[i + 3]);
            const bool c1_ok =
                (c0 == 0xF0) ? (c1 >= 0x90 && c1 <= 0xBF)
                : (c0 == 0xF4) ? (c1 >= 0x80 && c1 <= 0x8F)
                               : (c1 >= 0x80 && c1 <= 0xBF);
            if (c1_ok && c2 >= 0x80 && c2 <= 0xBF && c3 >= 0x80 && c3 <= 0xBF) {
                cp = (static_cast<std::uint32_t>(c0 & 0x07) << 18) |
                     (static_cast<std::uint32_t>(c1 & 0x3F) << 12) |
                     (static_cast<std::uint32_t>(c2 & 0x3F) << 6) |
                     static_cast<std::uint32_t>(c3 & 0x3F);
                ok = true;
                need = 3;
            }
        }
        out.push_back(Utf8Unit{i, cp, ok});
        i += ok ? need + 1 : 1;
    }
    return out;
}

bool in_unicode_ranges(const unsigned int ranges[][2], std::size_t count,
                       std::uint32_t cp) {
    std::size_t lo = 0;
    std::size_t hi = count;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (cp < ranges[mid][0]) {
            hi = mid;
        } else if (cp > ranges[mid][1]) {
            lo = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

bool is_unicode_digit(std::uint32_t cp) {
    return in_unicode_ranges(unicode_detail::kDigitRanges,
                             unicode_detail::kDigitRangeCount, cp);
}

bool is_unicode_word_non_digit(std::uint32_t cp) {
    return in_unicode_ranges(unicode_detail::kWordRanges,
                             unicode_detail::kWordRangeCount, cp);
}

// sympy/printing/conventions.py split_super_sub
NameParts split_super_sub(const std::string& text) {
    NameParts out;
    if (text.empty()) {
        out.name = text;
        return out;
    }
    std::size_t pos = 0;
    bool has_name = false;
    const std::size_t len = text.size();
    while (pos < len) {
        std::size_t start = pos + 1;
        if (text[pos] == '_' && pos + 1 < len && text[pos + 1] == '_') {
            start += 1;
        }
        std::size_t pos_hat = text.find('^', start);
        if (pos_hat == std::string::npos) pos_hat = len;
        std::size_t pos_usc = text.find('_', start);
        if (pos_usc == std::string::npos) pos_usc = len;
        const std::size_t pos_next = std::min(pos_hat, pos_usc);
        const std::string part = text.substr(pos, pos_next - pos);
        pos = pos_next;
        if (!has_name) {
            out.name = part;
            has_name = true;
        } else if (!part.empty() && part[0] == '^') {
            out.supers.push_back(part.substr(1));
        } else if (part.size() >= 2 && part[0] == '_' && part[1] == '_') {
            out.supers.push_back(part.substr(2));
        } else if (!part.empty() && part[0] == '_') {
            out.subs.push_back(part.substr(1));
        } else {
            throw std::runtime_error("This should never happen.");
        }
    }
    // _name_with_digits_p = re.compile(r'^([^\W\d_]+)(\d+)$', re.UNICODE)
    if (!out.name.empty()) {
        const std::vector<Utf8Unit> units = decode_utf8_units(out.name);
        std::size_t i = units.size();
        while (i > 0 && units[i - 1].valid && is_unicode_digit(units[i - 1].cp)) {
            --i;
        }
        if (i > 0 && i < units.size()) {
            bool prefix_ok = true;
            for (std::size_t j = 0; j < i; ++j) {
                if (!units[j].valid || !is_unicode_word_non_digit(units[j].cp)) {
                    prefix_ok = false;
                    break;
                }
            }
            if (prefix_ok) {
                const std::size_t byte_pos = units[i].offset;
                const std::string digits = out.name.substr(byte_pos);
                out.name = out.name.substr(0, byte_pos);
                out.subs.insert(out.subs.begin(), digits);
            }
        }
    }
    return out;
}

std::string replace_all(std::string s, const std::string& from,
                        const std::string& to) {
    if (from.empty()) return s;
    std::size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

std::string deal_with_super_sub(const std::string& text, bool disable_split) {
    NameParts parts;
    if (text.find('{') != std::string::npos) {
        parts.name = text;
        return parts.name;
    }
    if (disable_split) {
        parts.name = replace_all(replace_all(text, "_", "\\_"), "^", "\\^");
    } else {
        parts = split_super_sub(text);
    }
    std::string name = translate(parts.name);
    std::vector<std::string> supers;
    std::vector<std::string> subs;
    for (std::size_t i = 0; i < parts.supers.size(); ++i) {
        supers.push_back(translate(parts.supers[i]));
    }
    for (std::size_t i = 0; i < parts.subs.size(); ++i) {
        subs.push_back(translate(parts.subs[i]));
    }
    if (!supers.empty()) {
        name += "^{";
        for (std::size_t i = 0; i < supers.size(); ++i) {
            if (i != 0) name += " ";
            name += supers[i];
        }
        name += "}";
    }
    if (!subs.empty()) {
        name += "_{";
        for (std::size_t i = 0; i < subs.size(); ++i) {
            if (i != 0) name += " ";
            name += subs[i];
        }
        name += "}";
    }
    return name;
}

// ---------------------------------------------------------------------------
// Small expression helpers


bool is_number_expr(const ExprPtr& e) {
    switch (e->kind()) {
        case NodeKind_Symbol:
            return false;
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
        case NodeKind_ComplexInfinity:
            return true;
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            return false;
        case NodeKind_Add:
        case NodeKind_Mul:
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial: {
            const std::vector<ExprPtr>& a = e->args();
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (!is_number_expr(a[i])) return false;
            }
            return true;
        }
        case NodeKind_Pow:
            return is_number_expr(e->args()[0]) && is_number_expr(e->args()[1]);
        case NodeKind_Not:
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
            return false;
    }
    return false;
}

ExprPtr negate_expr(const ExprPtr& e) {
    if (!e) return e;
    switch (e->kind()) {
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
            return detail::numval_neg_expr(e);
        case NodeKind_Add: {
            const std::vector<ExprPtr>& a = e->args();
            std::vector<ExprPtr> out;
            out.reserve(a.size());
            for (std::size_t i = 0; i < a.size(); ++i) {
                out.push_back(negate_expr(a[i]));
            }
            return add(out);
        }
        default:
            return mul(std::vector<ExprPtr>{negative_one(), e});
    }
}

bool could_extract_minus_sign(const ExprPtr& e);

bool add_could_extract_minus_sign(const ExprPtr& e) {
    const std::vector<ExprPtr>& a = e->args();
    std::size_t negative = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (could_extract_minus_sign(a[i])) ++negative;
    }
    const std::size_t positive = a.size() - negative;
    if (positive > negative) return false;
    if (positive < negative) return true;
    if (a.size() == 2) {
        const bool an = is_number_expr(a[0]);
        const bool bn = is_number_expr(a[1]);
        if (an != bn) {
            return could_extract_minus_sign(an ? a[1] : a[0]);
        }
    }
    return detail::sort_key_cmp(e, negate_expr(e)) < 0;
}

bool could_extract_minus_sign(const ExprPtr& e) {
    if (!e) return false;
    switch (e->kind()) {
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
            return detail::numval_is_negative_expr(e);
        case NodeKind_Mul: {
            const ExprPtr neg = negate_expr(e);
            if (eq(e, neg)) return false;
            const std::vector<ExprPtr>& a = e->args();
            if (a.empty()) return false;
            return a[0]->is_Number() && detail::numval_is_negative_expr(a[0]);
        }
        case NodeKind_Add:
            return add_could_extract_minus_sign(e);
        default:
            return false;
    }
}

int precedence_traditional(const ExprPtr& e) {
    switch (e->kind()) {
        case NodeKind_Integer:
            return detail::rat_is_negative(e) ? kPrecAdd : kPrecAtom;
        case NodeKind_Rational:
            return detail::rat_is_negative(e) ? kPrecAdd : kPrecMul;
        case NodeKind_Float:
            return detail::numval_is_negative_expr(e) ? kPrecAdd : kPrecAtom;
        case NodeKind_Mul:
            return could_extract_minus_sign(e) ? kPrecAdd : kPrecMul;
        case NodeKind_Add:
            return kPrecAdd;
        case NodeKind_Pow:
            return kPrecPow;
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial:
            return kPrecFunc;
        case NodeKind_Not:
            return kPrecNot;
        case NodeKind_And:
            return kPrecAnd;
        case NodeKind_Or:
            return kPrecOr;
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
            return kPrecXor;
        case NodeKind_Symbol:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
        case NodeKind_ComplexInfinity:
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            return kPrecAtom;
    }
    return kPrecAtom;
}

bool is_function_node(NodeKind k) {
    return k == NodeKind_Exp || k == NodeKind_Log ||
           k == NodeKind_Factorial || k == NodeKind_Subfactorial ||
           k == NodeKind_Factorial2 || k == NodeKind_RisingFactorial ||
           k == NodeKind_FallingFactorial || k == NodeKind_Binomial;
}

std::size_t count_whitespace_tokens(const std::string& s) {
    std::size_t count = 0;
    bool in_token = false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (std::isspace(c) != 0) {
            in_token = false;
        } else if (!in_token) {
            in_token = true;
            ++count;
        }
    }
    return count;
}

std::string strip_whitespace(const std::string& s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b])) != 0) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])) != 0) --e;
    return s.substr(b, e - b);
}

bool ends_with_digit_or_brace_space(const std::string& s) {
    std::size_t i = s.size();
    while (i > 0 && (s[i - 1] == '}' || s[i - 1] == ' ')) --i;
    return i > 0 && is_ascii_digit(static_cast<unsigned char>(s[i - 1]));
}

bool starts_with_number_tex(const std::string& s) {
    if (s.empty()) return false;
    if (is_ascii_digit(static_cast<unsigned char>(s[0]))) return true;
    if (s.compare(0, 6, "\\frac{") != 0) return false;
    std::size_t i = 6;
    const std::size_t n = s.size();
    const std::size_t num_start = i;
    while (i < n && is_ascii_digit(static_cast<unsigned char>(s[i]))) ++i;
    if (i == num_start || i >= n || s[i] != '}') return false;
    ++i;
    if (i >= n || s[i] != '{') return false;
    ++i;
    const std::size_t den_start = i;
    while (i < n && is_ascii_digit(static_cast<unsigned char>(s[i]))) ++i;
    return i > den_start && i < n && s[i] == '}';
}

bool between_two_numbers(const std::string& last_term,
                         const std::string& next_term) {
    return ends_with_digit_or_brace_space(last_term) &&
           starts_with_number_tex(next_term);
}

// sympy/simplify/radsimp.py fraction(expr, exact=True) for the node kinds in
// this slice.  Unevaluated Muls are represented by their canonical product.
std::pair<ExprPtr, ExprPtr> fraction_exact(const ExprPtr& expr) {
    std::vector<ExprPtr> numer;
    std::vector<ExprPtr> denom;
    std::vector<ExprPtr> terms;
    if (expr->is_Mul()) {
        terms = expr->args();
    } else {
        terms.push_back(expr);
    }
    for (std::size_t i = 0; i < terms.size(); ++i) {
        const ExprPtr& term = terms[i];
        if (term->is_Pow() || term->is_Exp()) {
            ExprPtr base;
            ExprPtr exp;
            if (term->is_Pow()) {
                base = term->args()[0];
                exp = term->args()[1];
            } else {
                base = exp1();
                exp = term->args()[0];
            }
            if (is_number_expr(exp) && could_extract_minus_sign(exp)) {
                if (exp->is_Integer() && detail::rat_data(exp).p == -1) {
                    denom.push_back(base);
                } else {
                    // Upstream uses Pow(base, -exp, evaluate=False); keep the
                    // exact node shape for printing (e.g. E**1/2 prints as a
                    // radical here while evaluated exp(1/2) prints e^{1/2}).
                    denom.push_back(
                        Pow::from_canonical_args(base, negate_expr(exp)));
                }
            } else {
                numer.push_back(term);
            }
        } else if (term->kind() == NodeKind_Rational) {
            const detail::RatData& d = detail::rat_data(term);
            if (d.p != 1) numer.push_back(detail::make_int(d.p));
            denom.push_back(detail::make_int(d.q));
        } else {
            numer.push_back(term);
        }
    }
    // Upstream builds both with Mul(..., evaluate=False); preserve the exact
    // factor list (no re-evaluation or combining) to match its printing.
    ExprPtr n;
    if (numer.empty()) {
        n = one();
    } else if (numer.size() == 1) {
        n = numer[0];
    } else {
        n = Mul::from_canonical_args(numer);
    }
    ExprPtr d;
    if (denom.empty()) {
        d = one();
    } else if (denom.size() == 1) {
        d = denom[0];
    } else {
        d = Mul::from_canonical_args(denom);
    }
    return std::make_pair(n, d);
}

std::string numeric_settings_mul_symbol(const LatexSettings& s) {
    if (!s.has_mul_symbol) return " ";
    if (s.mul_symbol == "ldot") return R"( \,.\, )";
    if (s.mul_symbol == "dot") return R"( \cdot )";
    if (s.mul_symbol == "times") return R"( \times )";
    return s.mul_symbol;
}

std::string numeric_settings_mul_symbol_numbers(const LatexSettings& s) {
    std::string key;
    if (!s.has_mul_symbol || s.mul_symbol.empty()) {
        key = "dot";
    } else {
        key = s.mul_symbol;
    }
    if (key == "ldot") return R"( \,.\, )";
    if (key == "dot") return R"( \cdot )";
    if (key == "times") return R"( \times )";
    const std::string stripped = strip_whitespace(key);
    if (stripped.empty() || stripped == " " || stripped == "\\" ||
        stripped == "\\," || stripped == "\\:" || stripped == "\\;" ||
        stripped == "\\quad") {
        return " \\cdot ";
    }
    return key;
}

std::string imaginary_unit_latex_text(const std::string& value) {
    if (value == "i") return "i";
    if (value == "ri") return "\\mathrm{i}";
    if (value == "ti") return "\\text{i}";
    if (value == "j") return "j";
    if (value == "rj") return "\\mathrm{j}";
    if (value == "tj") return "\\text{j}";
    return value;
}

// ---------------------------------------------------------------------------
// The printer implementation

const unsigned kMaxLatexPrintDepth = 512;
thread_local unsigned t_latex_print_depth = 0;

struct LatexPrintDepthGuard {
    LatexPrintDepthGuard() {
        if (t_latex_print_depth >= kMaxLatexPrintDepth) {
            throw BaseCoreError("printing: maximum recursion depth exceeded");
        }
        ++t_latex_print_depth;
    }
    ~LatexPrintDepthGuard() { --t_latex_print_depth; }
    LatexPrintDepthGuard(const LatexPrintDepthGuard&) = delete;
    LatexPrintDepthGuard& operator=(const LatexPrintDepthGuard&) = delete;
};

class LatexImpl {
public:
    explicit LatexImpl(const LatexSettings& s)
        : s_(s),
          separator_(numeric_settings_mul_symbol(s)),
          numbersep_(numeric_settings_mul_symbol_numbers(s)),
          imaginary_unit_tex_(imaginary_unit_latex_text(s.imaginary_unit)) {}

    std::string print(const ExprPtr& expr) {
        if (!expr) return std::string();
        LatexPrintDepthGuard depth_guard;
        switch (expr->kind()) {
            case NodeKind_Symbol:
                return print_symbol(expr);
            case NodeKind_Integer:
            case NodeKind_Rational:
                return print_rational(expr);
            case NodeKind_Float:
                return print_float(expr);
            case NodeKind_ImaginaryUnit:
                return imaginary_unit_tex_;
            case NodeKind_Exp1:
                return "e";
            case NodeKind_Pi:
                return "\\pi";
            case NodeKind_ComplexInfinity:
                return "\\tilde{\\infty}";
            case NodeKind_Add:
                return print_add(expr);
            case NodeKind_Mul:
                return print_mul(expr);
            case NodeKind_Pow:
                return print_pow(expr);
            case NodeKind_BooleanTrue:
                return "\\text{True}";
            case NodeKind_BooleanFalse:
                return "\\text{False}";
            case NodeKind_And:
                return print_sorted_logop(expr, "\\wedge");
            case NodeKind_Or:
                return print_sorted_logop(expr, "\\vee");
            case NodeKind_Xor:
                return print_sorted_logop(expr, "\\veebar");
            case NodeKind_Implies:
                return print_logop(expr->args(), "\\Rightarrow");
            case NodeKind_Equivalent:
                return print_sorted_logop(expr, "\\Leftrightarrow");
            case NodeKind_Not:
                return print_not(expr);
            case NodeKind_Exp:
                return print_exp(expr, std::string());
            case NodeKind_Log:
                return print_log(expr, std::string());
            case NodeKind_Factorial:
            case NodeKind_Subfactorial:
            case NodeKind_Factorial2:
            case NodeKind_RisingFactorial:
            case NodeKind_FallingFactorial:
            case NodeKind_Binomial:
                return print_combinatorial(expr, std::string());
            case NodeKind_ITE:
                return print_basic_fallback(expr);
            case NodeKind_EmptySet:
                return "\\emptyset";
            case NodeKind_UniversalSet:
                return "\\mathbb{U}";
            case NodeKind_FiniteSet: {
                const std::vector<ExprPtr>& a = expr->args();
                std::string out = "\\left\\{";
                for (std::size_t i = 0; i < a.size(); ++i) {
                    if (i != 0) out += ", ";
                    out += print(a[i]);
                }
                out += "\\right\\}";
                return out;
            }
            case NodeKind_Interval: {
                const Interval& in = static_cast<const Interval&>(*expr);
                std::string l = in.left_open() ? "(" : "[";
                std::string r = in.right_open() ? ")" : "]";
                return "\\left" + l + print(in.start()) + ", " +
                       print(in.end()) + "\\right" + r;
            }
            case NodeKind_Union:
            case NodeKind_Intersection: {
                const char* sep = expr->kind() == NodeKind_Union
                                      ? " \\cup "
                                      : " \\cap ";
                const std::vector<ExprPtr>& a = expr->args();
                std::string out;
                for (std::size_t i = 0; i < a.size(); ++i) {
                    if (i != 0) out += sep;
                    out += print(a[i]);
                }
                return out;
            }
            case NodeKind_Complement: {
                const Complement& comp = static_cast<const Complement&>(*expr);
                return print(comp.base()) + " \\setminus " +
                       print(comp.subtracted());
            }
        }
        return print_basic_fallback(expr);
    }

private:
    const LatexSettings s_;
    const std::string separator_;
    const std::string numbersep_;
    const std::string imaginary_unit_tex_;

    bool fold_short_frac() const { return s_.fold_short_frac > 0; }

    std::string parenthesize(const ExprPtr& item, int level,
                             bool is_neg = false, bool strict = false) {
        const int prec_val = precedence_traditional(item);
        if (is_neg && strict) {
            return "\\left(" + print(item) + "\\right)";
        }
        if (prec_val < level || (!strict && prec_val <= level)) {
            return "\\left(" + print(item) + "\\right)";
        }
        return print(item);
    }

    std::string parenthesize_super(const std::string& s) const {
        if (s.find('^') != std::string::npos ||
            s.find('\'') != std::string::npos) {
            if (s_.parenthesize_super) {
                return "\\left(" + s + "\\right)";
            }
            return "{" + s + "}";
        }
        return s;
    }

    bool needs_mul_brackets(const ExprPtr& expr, bool first, bool last) {
        (void)last;
        if (expr->is_Mul()) {
            if (!first && could_extract_minus_sign(expr)) return true;
        } else if (precedence_traditional(expr) < kPrecMul) {
            return true;
        }
        return false;
    }

    std::string do_exponent(const std::string& expr,
                            const std::string& exp) const {
        if (!exp.empty()) {
            return "\\left(" + expr + "\\right)^{" + exp + "}";
        }
        return expr;
    }

    std::string print_symbol(const ExprPtr& expr) const {
        const std::string& name = static_cast<const Symbol&>(*expr).name();
        std::map<std::string, std::string>::const_iterator it =
            s_.symbol_names.find(name);
        if (it != s_.symbol_names.end()) return it->second;
        return deal_with_super_sub(name, s_.disable_split_super_sub);
    }

    std::string print_rational(const ExprPtr& expr) const {
        if (expr->is_Integer()) {
            return static_cast<const Rational&>(*expr).p_str();
        }
        const detail::RatData& d = detail::rat_data(expr);
        if (d.q == 1) {
            return static_cast<const Rational&>(*expr).p_str();
        }
        std::string sign;
        cpp_int p = d.p;
        if (p < 0) {
            sign = "- ";
            p = -p;
        }
        const std::string ps = p.str();
        const std::string qs = d.q.str();
        if (fold_short_frac()) {
            return sign + ps + " / " + qs;
        }
        return sign + "\\frac{" + ps + "}{" + qs + "}";
    }

    static std::string replace_decimal_dot(std::string s) {
        std::size_t pos = 0;
        while ((pos = s.find('.', pos)) != std::string::npos) {
            s.replace(pos, 1, "{,}");
            pos += 3;
        }
        return s;
    }

    std::string print_float(const ExprPtr& expr) const {
        const detail::FloatData& fd = detail::float_data(*expr);
        const long long dps = detail::prec_to_dps(fd.prec);
        const bool strip = !s_.full_prec;
        const std::string str_real =
            detail::to_str(fd.mpf, dps, strip, s_.has_min, s_.min_fixed,
                           s_.has_max, s_.max_fixed);
        const std::size_t epos = str_real.find('e');
        if (epos != std::string::npos) {
            std::string mant = str_real.substr(0, epos);
            std::string exp = str_real.substr(epos + 1);
            if (!exp.empty() && exp[0] == '+') exp = exp.substr(1);
            if (s_.decimal_separator == "comma") {
                mant = replace_decimal_dot(mant);
            }
            return mant + numbersep_ + "10^{" + exp + "}";
        }
        if (str_real == "+inf" || str_real == "inf") return "\\infty";
        if (str_real == "-inf") return "- \\infty";
        if (s_.decimal_separator == "comma") {
            return replace_decimal_dot(str_real);
        }
        return str_real;
    }

    // -- Add ---------------------------------------------------------------

    static ExprPtr leading_rational_coeff(const ExprPtr& e) {
        if (e->is_Number()) return e;
        if (e->is_Mul() && !e->args().empty() && e->args()[0]->is_Number()) {
            return e->args()[0];
        }
        return one();
    }

    static bool negative_coeff(const ExprPtr& term) {
        ExprPtr c = term;
        if (term->is_Mul()) c = term->args()[0];
        if (c->is_Number()) return detail::numval_is_negative_expr(c);
        return false;
    }

    static bool explicit_imaginary(const ExprPtr& term) {
        if (term->is_ImaginaryUnit()) return true;
        if (term->is_Mul()) {
            const std::vector<ExprPtr>& a = term->args();
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (a[i]->is_ImaginaryUnit()) return true;
            }
        }
        return false;
    }

    static int compare_pretty(const ExprPtr& a, const ExprPtr& b) {
        if (a->is_Rational() && b->is_Rational()) {
            return detail::rat_cmp(a, b);
        }
        return a->compare(*b);
    }

    static bool pretty_less(const ExprPtr& a, const ExprPtr& b) {
        return compare_pretty(a, b) < 0;
    }

    std::vector<ExprPtr> ordered_terms(const ExprPtr& expr) {
        const std::string& order = s_.order;
        if (order == "none") {
            return expr->args();
        }
        if (order == "old") {
            std::vector<ExprPtr> terms = expr->args();
            std::stable_sort(terms.begin(), terms.end(), pretty_less);
            return terms;
        }
        std::vector<ExprPtr> terms = as_ordered_terms(expr);
        if (terms.size() == 2) {
            const ExprPtr& a = terms[0];
            const ExprPtr& b = terms[1];
            const bool ia = explicit_imaginary(a);
            const bool ib = explicit_imaginary(b);
            const bool na = negative_coeff(a);
            const bool nb = negative_coeff(b);
            const bool reverse =
                (ia && !ib) ||
                (ia == ib &&
                 ((na && !nb) ||
                  (na && nb && a->is_Number() && !b->is_Number())));
            if (reverse) std::swap(terms[0], terms[1]);
        }
        return terms;
    }

    std::string print_add(const ExprPtr& expr) {
        std::vector<ExprPtr> terms = ordered_terms(expr);
        std::string tex;
        for (std::size_t i = 0; i < terms.size(); ++i) {
            ExprPtr term = terms[i];
            if (i == 0) {
                // no sign
            } else if (could_extract_minus_sign(term)) {
                tex += " - ";
                term = negate_expr(term);
            } else {
                tex += " + ";
            }
            std::string term_tex = print(term);
            if (term->is_Add()) {
                term_tex = "\\left(" + term_tex + "\\right)";
            }
            tex += term_tex;
        }
        return tex;
    }

    // -- Mul ---------------------------------------------------------------

    std::string convert_args(const std::vector<ExprPtr>& args) {
        std::string tex;
        std::string last_term_tex;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const ExprPtr& term = args[i];
            std::string term_tex = print(term);
            if (needs_mul_brackets(term, i == 0, i + 1 == args.size())) {
                term_tex = "\\left(" + term_tex + "\\right)";
            }
            if (between_two_numbers(last_term_tex, term_tex)) {
                tex += numbersep_;
            } else if (!tex.empty()) {
                tex += separator_;
            }
            tex += term_tex;
            last_term_tex = term_tex;
        }
        return tex;
    }

    std::string convert(const ExprPtr& expr) {
        if (!expr->is_Mul()) return print(expr);
        std::vector<ExprPtr> args;
        if (s_.order != "old" && s_.order != "none") {
            args = as_ordered_factors(expr);
        } else {
            args = expr->args();
        }
        return convert_args(args);
    }

    std::string print_mul(const ExprPtr& expr) {
        bool include_parens = false;
        ExprPtr cleaned = expr;
        std::string tex;
        if (could_extract_minus_sign(cleaned)) {
            cleaned = negate_expr(cleaned);
            tex = "- ";
            if (cleaned->is_Add()) {
                tex += "\\left(";
                include_parens = true;
            }
        }
        const std::pair<ExprPtr, ExprPtr> frac = fraction_exact(cleaned);
        const ExprPtr numer = frac.first;
        const ExprPtr denom = frac.second;
        if (eq(denom, one())) {
            tex += convert(cleaned);
        } else {
            const std::string snumer = convert(numer);
            const std::string sdenom = convert(denom);
            const std::size_t ldenom = count_whitespace_tokens(sdenom);
            const double ratio = s_.long_frac_ratio;
            if (fold_short_frac() && ldenom <= 2 &&
                sdenom.find('^') == std::string::npos) {
                if (needs_mul_brackets(numer, false, false)) {
                    tex += "\\left(" + snumer + "\\right) / " + sdenom;
                } else {
                    tex += snumer + " / " + sdenom;
                }
            } else if (s_.has_long_frac_ratio &&
                       static_cast<double>(count_whitespace_tokens(snumer)) >
                           ratio * static_cast<double>(ldenom)) {
                if (needs_mul_brackets(numer, false, true)) {
                    tex += "\\frac{1}{" + sdenom + "}" + separator_ +
                           "\\left(" + snumer + "\\right)";
                } else if (numer->is_Mul()) {
                    ExprPtr a = one();
                    ExprPtr b = one();
                    const std::vector<ExprPtr>& nargs = numer->args();
                    for (std::size_t i = 0; i < nargs.size(); ++i) {
                        const ExprPtr& x = nargs[i];
                        const ExprPtr ax = mul(a, x);
                        const double lhs =
                            static_cast<double>(count_whitespace_tokens(
                                convert(ax)));
                        if (needs_mul_brackets(x, false, false) ||
                            lhs > ratio * static_cast<double>(ldenom)) {
                            b = mul(b, x);
                        } else {
                            a = ax;
                        }
                    }
                    if (needs_mul_brackets(b, false, true)) {
                        tex += "\\frac{" + convert(a) + "}{" + sdenom + "}" +
                               separator_ + "\\left(" + convert(b) +
                               "\\right)";
                    } else {
                        tex += "\\frac{" + convert(a) + "}{" + sdenom + "}" +
                               separator_ + convert(b);
                    }
                } else {
                    tex += "\\frac{1}{" + sdenom + "}" + separator_ + snumer;
                }
            } else {
                tex += "\\frac{" + snumer + "}{" + sdenom + "}";
            }
        }
        if (include_parens) tex += "\\right)";
        return tex;
    }

    // -- Pow ---------------------------------------------------------------

    std::string helper_standard_power(const ExprPtr& base,
                                      const ExprPtr& exp) {
        std::string exp_tex = print(exp);
        if (exp->is_Pow()) exp_tex = parenthesize_super(exp_tex);
        std::string base_tex = parenthesize(base, kPrecPow);
        if (base->is_Symbol()) {
            base_tex = parenthesize_super(base_tex);
        } else if (base->is_Float()) {
            base_tex = "{" + base_tex + "}";
        }
        return base_tex + "^{" + exp_tex + "}";
    }

    std::string print_pow(const ExprPtr& expr) {
        const ExprPtr& base = expr->args()[0];
        const ExprPtr& exp = expr->args()[1];
        if (exp->is_Rational()) {
            const detail::RatData& ed = detail::rat_data(exp);
            const cpp_int p = ed.p;
            const cpp_int q = ed.q;
            const bool exp_negative = p < 0;
            const cpp_int abs_p = detail::abs_int(p);
            if (abs_p == 1 && q != 1 && s_.root_notation) {
                const std::string base_tex = print(base);
                std::string tex;
                const std::string qs = q.str();
                if (q == 2) {
                    tex = "\\sqrt{" + base_tex + "}";
                } else if (s_.itex) {
                    tex = "\\root{" + qs + "}{" + base_tex + "}";
                } else {
                    tex = "\\sqrt[" + qs + "]{" + base_tex + "}";
                }
                if (exp_negative) return "\\frac{1}{" + tex + "}";
                return tex;
            } else if (s_.fold_frac_powers && q != 1) {
                std::string base_tex = parenthesize(base, kPrecPow);
                if (base->is_Symbol() ||
                    (base->is_Float() &&
                     !detail::numval_is_negative_expr(base))) {
                    base_tex = parenthesize_super(base_tex);
                }
                const std::string pstr = p.str();
                const std::string qstr = q.str();
                if (is_function_node(base->kind())) {
                    return print_function_with_exp(base, pstr + "/" + qstr);
                }
                return base_tex + "^{" + pstr + "/" + qstr + "}";
            } else if (exp_negative) {
                if (eq(base, one())) {
                    if (ed.q == 1 && ed.p == -1) return "\\frac{1}{1}";
                    return print(base) + "^{" + print(exp) + "}";
                }
                if (base->is_Rational()) {
                    const detail::RatData& bd = detail::rat_data(base);
                    // base_p * base_q == abs(base_q) simplifies to p == 1
                    // because Rational keeps q > 0.
                    if (bd.p == 1) {
                        const std::string ps = bd.p.str();
                        const std::string qs = bd.q.str();
                        if (ed.q == 1 && ed.p == -1) {
                            return "\\frac{1}{\\frac{" + ps + "}{" + qs + "}}";
                        }
                        const ExprPtr abs_exp = negate_expr(exp);
                        return "\\frac{1}{(\\frac{" + ps + "}{" + qs +
                               "})^{" + print(abs_exp) + "}}";
                    }
                }
                if (ed.q == 1 && ed.p == -1) {
                    if (fold_short_frac()) {
                        return "1 / " + parenthesize(base, kPrecPow);
                    }
                    return "\\frac{1}{" + print(base) + "}";
                }
                const ExprPtr abs_exp = negate_expr(exp);
                const std::string tex = helper_standard_power(base, abs_exp);
                return "\\frac{1}{" + tex + "}";
            }
        }
        if (is_function_node(base->kind())) {
            return print_function_with_exp(base, print(exp));
        }
        return helper_standard_power(base, exp);
    }

    // -- Functions ---------------------------------------------------------

    std::string print_exp(const ExprPtr& expr, const std::string& exp) {
        const std::string tex = "e^{" + print(expr->args()[0]) + "}";
        return do_exponent(tex, exp);
    }

    std::string print_log(const ExprPtr& expr, const std::string& exp) {
        std::string tex;
        if (expr->args().size() == 2) {
            const std::string argument = print(expr->args()[0]);
            const std::string base = print(expr->args()[1]);
            if (base.size() == 1) {
                tex = "\\log_" + base + "{\\left(" + argument + " \\right)}";
            } else {
                tex = "\\log_{" + base + "}{\\left(" + argument + " \\right)}";
            }
        } else if (!s_.ln_notation) {
            tex = "\\log{\\left(" + print(expr->args()[0]) + " \\right)}";
        } else {
            tex = "\\ln{\\left(" + print(expr->args()[0]) + " \\right)}";
        }
        if (!exp.empty()) return tex + "^{" + exp + "}";
        return tex;
    }

    std::string print_combinatorial(const ExprPtr& expr,
                                    const std::string& exp) {
        switch (expr->kind()) {
            case NodeKind_Subfactorial: {
                const std::string tex =
                    "!" + parenthesize(expr->args()[0], kPrecFunc);
                return do_exponent(tex, exp);
            }
            case NodeKind_Factorial: {
                std::string tex = parenthesize(expr->args()[0], kPrecFunc) + "!";
                if (!exp.empty()) tex += "^{" + exp + "}";
                return tex;
            }
            case NodeKind_Factorial2: {
                std::string tex =
                    parenthesize(expr->args()[0], kPrecFunc) + "!!";
                if (!exp.empty()) tex += "^{" + exp + "}";
                return tex;
            }
            case NodeKind_Binomial: {
                std::string tex = "{\\binom{" + print(expr->args()[0]) + "}{" +
                                  print(expr->args()[1]) + "}}";
                if (!exp.empty()) tex += "^{" + exp + "}";
                return tex;
            }
            case NodeKind_RisingFactorial: {
                const std::string base =
                    parenthesize(expr->args()[0], kPrecFunc);
                const std::string tex =
                    "{" + base + "}^{\\left(" + print(expr->args()[1]) +
                    "\\right)}";
                return do_exponent(tex, exp);
            }
            case NodeKind_FallingFactorial: {
                const std::string sub =
                    parenthesize(expr->args()[1], kPrecFunc);
                const std::string tex =
                    "{\\left(" + print(expr->args()[0]) + "\\right)}_{" + sub +
                    "}";
                return do_exponent(tex, exp);
            }
            default:
                return print(expr);
        }
    }

    std::string print_function_with_exp(const ExprPtr& expr,
                                        const std::string& exp) {
        switch (expr->kind()) {
            case NodeKind_Exp:
                return print_exp(expr, exp);
            case NodeKind_Log:
                return print_log(expr, exp);
            case NodeKind_Factorial:
            case NodeKind_Subfactorial:
            case NodeKind_Factorial2:
            case NodeKind_RisingFactorial:
            case NodeKind_FallingFactorial:
            case NodeKind_Binomial:
                return print_combinatorial(expr, exp);
            default:
                return print(expr);
        }
    }

    // -- Boolean logic -----------------------------------------------------

    std::string print_logop(const std::vector<ExprPtr>& args,
                            const std::string& op_char) {
        std::string tex;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const ExprPtr& arg = args[i];
            const bool wrap = arg->is_Boolean() && !arg->is_Not();
            const std::string arg_tex =
                wrap ? "\\left(" + print(arg) + "\\right)" : print(arg);
            if (i == 0) {
                tex += arg_tex;
            } else {
                tex += " " + op_char + " " + arg_tex;
            }
        }
        return tex;
    }

    std::string print_sorted_logop(const ExprPtr& expr,
                                   const std::string& op_char) {
        std::vector<ExprPtr> args = expr->args();
        std::stable_sort(args.begin(), args.end(),
                         [](const ExprPtr& a, const ExprPtr& b) {
                             return detail::sort_key_cmp(a, b) < 0;
                         });
        return print_logop(args, op_char);
    }

    std::string print_not(const ExprPtr& expr) {
        const ExprPtr& arg = expr->args()[0];
        if (arg->is_Equivalent()) {
            return print_sorted_logop(arg, "\\not\\Leftrightarrow");
        }
        if (arg->is_Implies()) {
            return print_logop(arg->args(), "\\not\\Rightarrow");
        }
        if (arg->is_Boolean() && !arg->is_Not()) {
            return "\\neg \\left(" + print(arg) + "\\right)";
        }
        return "\\neg " + print(arg);
    }

    std::string print_basic_fallback(const ExprPtr& expr) {
        const std::string name =
            deal_with_super_sub(std::string(expr->type_name()),
                                s_.disable_split_super_sub);
        const std::vector<ExprPtr>& a = expr->args();
        if (!a.empty()) {
            std::string out = "\\operatorname{" + name + "}\\left(";
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i != 0) out += ", ";
                out += print(a[i]);
            }
            out += "\\right)";
            return out;
        }
        return "\\text{" + name + "}";
    }
};

}  // namespace

LatexPrinter::LatexPrinter(const LatexSettings& settings) : settings_(settings) {
    const std::string& mode = settings_.mode;
    if (mode != "inline" && mode != "plain" && mode != "equation" &&
        mode != "equation*") {
        throw BaseCoreError(
            "'mode' must be one of 'inline', 'plain', 'equation' or "
            "'equation*'");
    }
    if (settings_.fold_short_frac == -1 && mode == "inline") {
        settings_.fold_short_frac = 1;
    }
}

std::string LatexPrinter::doprint(const ExprPtr& expr) const {
    if (!expr) return std::string();
    LatexImpl impl(settings_);
    const std::string tex = impl.print(expr);
    if (settings_.mode == "plain") return tex;
    if (settings_.mode == "inline") return "$" + tex + "$";
    if (settings_.itex) return "$$" + tex + "$$";
    return "\\begin{" + settings_.mode + "}" + tex + "\\end{" +
           settings_.mode + "}";
}

std::string latex(const ExprPtr& expr) {
    LatexPrinter printer;
    return printer.doprint(expr);
}

std::string latex(const ExprPtr& expr, const LatexSettings& settings) {
    LatexPrinter printer(settings);
    return printer.doprint(expr);
}

namespace {

std::string matrix_latex_impl(const Matrix& matrix,
                              const LatexSettings& settings) {
    // _print_matrix_contents / _print_MatrixBase.  Elements are printed with
    // plain settings so their own mode wrapper is not applied per element.
    LatexSettings element_settings = settings;
    element_settings.mode = "plain";
    element_settings.itex = false;
    LatexPrinter element_printer(element_settings);
    std::vector<std::string> lines;
    lines.reserve(matrix.rows());
    for (std::size_t i = 0; i < matrix.rows(); ++i) {
        std::string line;
        for (std::size_t j = 0; j < matrix.cols(); ++j) {
            if (j != 0) line += " & ";
            line += element_printer.doprint(matrix(
                static_cast<std::ptrdiff_t>(i),
                static_cast<std::ptrdiff_t>(j)));
        }
        lines.push_back(line);
    }
    std::string mat_str;
    if (settings.mode == "inline") {
        mat_str = "smallmatrix";
    } else if (matrix.cols() <= 10) {
        mat_str = "matrix";
    } else {
        mat_str = "array";
    }
    std::string body;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i != 0) body += "\\\\";
        body += lines[i];
    }
    std::string out;
    if (mat_str == "array") {
        std::string columns(matrix.cols(), 'c');
        out = "\\begin{array}{" + columns + "}" + body +
              "\\end{array}";
    } else {
        out = "\\begin{" + mat_str + "}" + body + "\\end{" + mat_str + "}";
    }
    return "\\left[" + out + "\\right]";
}

}  // namespace

std::string latex(const Matrix& matrix) {
    LatexSettings settings;
    std::string tex = matrix_latex_impl(matrix, settings);
    return tex;
}

std::string latex(const Matrix& matrix, const LatexSettings& settings) {
    // Validate mode exactly like LatexPrinter's constructor.
    LatexPrinter validator(settings);
    (void)validator;
    std::string tex = matrix_latex_impl(matrix, settings);
    if (settings.mode == "plain") return tex;
    if (settings.mode == "inline") return "$" + tex + "$";
    if (settings.itex) return "$$" + tex + "$$";
    return "\\begin{" + settings.mode + "}" + tex + "\\end{" +
           settings.mode + "}";
}

}  // namespace printing
}  // namespace symcpp