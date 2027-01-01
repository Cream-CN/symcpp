// SymC++ utilities/py_container.cpp
// Implementation of the Python-style heterogeneous nested container.
#include "symcpp/utilities/py_container.hpp"

#include <cmath>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace symcpp {
namespace utilities {

namespace {
const int kMaxContainerDepth = 512;

void check_container_depth(int depth) {
    if (depth > kMaxContainerDepth) {
        throw UtilitiesError("maximum recursion depth exceeded");
    }
}

std::string repr_string(const std::string& value) {
    // Mirror Python's quote choice: prefer single quotes unless the value
    // contains a single quote and no double quote.
    bool has_single = false;
    bool has_double = false;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\'') has_single = true;
        if (value[i] == '"') has_double = true;
    }
    const char quote = (has_single && !has_double) ? '"' : '\'';
    std::string out;
    out.reserve(value.size() + 2);
    out.push_back(quote);
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        if (c == '\\') {
            out += "\\\\";
        } else if (c == quote) {
            out.push_back('\\');
            out.push_back(quote);
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c == '\t') {
            out += "\\t";
        } else {
            out.push_back(c);
        }
    }
    out.push_back(quote);
    return out;
}

std::string repr_double(double value) {
    if (std::isnan(value)) return "nan";
    if (std::isinf(value)) return value < 0.0 ? "-inf" : "inf";
    std::ostringstream oss;
    oss << std::setprecision(17) << value;
    std::string text = oss.str();
    if (text.find('.') == std::string::npos &&
        text.find('e') == std::string::npos &&
        text.find('E') == std::string::npos) {
        text += ".0";
    }
    return text;
}

}  // namespace

struct PyValue::SequenceData {
    std::vector<PyValue> items;

    SequenceData() : items() {}
    explicit SequenceData(std::vector<PyValue> values)
        : items(std::move(values)) {}
    ~SequenceData();
};

PyValue::SequenceData::~SequenceData() {
    // Iterative teardown: default shared_ptr destruction recurses once per
    // nesting level (~vector<PyValue> -> ~PyValue -> ~shared_ptr -> _M_dispose),
    // overflowing the call stack for deeply nested containers even though
    // repr/compare depth guards never run during scope-exit destruction.
    std::vector<std::shared_ptr<SequenceData> > pending;
    for (std::size_t i = 0; i < items.size(); ++i) {
        std::shared_ptr<const SequenceData>& ref = items[i].sequence_;
        if (ref.use_count() == 1) {
            pending.push_back(std::const_pointer_cast<SequenceData>(ref));
        }
        ref.reset();
    }
    items.clear();

    while (!pending.empty()) {
        std::shared_ptr<SequenceData> node = std::move(pending.back());
        pending.pop_back();
        SequenceData* raw = node.get();
        for (std::size_t i = 0; i < raw->items.size(); ++i) {
            std::shared_ptr<const SequenceData>& child = raw->items[i].sequence_;
            if (child.use_count() == 1) {
                pending.push_back(std::const_pointer_cast<SequenceData>(child));
            }
            child.reset();
        }
        raw->items.clear();
        // `node` now owns a SequenceData with no remaining child buffers, so
        // its own ~SequenceData() on scope exit does no recursive teardown.
    }
}

PyValue::PyValue()
    : kind_(NONE),
      bool_value_(false),
      int_value_(0),
      float_value_(0.0),
      string_value_(),
      sequence_() {}

PyValue::PyValue(std::nullptr_t)
    : kind_(NONE),
      bool_value_(false),
      int_value_(0),
      float_value_(0.0),
      string_value_(),
      sequence_() {}

PyValue::PyValue(bool value)
    : kind_(BOOL),
      bool_value_(value),
      int_value_(0),
      float_value_(0.0),
      string_value_(),
      sequence_() {}

PyValue::PyValue(const char* value)
    : kind_(STRING),
      bool_value_(false),
      int_value_(0),
      float_value_(0.0),
      string_value_(value ? std::string(value) : std::string()),
      sequence_() {}

PyValue::PyValue(std::string value)
    : kind_(STRING),
      bool_value_(false),
      int_value_(0),
      float_value_(0.0),
      string_value_(std::move(value)),
      sequence_() {}

