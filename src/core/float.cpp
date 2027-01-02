// SymC++ core/float.cpp
// Port of sympy.core.numbers.Float (frozen upstream
// 0e98924aa6e5aee612cbe94dcce0f2af10583a86): the constructor Float(num,
// dps=None, precision=None), _literal_float, _decimal_to_Rational_prec,
// _new, _hashable_content and the factories used by the public API.
#include "symcpp/core/numbers.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <cstdint>
#include <limits>
#include <vector>

#include "symcpp/core/coreerrors.hpp"
#include "core/numval_internal.hpp"

namespace symcpp {
namespace detail {

const FloatData& float_data(const Basic& e) {
    return static_cast<const Float&>(e).data();
}

const FloatData& float_data(const ExprPtr& e) { return float_data(*e); }

ExprPtr float_from_mpf(const Mpf& mpf, long long prec, bool zero) {
    // sympy Float._new: zero and _mpf_ == fzero -> S.Zero
    if (zero && mpf_eq(mpf, fzero())) {
        return symcpp::zero();
    }
    if (mpf_eq(mpf, fnan())) {
        throw BaseCoreError("Float: NaN is not supported in this slice");
    }
    if (mpf_eq(mpf, finf())) {
        throw BaseCoreError("Float: Infinity is not supported in this slice");
    }
    if (mpf_eq(mpf, fninf())) {
        throw BaseCoreError("Float: NegativeInfinity is not supported in this slice");
    }
    std::shared_ptr<FloatData> d = std::make_shared<FloatData>();
    d->mpf = mpf_norm(mpf, prec);
    d->prec = prec;
    return ExprPtr(new Float(d));
}

}  // namespace detail

namespace {

using detail::cpp_int;
using detail::FloatData;
using detail::Mpf;

// ---- string helpers (sympy.core.numbers._literal_float) --------------------

bool is_digit(char c) { return c >= '0' && c <= '9'; }

// every '_'-separated group must be a non-empty run of digits
bool digit_groups_ok(const std::string& s) {
    if (s.empty()) return false;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == '_') {
            if (i == start) return false;
            for (std::size_t j = start; j < i; ++j) {
                if (!is_digit(s[j])) return false;
            }
            start = i + 1;
        }
    }
    return true;
}

std::string strip_ws(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// Port of _literal_float (input already lowercased, spaces -> '_').
bool literal_float_ok(const std::string& s) {
    const std::size_t epos = s.find('e');
    std::string m;
    std::string e = "1";
    if (epos != std::string::npos) {
        if (s.find('e', epos + 1) != std::string::npos) return false;
        m = s.substr(0, epos);
        e = s.substr(epos + 1);
        if (!e.empty() && (e[0] == '+' || e[0] == '-')) e = e.substr(1);
        if (e.empty()) return false;
    } else {
        m = s;
    }
    std::string i;
    std::string f = "1";
    const std::size_t dot = m.find('.');
    if (dot != std::string::npos) {
        if (m.find('.', dot + 1) != std::string::npos) return false;
        i = m.substr(0, dot);
        f = m.substr(dot + 1);
    } else {
        i = m;
    }
    if (i.empty() && f.empty()) return false;
    if (!i.empty() && (i[0] == '+' || i[0] == '-')) i = i.substr(1);
    if (i.empty()) i = "1";
    if (f.empty()) f = "1";
    return digit_groups_ok(i) && digit_groups_ok(f) && digit_groups_ok(e);
}

std::string remove_underscores(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t k = 0; k < s.size(); ++k) {
        if (s[k] != '_') out.push_back(s[k]);
    }
    return out;
}

// decimal.Decimal(num).as_tuple() for a literal accepted by _literal_float:
// sign, significant digits (leading zeros stripped, "0" when zero) and
// base-10 exponent.
struct DecParts {
    int sign;
    std::string digits;
    long long exp10;
};

