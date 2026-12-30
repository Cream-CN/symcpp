// SymC++ utilities/py_container.hpp
// Self-contained Python-style heterogeneous nested container.
//
// PyValue models the value kinds needed by the utilities port: None, bool,
// int64, double, string and nested list/tuple/set containers.  Copies share an
// internal sequence snapshot; list/set mutation uses copy-on-write so copies
// never observe each other's changes.  Public headers do not expose Boost.
#ifndef SYMCPP_UTILITIES_PY_CONTAINER_HPP
#define SYMCPP_UTILITIES_PY_CONTAINER_HPP

#include <cstddef>
#include <initializer_list>
#include <iosfwd>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "symcpp/utilities/exceptions.hpp"

namespace symcpp {
namespace utilities {

class PyValue {
public:
    enum Kind { NONE, BOOL, INT, FLOAT, STRING, LIST, TUPLE, SET };

    // Default value is Python None.
    PyValue();
    PyValue(std::nullptr_t);
    PyValue(bool value);

    template <typename T,
              typename std::enable_if<
                  std::is_integral<T>::value &&
                      !std::is_same<typename std::remove_cv<T>::type,
                                    bool>::value,
                  int>::type = 0>
    PyValue(T value)
        : kind_(INT),
          bool_value_(false),
          int_value_(static_cast<long long>(value)),
          float_value_(0.0),
          string_value_(),
          sequence_() {}

    template <typename T,
              typename std::enable_if<std::is_floating_point<T>::value,
                                      int>::type = 0>
    PyValue(T value)
        : kind_(FLOAT),
          bool_value_(false),
          int_value_(0),
          float_value_(static_cast<double>(value)),
          string_value_(),
          sequence_() {}

    PyValue(const char* value);
    PyValue(std::string value);

    static PyValue none();
    static PyValue boolean(bool value);
    static PyValue integer(long long value);
    static PyValue real(double value);
    static PyValue string(std::string value);

    static PyValue list();
    static PyValue list(std::vector<PyValue> items);
    static PyValue tuple();
    static PyValue tuple(std::vector<PyValue> items);
    static PyValue set();
    static PyValue set(std::vector<PyValue> items);

    Kind kind() const { return kind_; }
    bool is_none() const { return kind_ == NONE; }
    bool is_bool() const { return kind_ == BOOL; }
    bool is_int() const { return kind_ == INT; }
    bool is_float() const { return kind_ == FLOAT; }
    bool is_string() const { return kind_ == STRING; }
    bool is_list() const { return kind_ == LIST; }
    bool is_tuple() const { return kind_ == TUPLE; }
    bool is_set() const { return kind_ == SET; }
    bool is_container() const {
        return kind_ == LIST || kind_ == TUPLE || kind_ == SET;
    }
    bool is_sequence() const { return is_container(); }
    bool is_number() const {
        return kind_ == BOOL || kind_ == INT || kind_ == FLOAT;
    }

    // Checked scalar accessors.  A wrong kind throws UtilitiesError.
    bool as_bool() const;
    long long as_int() const;
    double as_float() const;
    const std::string& as_string() const;

    // Container access.  size()/empty()/at()/items() require a container.
    std::size_t size() const;
    bool empty() const;
    const std::vector<PyValue>& items() const;
    const PyValue& at(std::size_t index) const;
    const PyValue& operator[](std::size_t index) const;
    const PyValue& front() const;
    const PyValue& back() const;

    // Copy-on-write mutation: list append/extend/clear and set add/clear.
    void append(const PyValue& value);
    void extend(const PyValue& values);
    void add(const PyValue& value);
    void clear();

    // Python-style representations.  str() returns a bare string for STRING
    // values and repr() for everything else; repr() quotes strings.
    std::string str() const;
    std::string repr() const;

    // Structural, kind-sensitive comparison (no Python numeric promotion:
    // bool/int/float are distinct kinds).  NaN compares equal to NaN so
    // containers remain usable as deterministic keys in ordered algorithms.
    bool operator==(const PyValue& other) const;
    bool operator!=(const PyValue& other) const;
    bool operator<(const PyValue& other) const;
    bool operator<=(const PyValue& other) const;
    bool operator>(const PyValue& other) const;
    bool operator>=(const PyValue& other) const;

private:
    struct SequenceData;

    int compare_impl(const PyValue& other, int depth) const;
    std::string str_impl(int depth) const;
    std::string repr_impl(int depth) const;
    const std::vector<PyValue>& require_items() const;

    Kind kind_;
    bool bool_value_;
    long long int_value_;
    double float_value_;
    std::string string_value_;
    std::shared_ptr<const SequenceData> sequence_;
};

std::ostream& operator<<(std::ostream& os, const PyValue& value);

// Convenience alias for code that emphasizes the container role.
typedef PyValue PyContainer;

}  // namespace utilities
}  // namespace symcpp

#endif  // SYMCPP_UTILITIES_PY_CONTAINER_HPP
