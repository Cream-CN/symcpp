// Source-private arbitrary-precision binary floating point, a direct port of
// mpmath's libmp (libmpf.py / libelefun.py / libmpc.py) subset needed by
// sympy.core.evalf and numbers.Float.
//
// The raw value mirrors mpmath's 4-tuple (sign, man, exp, bc):
//   value = (-1)^sign * man * 2^exp,  man odd,  bc = bit_length(man)
// with the same special tuples for zero / inf / -inf / nan.  Boost is kept
// behind src/ (never included from include/symcpp/).
#ifndef SYMCPP_SRC_CORE_MPF_INTERNAL_HPP
#define SYMCPP_SRC_CORE_MPF_INTERNAL_HPP

#include <stdexcept>
#include <string>
#include <utility>

#include <boost/multiprecision/cpp_int.hpp>

#include "core/rat_internal.hpp"

namespace symcpp {
namespace detail {

// Working binary-precision budget for transcendental mpf routines (2,000,000
// bits ~ 602,059 decimal digits; well above evalf's 100,000 dps ceiling).
constexpr long long kMaxMpfWorkPrec = 2000000;
void check_mpf_work_prec(long long prec);

// mpmath.libmp.libmpf.ComplexResult
class ComplexResult : public std::runtime_error {
public:
    explicit ComplexResult(const std::string& what) : std::runtime_error(what) {}
};

// mpmath's ZeroDivisionError (a Python ArithmeticError subclass).
class ZeroDivisionError : public std::runtime_error {
public:
    explicit ZeroDivisionError(const std::string& what) : std::runtime_error(what) {}
};

// mpmath rounding modes (round_nearest / round_floor / round_ceiling /
// round_up / round_down).
enum Round {
    RoundNearest = 0,
    RoundFloor = 1,
    RoundCeiling = 2,
    RoundUp = 3,
    RoundDown = 4
};

const Round kRoundFast = RoundDown;

// Raw mpf: the C++ form of mpmath's (sign, man, exp, bc) tuple.
struct Mpf {
    int sign;
    cpp_int man;
    long long exp;
    long long bc;
};

// The named constants of libmpf.py.
Mpf fzero();
Mpf fone();
Mpf fnone();
Mpf ftwo();
Mpf fhalf();
Mpf ften();
Mpf fnan();
Mpf finf();
Mpf fninf();

// Predicates on raw tuples.
bool mpf_is_zero(const Mpf& x);    // x == fzero
bool mpf_is_nan(const Mpf& x);     // x == fnan
bool mpf_is_inf(const Mpf& x);     // x == finf or x == fninf
bool mpf_is_special(const Mpf& x); // zero mantissa with nonzero exponent tag
bool mpf_eq(const Mpf& s, const Mpf& t);

// Integer helpers (byte-exact ports of libintmath helpers).
long long bitlen(const cpp_int& x);  // bit length of x >= 0
cpp_int shl(const cpp_int& x, long long n);  // x << n, n may be negative
cpp_int shr(const cpp_int& x, long long n);  // floor(x / 2^n), n may be negative
cpp_int floor_div(const cpp_int& a, const cpp_int& b);  // b > 0
cpp_int floor_mod(const cpp_int& a, const cpp_int& b);  // b > 0
cpp_int isqrt_int(const cpp_int& x);                   // floor(sqrt(x))

// libmpf numeric helpers.
long long prec_to_dps(long long n);
long long dps_to_prec(long long n);
long long repr_dps(long long n);
Round reciprocal_rnd(Round r);
Round negative_rnd(Round r);

Mpf normalize(int sign, const cpp_int& man, long long exp, long long bc, long long prec, Round rnd);
Mpf from_man_exp(const cpp_int& man_signed, long long exp, long long prec = 0,
                 Round rnd = kRoundFast);
Mpf from_int(const cpp_int& n, long long prec = 0, Round rnd = kRoundFast);
Mpf from_rational(const cpp_int& p, const cpp_int& q, long long prec,
                  Round rnd = kRoundFast);
Mpf from_double(double x, long long prec = 53, Round rnd = kRoundFast);
Mpf from_str(const std::string& text, long long prec, Round rnd);
// sympy.core.numbers.mpf_norm: normalize, leaving the special tuples alone.
Mpf mpf_norm(const Mpf& x, long long prec);
cpp_int to_int(const Mpf& s, Round rnd = kRoundFast);
cpp_int to_fixed(const Mpf& s, long long prec);

// Checked binary-exponent arithmetic shared by mpf.cpp and mpfc.cpp; throws
// BaseCoreError("mpf: exponent overflow") on out-of-range results.  margin
// keeps headroom for downstream normalize_impl adjustments.
long long checked_add_exp(long long a, long long b);
long long checked_sub_exp(long long a, long long b);
long long checked_mul_exp(long long a, long long b);
long long checked_mul_exp_cpp(long long a, const cpp_int& b);
long long checked_cpp_to_ll(const cpp_int& v, long long margin = 1000000);

int mpf_sign(const Mpf& s);
Mpf mpf_pos(const Mpf& s, long long prec = 0, Round rnd = kRoundFast);
Mpf mpf_neg(const Mpf& s, long long prec = 0, Round rnd = kRoundFast);
Mpf mpf_abs(const Mpf& s, long long prec = 0, Round rnd = kRoundFast);
Mpf mpf_shift(const Mpf& s, long long n);
Mpf mpf_add(const Mpf& s, const Mpf& t, long long prec = 0, Round rnd = kRoundFast);
Mpf mpf_sub(const Mpf& s, const Mpf& t, long long prec = 0, Round rnd = kRoundFast);
Mpf mpf_mul(const Mpf& s, const Mpf& t, long long prec = 0, Round rnd = kRoundFast);
Mpf mpf_mul_int(const Mpf& s, const cpp_int& n, long long prec, Round rnd = kRoundFast);
Mpf mpf_div(const Mpf& s, const Mpf& t, long long prec, Round rnd = kRoundFast);
Mpf mpf_rdiv_int(const cpp_int& n, const Mpf& t, long long prec,
                 Round rnd = kRoundFast);
Mpf mpf_pow_int(const Mpf& s, const cpp_int& n, long long prec,
                Round rnd = kRoundFast);
Mpf mpf_perturb(const Mpf& x, int eps_sign, long long prec, Round rnd);
Mpf mpf_sqrt(const Mpf& s, long long prec, Round rnd = kRoundFast);
Mpf mpf_hypot(const Mpf& x, const Mpf& y, long long prec, Round rnd = kRoundFast);
int mpf_cmp(const Mpf& s, const Mpf& t);
bool mpf_lt(const Mpf& s, const Mpf& t);
bool mpf_le(const Mpf& s, const Mpf& t);
bool mpf_gt(const Mpf& s, const Mpf& t);
bool mpf_ge(const Mpf& s, const Mpf& t);

// Radix conversion (base 10 only).
std::string to_str(const Mpf& s, long long dps, bool strip_zeros = true);
// Same conversion with mpmath's optional min_fixed / max_fixed bounds
// (used by LatexPrinter's "min"/"max" settings).
std::string to_str(const Mpf& s, long long dps, bool strip_zeros,
                   bool has_min_fixed, double min_fixed,
                   bool has_max_fixed, double max_fixed);

// ---- libelefun.py -----------------------------------------------------------

// Fixed-point helpers rounding toward floor (Python >> semantics).
cpp_int rshift(const cpp_int& x, long long n);
cpp_int lshift(const cpp_int& x, long long n);

// Elementary constants (fixed point / mpf).
cpp_int ln2_fixed(long long prec);
cpp_int ln10_fixed(long long prec);
cpp_int pi_fixed(long long prec);
cpp_int e_fixed(long long prec);
Mpf mpf_ln2(long long prec, Round rnd = kRoundFast);
Mpf mpf_ln10(long long prec, Round rnd = kRoundFast);
Mpf mpf_pi(long long prec, Round rnd = kRoundFast);
Mpf mpf_e(long long prec, Round rnd = kRoundFast);

Mpf mpf_ln(const Mpf& x, long long prec, Round rnd = kRoundFast);
Mpf mpf_log_hypot(const Mpf& a, const Mpf& b, long long prec, Round rnd);
Mpf mpf_exp(const Mpf& x, long long prec, Round rnd = kRoundFast);
Mpf mpf_pow(const Mpf& s, const Mpf& t, long long prec, Round rnd = kRoundFast);
Mpf mpf_atan(const Mpf& x, long long prec, Round rnd = kRoundFast);
Mpf mpf_atan2(const Mpf& y, const Mpf& x, long long prec, Round rnd = kRoundFast);
// which: 0 -> (cos, sin), 1 -> cos, 2 -> sin, 3 -> tan
std::pair<Mpf, Mpf> mpf_cos_sin(const Mpf& x, long long prec, Round rnd = kRoundFast,
                                int which = 0);
Mpf mpf_cos(const Mpf& x, long long prec, Round rnd = kRoundFast);
Mpf mpf_sin(const Mpf& x, long long prec, Round rnd = kRoundFast);
Mpf mpf_tan(const Mpf& x, long long prec, Round rnd = kRoundFast);

// ---- libmpc.py --------------------------------------------------------------

struct Mpc {
    Mpf re;
    Mpf im;
};

Mpc mpc_make(const Mpf& re, const Mpf& im);
bool mpc_is_inf(const Mpc& z);
Mpc mpc_add(const Mpc& z, const Mpc& w, long long prec, Round rnd = kRoundFast);
Mpc mpc_sub(const Mpc& z, const Mpc& w, long long prec = 0, Round rnd = kRoundFast);
Mpc mpc_pos(const Mpc& z, long long prec, Round rnd = kRoundFast);
Mpc mpc_neg(const Mpc& z, long long prec = 0, Round rnd = kRoundFast);
Mpf mpc_abs(const Mpc& z, long long prec, Round rnd = kRoundFast);
Mpf mpc_arg(const Mpc& z, long long prec, Round rnd = kRoundFast);
Mpc mpc_mul(const Mpc& z, const Mpc& w, long long prec, Round rnd = kRoundFast);
Mpc mpc_square(const Mpc& z, long long prec, Round rnd = kRoundFast);
Mpc mpc_mul_mpf(const Mpc& z, const Mpf& p, long long prec, Round rnd = kRoundFast);
Mpc mpc_mul_int(const Mpc& z, const cpp_int& n, long long prec,
                Round rnd = kRoundFast);
Mpc mpc_div(const Mpc& z, const Mpc& w, long long prec, Round rnd = kRoundFast);
Mpc mpc_reciprocal(const Mpc& z, long long prec, Round rnd = kRoundFast);
std::pair<cpp_int, cpp_int> complex_int_pow(const cpp_int& a, const cpp_int& b,
                                            const cpp_int& n);
Mpc mpc_pow(const Mpc& z, const Mpc& w, long long prec, Round rnd = kRoundFast);
Mpc mpc_pow_mpf(const Mpc& z, const Mpf& p, long long prec, Round rnd = kRoundFast);
Mpc mpc_pow_int(const Mpc& z, const cpp_int& n, long long prec,
                Round rnd = kRoundFast);
Mpc mpc_sqrt(const Mpc& z, long long prec, Round rnd = kRoundFast);
Mpc mpc_exp(const Mpc& z, long long prec, Round rnd = kRoundFast);
Mpc mpc_ln(const Mpc& z, long long prec, Round rnd = kRoundFast);

}  // namespace detail
}  // namespace symcpp

#endif  // SYMCPP_SRC_CORE_MPF_INTERNAL_HPP