bool parse_decimal(const std::string& normalized, DecParts& out) {
    std::string s = normalized;
    out.sign = 0;
    if (!s.empty() && (s[0] == '+' || s[0] == '-')) {
        out.sign = s[0] == '-' ? 1 : 0;
        s = s.substr(1);
    }
    long long exp_value = 0;
    const std::size_t epos = s.find('e');
    if (epos != std::string::npos) {
        std::string ex = s.substr(epos + 1);
        s = s.substr(0, epos);
        int esign = 0;
        if (!ex.empty() && (ex[0] == '+' || ex[0] == '-')) {
            esign = ex[0] == '-' ? 1 : 0;
            ex = ex.substr(1);
        }
        ex = remove_underscores(ex);
        std::size_t ex_nz = 0;
        while (ex_nz < ex.size() && ex[ex_nz] == '0') ++ex_nz;
        ex = ex.substr(ex_nz);
        if (ex.empty()) ex = "0";
        // keep the exponent inside long long; overflow falls back to from_str
        if (ex.size() > 18) return false;
        long long ev = 0;
        for (std::size_t k = 0; k < ex.size(); ++k) {
            ev = ev * 10 + (ex[k] - '0');
        }
        exp_value = esign ? -ev : ev;
    }
    std::string ipart;
    std::string fpart;
    const std::size_t dot = s.find('.');
    if (dot != std::string::npos) {
        ipart = s.substr(0, dot);
        fpart = s.substr(dot + 1);
    } else {
        ipart = s;
    }
    const std::string idigs = remove_underscores(ipart);
    const std::string fdigs = remove_underscores(fpart);
    std::string all = idigs + fdigs;
    std::size_t first_nz = 0;
    while (first_nz < all.size() && all[first_nz] == '0') ++first_nz;
    if (first_nz == all.size()) {
        out.digits = "0";
    } else {
        out.digits = all.substr(first_nz);
    }
    out.exp10 = exp_value - static_cast<long long>(fdigs.size());
    return true;
}

// Divide-and-conquer base-10 parser: O(M(N) log N) instead of Boost's
// left-to-right O(N^2) per-digit multiply loop on multi-hundred-thousand-digit
// strings.
cpp_int parse_dec_digits_dc(const std::string& digits, std::size_t lo, std::size_t hi) {
    const std::size_t len = hi - lo;
    if (len <= 15) {
        cpp_int out = 0;
        for (std::size_t i = lo; i < hi; ++i) {
            out = out * 10 + (digits[i] - '0');
        }
        return out;
    }
    const std::size_t mid = lo + len / 2;
    cpp_int left = parse_dec_digits_dc(digits, lo, mid);
    cpp_int right = parse_dec_digits_dc(digits, mid, hi);
    return left * detail::pow_int(cpp_int(10), cpp_int(hi - mid)) + right;
}

long long num_digits_int(const cpp_int& v) {
    // sympy.core.intfunc.num_digits: 1 + floor(log10(|v|)).
    // Estimate from binary bit length and correct with exact power-of-10
    // comparisons; avoids converting million-digit integers to decimal strings
    // via O(dps^2) cpp_int decimal formatting just to count digits.
    cpp_int n = v < 0 ? -v : v;
    if (n == 0) return 1;
    const long long bl = static_cast<long long>(boost::multiprecision::msb(n)) + 1;
    const long double log10_2 = 0.301029995663981195213738893507628654114L;
    long long est = static_cast<long long>(static_cast<long double>(bl) * log10_2);
    if (est < 1) est = 1;
    // Keep pow_int(10, est) comfortably below its 20M-bit slice budget even at
    // the maximum 1,000,000-digit mantissa + 1,000,000 exponent.
    if (est > 3500000LL) est = 3500000LL;
    cpp_int p10 = detail::pow_int(cpp_int(10), cpp_int(est));
    while (n < p10 && est > 0) {
        p10 /= 10;
        --est;
    }
    while (est < 3500000LL && n >= p10 * 10) {
        p10 *= 10;
        ++est;
    }
    return est + 1;
}

// sympy.core.numbers._decimal_to_Rational_prec: returns the exact rational
// value and writes len(digits) into prec_out.
ExprPtr decimal_to_rational(const DecParts& p, long long& prec_out) {
    prec_out = static_cast<long long>(p.digits.size());
    if (p.digits.size() > 1000000u) {
        throw BaseCoreError("Float: decimal digit count exceeds slice limit");
    }
    cpp_int d = parse_dec_digits_dc(p.digits, 0, p.digits.size());
    if (p.sign) d = -d;
    // Exact integer/rational materialization of 10**exp10 allocates roughly
    // 3.32*exp10 bits.  The previous 1e9 cap allowed a 12-byte string like
    // "1e500000000" to request a 1.66-billion-bit integer (~200 MB plus heavy
    // squaring time -> OOM).  Cap exact powers at 1,000,000 decimal digits
    // (~3.32M bits, <1 MB) and compare BEFORE negating so LLONG_MIN never
    // overflows unary minus.  Larger decimal exponents in binary-float
    // precision are still supported via float_from_string's from_str path
    // (which computes 10**exp to `prec` bits without exact materialization).
    if (p.exp10 > 1000000LL || p.exp10 < -1000000LL) {
        throw BaseCoreError("Float: decimal exponent too large");
    }
    if (p.exp10 >= 0) {
        return detail::make_int(d * detail::pow_int(cpp_int(10), cpp_int(p.exp10)));
    }
    cpp_int q = detail::pow_int(cpp_int(10), cpp_int(-p.exp10));
    return detail::make_rat(d, q);
}

