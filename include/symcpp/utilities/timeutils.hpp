// SymC++ utilities/timeutils.hpp
// Port of sympy/utilities/timeutils.py (timed helper and its adaptive scale
// selection).  The measurement uses a monotone wall clock by default; the
// clock-injected overload exists for deterministic tests.
#ifndef SYMCPP_UTILITIES_TIMEUTILS_HPP
#define SYMCPP_UTILITIES_TIMEUTILS_HPP

#include <cstddef>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>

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

// ---------------------------------------------------------------------------
// inline timing (timeutils.py::timethis)
// ---------------------------------------------------------------------------

namespace detail {

// True when name appears in the comma-separated SYMPY_TIMINGS environment
// variable (whitespace around each item is ignored, as in upstream).
bool timing_enabled(const std::string& name);

// RAII measurement frame.  Nested calls form a tree that is printed to
// std::cout when the outermost enabled call finishes, using upstream's
// `- 0.00 name` / indented child format (argument tuples are not present in
// the callable API).  The stack is thread-local, unlike upstream's global.
class TimingScope {
public:
    explicit TimingScope(const std::string& name);
    ~TimingScope();
    void finish();

private:
    TimingScope(const TimingScope&) = delete;
    TimingScope& operator=(const TimingScope&) = delete;
    std::size_t node_index_;
    bool finished_;
};

}  // namespace detail

// C++ analogue of @timethis(name): invoke func directly when timing for name
// is disabled; otherwise measure it, nest it under an active outer timed call,
// and print the timing tree when the outermost enabled call returns.  The
// environment is consulted per call (upstream snapshots it at import time),
// which makes enabling dynamic and testable.
template <typename F>
typename std::enable_if<
    !std::is_void<decltype(std::declval<F>()())>::value,
    decltype(std::declval<F>()())>::type
timethis(const std::string& name, F&& func) {
    if (!detail::timing_enabled(name)) return func();
    typedef decltype(func()) Result;
    detail::TimingScope scope(name);
    Result result = func();
    scope.finish();
    return result;
}

template <typename F>
typename std::enable_if<
    std::is_void<decltype(std::declval<F>()())>::value>::type
timethis(const std::string& name, F&& func) {
    if (!detail::timing_enabled(name)) {
        func();
        return;
    }
    detail::TimingScope scope(name);
    func();
    scope.finish();
}

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_TIMEUTILS_HPP
