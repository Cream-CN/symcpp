// SymC++ utilities/timeutils.hpp
// Port of sympy/utilities/timeutils.py (timed helper and its adaptive scale
// selection).  The measurement uses a monotone wall clock by default; the
// clock-injected overload exists for deterministic tests.
#ifndef SYMCPP_UTILITIES_TIMEUTILS_HPP
#define SYMCPP_UTILITIES_TIMEUTILS_HPP

#include <functional>
#include <string>

namespace symcpp {
namespace utilities {

struct TimedResult {
    long long number;       // number of calls per timing sample
    double time;            // best per-call time in seconds
    double scaled_time;     // time multiplied by the selected scale
    std::string unit;       // "s", "ms", "us" (UTF-8 mu) or "ns"
};

struct TimeScaleInfo {
    double scale;
    std::string unit;
};

// Unit/scale selection used by timed(): order is
// min(-floor(floor(log10(time)) / 3), 3), or 3 when time <= 0.
TimeScaleInfo time_scale_for(double time);

// Measure func with repeat=3 and an adaptive number of calls (1, 10, ...,
// capped at 9 growth rounds).  limit < 0 means no limit (Python None);
// otherwise growth stops once number >= limit.
TimedResult timed(const std::function<void()>& func, long long limit = -1);

// Same algorithm with an injected clock returning seconds.
TimedResult timed_with_clock(const std::function<void()>& func,
                             const std::function<double()>& clock,
                             long long limit = -1);

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_TIMEUTILS_HPP