// Normalize a string argument the way Float.__new__ does.  Returns the
// normalized literal ('' when the argument is a non-finite special value,
// which raises in this slice).
std::string normalize_string_arg(const std::string& raw) {
    std::string num = strip_ws(raw);
    for (std::size_t i = 0; i < num.size(); ++i) {
        if (num[i] == ' ') num[i] = '_';
        num[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(num[i])));
    }
    if (!num.empty() && num[0] == '.' && num.size() > 1) {
        num = "0" + num;
    } else if (num.size() > 2 && num.compare(0, 2, "-.") == 0) {
        num = "-0." + num.substr(2);
    } else if (num == "inf" || num == "+inf") {
        throw BaseCoreError("Float: Infinity is not supported in this slice");
    } else if (num == "-inf") {
        throw BaseCoreError("Float: NegativeInfinity is not supported in this slice");
    } else if (num == "nan") {
        throw BaseCoreError("Float: NaN is not supported in this slice");
    } else if (!literal_float_ok(num)) {
        throw BaseCoreError("Float: string-float not recognized: '" + raw + "'");
    }
    return num;
}

// sympy Float.__new__ with a string argument.
// has_dps / has_prec select the dose: neither = sympy default branch,
// dps only, or binary precision only.
ExprPtr float_from_string(const std::string& raw, bool has_dps, long long dps,
                          bool has_prec, long long precision) {
    const std::string num = normalize_string_arg(raw);
    long long prec = 0;
    if (!has_dps && !has_prec) {
        long long d = 15;
        DecParts parts;
        if (parse_decimal(num, parts)) {
            long long dprec = 0;
            ExprPtr rv = decimal_to_rational(parts, dprec);
            d = dprec;
            const bool isint = num.find('.') == std::string::npos;
            if (rv->is_Integer() && isint) {
                const detail::RatData& rd = detail::rat_data(rv);
                const long long nd = num_digits_int(rd.p);
                if (nd > d) d = nd;
            }
            if (d < 15) d = 15;
            prec = detail::dps_to_prec(d);
            Mpf mpf;
            if (rv->is_Integer()) {
                mpf = detail::from_int(detail::rat_data(rv).p, prec, detail::RoundNearest);
            } else {
                const detail::RatData& rd = detail::rat_data(rv);
                mpf = detail::from_rational(rd.p, rd.q, prec, detail::RoundNearest);
            }
            return detail::float_from_mpf(mpf, prec, false);
        }
        prec = detail::dps_to_prec(15);
    } else if (has_prec) {
        if (precision < 1 || precision > 10000000) {
            throw BaseCoreError("Float: binary precision out of slice range");
        }
        prec = precision;
    } else {
        if (dps < 1 || dps > 1000000) {
            throw BaseCoreError("Float: dps out of slice range");
        }
        prec = detail::dps_to_prec(dps);
    }
    const Mpf mpf = detail::from_str(num, prec, detail::RoundNearest);
    return detail::float_from_mpf(mpf, prec, false);
}

ExprPtr float_from_double(double num, bool has_dps, long long dps, bool has_prec,
                          long long precision) {
    if (std::isinf(num)) {
        throw BaseCoreError(num > 0 ? "Float: Infinity is not supported in this slice"
                                    : "Float: NegativeInfinity is not supported in this slice");
    }
    if (std::isnan(num)) {
        throw BaseCoreError("Float: NaN is not supported in this slice");
    }
    if (num == 0.0) {
        // Float.__new__ replaces a zero float by the string '0'
        return float_from_string("0", has_dps, dps, has_prec, precision);
    }
    long long prec;
    if (!has_dps && !has_prec) {
        prec = detail::dps_to_prec(15);
    } else if (has_prec) {
        if (precision < 1 || precision > 10000000) {
            throw BaseCoreError("Float: binary precision out of slice range");
        }
        prec = precision;
    } else {
        if (dps < 1 || dps > 1000000) {
            throw BaseCoreError("Float: dps out of slice range");
        }
        prec = detail::dps_to_prec(dps);
    }
    const Mpf mpf = detail::from_double(num, prec, detail::RoundNearest);
    return detail::float_from_mpf(mpf, prec, false);
}