PyValue PyValue::none() { return PyValue(); }

PyValue PyValue::boolean(bool value) { return PyValue(value); }

PyValue PyValue::integer(long long value) {
    PyValue out;
    out.kind_ = INT;
    out.int_value_ = value;
    return out;
}

PyValue PyValue::real(double value) {
    PyValue out;
    out.kind_ = FLOAT;
    out.float_value_ = value;
    return out;
}

PyValue PyValue::string(std::string value) {
    return PyValue(std::move(value));
}

PyValue PyValue::list() {
    PyValue out;
    out.kind_ = LIST;
    out.sequence_ = std::make_shared<SequenceData>();
    return out;
}

PyValue PyValue::list(std::vector<PyValue> items) {
    PyValue out;
    out.kind_ = LIST;
    out.sequence_ = std::make_shared<SequenceData>(std::move(items));
    return out;
}

PyValue PyValue::tuple() {
    PyValue out;
    out.kind_ = TUPLE;
    out.sequence_ = std::make_shared<SequenceData>();
    return out;
}

PyValue PyValue::tuple(std::vector<PyValue> items) {
    PyValue out;
    out.kind_ = TUPLE;
    out.sequence_ = std::make_shared<SequenceData>(std::move(items));
    return out;
}

PyValue PyValue::set() {
    PyValue out;
    out.kind_ = SET;
    out.sequence_ = std::make_shared<SequenceData>();
    return out;
}

PyValue PyValue::set(std::vector<PyValue> items) {
    std::vector<PyValue> unique;
    unique.reserve(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        bool seen = false;
        for (std::size_t j = 0; j < unique.size(); ++j) {
            if (unique[j] == items[i]) {
                seen = true;
                break;
            }
        }
        if (!seen) unique.push_back(items[i]);
    }
    PyValue out;
    out.kind_ = SET;
    out.sequence_ = std::make_shared<SequenceData>(std::move(unique));
    return out;
}

bool PyValue::as_bool() const {
    if (kind_ != BOOL) throw UtilitiesError("PyValue is not a bool");
    return bool_value_;
}

long long PyValue::as_int() const {
    if (kind_ != INT) throw UtilitiesError("PyValue is not an int");
    return int_value_;
}

double PyValue::as_float() const {
    if (kind_ != FLOAT) throw UtilitiesError("PyValue is not a float");
    return float_value_;
}

const std::string& PyValue::as_string() const {
    if (kind_ != STRING) throw UtilitiesError("PyValue is not a string");
    return string_value_;
}

const std::vector<PyValue>& PyValue::require_items() const {
    if (!is_container()) throw UtilitiesError("PyValue is not a container");
    if (!sequence_) throw UtilitiesError("invalid PyValue container state");
    return sequence_->items;
}

std::size_t PyValue::size() const { return require_items().size(); }

bool PyValue::empty() const { return require_items().empty(); }

const std::vector<PyValue>& PyValue::items() const { return require_items(); }

const PyValue& PyValue::at(std::size_t index) const {
    const std::vector<PyValue>& values = require_items();
    if (index >= values.size()) {
        throw UtilitiesError("PyValue index out of range");
    }
    return values[index];
}

const PyValue& PyValue::operator[](std::size_t index) const {
    return at(index);
}

const PyValue& PyValue::front() const {
    const std::vector<PyValue>& values = require_items();
    if (values.empty()) throw UtilitiesError("PyValue is empty");
    return values.front();
}

const PyValue& PyValue::back() const {
    const std::vector<PyValue>& values = require_items();
    if (values.empty()) throw UtilitiesError("PyValue is empty");
    return values.back();
}

void PyValue::append(const PyValue& value) {
    if (kind_ != LIST) throw UtilitiesError("append requires a list");
    std::vector<PyValue> values = require_items();
    values.push_back(value);
    sequence_ = std::make_shared<SequenceData>(std::move(values));
}

void PyValue::extend(const PyValue& values) {
    if (kind_ != LIST) throw UtilitiesError("extend requires a list");
    if (!values.is_container()) {
        throw UtilitiesError("extend expects a container");
    }
    std::vector<PyValue> next = require_items();
    const std::vector<PyValue>& src = values.require_items();
    next.insert(next.end(), src.begin(), src.end());
    sequence_ = std::make_shared<SequenceData>(std::move(next));
}