ExprPtr float_from_expr(const ExprPtr& num, bool has_dps, long long dps, bool has_prec,
                        long long precision) {
    if (!num || !num->is_Number()) {
        throw BaseCoreError("Float: expected a Number argument");
    }
    if (!has_dps && !has_prec && num->is_Float()) {
        return num;  // sympy: if isinstance(num, Float): return num
    }
    long long prec;
    if (has_prec) {
        if (precision < 1 || precision > 10000000) {
            throw BaseCoreError("Float: binary precision out of slice range");
        }
        prec = precision;
    } else if (has_dps) {
        if (dps < 1 || dps > 1000000) {
            throw BaseCoreError("Float: dps out of slice range");
        }
        prec = detail::dps_to_prec(dps);
    } else {
        prec = detail::dps_to_prec(15);
    }
    if (num->is_Float()) {
        const Mpf mpf = detail::mpf_norm(detail::float_data(num).mpf, prec);
        return detail::float_from_mpf(mpf, prec, false);
    }
    if (num->is_Integer()) {
        // Float.__new__ routes Python ints / Integer through str(num)
        const detail::RatData& rd = detail::rat_data(num);
        return float_from_string(rd.p.convert_to<std::string>(), has_dps, dps, has_prec,
                                 precision);
    }
    // Rational: _as_mpf_val(precision) = from_rational(p, q, prec, round_nearest)
    const detail::RatData& rd = detail::rat_data(num);
    const Mpf mpf = detail::from_rational(rd.p, rd.q, prec, detail::RoundNearest);
    return detail::float_from_mpf(mpf, prec, false);
}

}  // namespace

// ---- Float public factories ------------------------------------------------

ExprPtr Float::make(const std::string& num) {
    return float_from_string(num, false, 0, false, 0);
}
ExprPtr Float::make(const std::string& num, long long dps) {
    return float_from_string(num, true, dps, false, 0);
}
ExprPtr Float::make_prec(const std::string& num, long long precision) {
    return float_from_string(num, false, 0, true, precision);
}

ExprPtr Float::make(long long num) { return float_from_string(std::to_string(num), false, 0, false, 0); }
ExprPtr Float::make(long long num, long long dps) {
    return float_from_string(std::to_string(num), true, dps, false, 0);
}
ExprPtr Float::make_prec(long long num, long long precision) {
    return float_from_string(std::to_string(num), false, 0, true, precision);
}

ExprPtr Float::make_double(double num) { return float_from_double(num, false, 0, false, 0); }
ExprPtr Float::make_double(double num, long long dps) {
    return float_from_double(num, true, dps, false, 0);
}
ExprPtr Float::make_double_prec(double num, long long precision) {
    return float_from_double(num, false, 0, true, precision);
}

ExprPtr Float::make_from(const ExprPtr& num) {
    return float_from_expr(num, false, 0, false, 0);
}
ExprPtr Float::make_from(const ExprPtr& num, long long dps) {
    return float_from_expr(num, true, dps, false, 0);
}
ExprPtr Float::make_from_prec(const ExprPtr& num, long long precision) {
    return float_from_expr(num, false, 0, true, precision);
}

// ---- Float instance members ------------------------------------------------

Float::Float(std::shared_ptr<const detail::FloatData> data)
    : Number(), data_(std::move(data)) {}

long long Float::prec() const { return data_->prec; }

std::size_t Float::compute_hash() const {
    std::size_t seed = static_cast<std::size_t>(NodeKind_Float);
    seed = hash_combine(seed, static_cast<std::size_t>(data_->mpf.sign));
    seed = hash_combine(seed, std::hash<cpp_int>()(data_->mpf.man));
    seed = hash_combine(seed, static_cast<std::size_t>(data_->mpf.exp));
    seed = hash_combine(seed, static_cast<std::size_t>(data_->mpf.bc));
    seed = hash_combine(seed, static_cast<std::size_t>(data_->prec));
    return seed;
}

bool Float::equals(const Basic& other) const {
    if (kind() != other.kind()) return false;
    const Float& rhs = static_cast<const Float&>(other);
    return data_->mpf.sign == rhs.data_->mpf.sign && data_->mpf.man == rhs.data_->mpf.man &&
           data_->mpf.exp == rhs.data_->mpf.exp && data_->mpf.bc == rhs.data_->mpf.bc &&
           data_->prec == rhs.data_->prec;
}

}  // namespace symcpp