void PyValue::add(const PyValue& value) {
    if (kind_ != SET) throw UtilitiesError("add requires a set");
    std::vector<PyValue> values = require_items();
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i] == value) return;
    }
    values.push_back(value);
    sequence_ = std::make_shared<SequenceData>(std::move(values));
}

void PyValue::clear() {
    if (kind_ != LIST && kind_ != SET) {
        throw UtilitiesError("clear requires a list or set");
    }
    sequence_ = std::make_shared<SequenceData>();
}

int PyValue::compare_impl(const PyValue& other, int depth) const {
    check_container_depth(depth);
    if (kind_ != other.kind_) return kind_ < other.kind_ ? -1 : 1;
    switch (kind_) {
        case NONE:
            return 0;
        case BOOL:
            if (bool_value_ == other.bool_value_) return 0;
            return bool_value_ ? 1 : -1;
        case INT:
            if (int_value_ == other.int_value_) return 0;
            return int_value_ < other.int_value_ ? -1 : 1;
        case FLOAT: {
            const bool a_nan = std::isnan(float_value_);
            const bool b_nan = std::isnan(other.float_value_);
            if (a_nan || b_nan) return a_nan == b_nan ? 0 : (a_nan ? 1 : -1);
            if (float_value_ == other.float_value_) return 0;
            return float_value_ < other.float_value_ ? -1 : 1;
        }
        case STRING:
            if (string_value_ == other.string_value_) return 0;
            return string_value_ < other.string_value_ ? -1 : 1;
        case LIST:
        case TUPLE:
        case SET: {
            const std::vector<PyValue>& a = require_items();
            const std::vector<PyValue>& b = other.require_items();
            const std::size_t common = a.size() < b.size() ? a.size() : b.size();
            for (std::size_t i = 0; i < common; ++i) {
                const int cmp = a[i].compare_impl(b[i], depth + 1);
                if (cmp != 0) return cmp;
            }
            if (a.size() == b.size()) return 0;
            return a.size() < b.size() ? -1 : 1;
        }
    }
    return 0;
}

std::string PyValue::repr_impl(int depth) const {
    check_container_depth(depth);
    switch (kind_) {
        case NONE: return "None";
        case BOOL: return bool_value_ ? "True" : "False";
        case INT: return std::to_string(int_value_);
        case FLOAT: return repr_double(float_value_);
        case STRING: return repr_string(string_value_);
        case LIST:
        case TUPLE:
        case SET: {
            const std::vector<PyValue>& values = require_items();
            std::string out;
            if (kind_ == SET && values.empty()) return "set()";
            out += kind_ == LIST ? "[" : (kind_ == TUPLE ? "(" : "{");
            for (std::size_t i = 0; i < values.size(); ++i) {
                if (i) out += ", ";
                out += values[i].repr_impl(depth + 1);
            }
            if (kind_ == TUPLE && values.size() == 1) out += ",";
            out += kind_ == LIST ? "]" : (kind_ == TUPLE ? ")" : "}");
            return out;
        }
    }
    return std::string();
}

std::string PyValue::str_impl(int depth) const {
    check_container_depth(depth);
    if (kind_ == STRING) return string_value_;
    return repr_impl(depth);
}

std::string PyValue::str() const { return str_impl(0); }

std::string PyValue::repr() const { return repr_impl(0); }

bool PyValue::operator==(const PyValue& other) const {
    return compare_impl(other, 0) == 0;
}

bool PyValue::operator!=(const PyValue& other) const {
    return !(*this == other);
}

bool PyValue::operator<(const PyValue& other) const {
    return compare_impl(other, 0) < 0;
}

bool PyValue::operator<=(const PyValue& other) const {
    return compare_impl(other, 0) <= 0;
}

bool PyValue::operator>(const PyValue& other) const {
    return compare_impl(other, 0) > 0;
}

bool PyValue::operator>=(const PyValue& other) const {
    return compare_impl(other, 0) >= 0;
}

std::ostream& operator<<(std::ostream& os, const PyValue& value) {
    os << value.str();
    return os;
}

}  // namespace utilities
}  // namespace symcpp
