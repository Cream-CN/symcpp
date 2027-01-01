// SymC++ utilities/iterables.cpp
// Non-template helpers from sympy/utilities/iterables.py.
#include "symcpp/utilities/iterables.hpp"

#include <iostream>
#include <sstream>
#include <streambuf>

namespace symcpp {
namespace utilities {

std::string capture(const std::function<void()>& func) {
    std::ostringstream out;
    std::streambuf* old_buf = std::cout.rdbuf(out.rdbuf());
    try {
        func();
    } catch (...) {
        std::cout.rdbuf(old_buf);
        throw;
    }
    std::cout.rdbuf(old_buf);
    return out.str();
}

namespace {

const char* const kReshapeTemplateError =
    "template must contain nonnegative counts with a positive sum "
    "that divides the sequence length";

std::vector<PyValue> py_string_chars(const std::string& value) {
    std::vector<PyValue> out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        out.push_back(PyValue::string(std::string(1, value[i])));
    }
    return out;
}

std::vector<PyValue> py_iterable_values(const PyValue& value) {
    if (value.is_container()) return value.items();
    if (value.is_string()) return py_string_chars(value.as_string());
    throw UtilitiesError("object is not iterable");
}

PyValue flatten_py_loop(const std::vector<PyValue>& values, bool limited,
                        long long levels, int depth) {
    detail::check_rec_depth(depth);
    PyValue out = PyValue::list();
    for (std::size_t i = 0; i < values.size(); ++i) {
        const PyValue& el = values[i];
        if (el.is_container()) {
            PyValue part;
            if (limited && levels == 0) {
                part = el;
            } else {
                part = flatten_py_loop(el.items(), limited,
                                       limited ? levels - 1 : 0, depth + 1);
            }
            out.extend(part);
        } else {
            out.append(el);
        }
    }
    return out;
}

bool py_template_count(const PyValue& tmpl, long long& count) {
    if (tmpl.is_int()) {
        count = tmpl.as_int();
        return true;
    }
    if (tmpl.is_bool()) {
        // Python bool is a subclass of int; SymPy reshape templates treat
        // True as 1 and False as 0.
        count = tmpl.as_bool() ? 1 : 0;
        return true;
    }
    return false;
}

void reshape_py_validate(const PyValue& tmpl, long long& total, bool& invalid,
                         int depth) {
    detail::check_rec_depth(depth);
    if (tmpl.is_container()) {
        const std::vector<PyValue>& children = tmpl.items();
        for (std::size_t i = 0; i < children.size(); ++i) {
            reshape_py_validate(children[i], total, invalid, depth + 1);
        }
        return;
    }
    long long count = 0;
    if (!py_template_count(tmpl, count)) {
        invalid = true;
        return;
    }
    if (count < 0 ||
        count > std::numeric_limits<long long>::max() - total) {
        invalid = true;
        return;
    }
    total += count;
}

PyValue reshape_py_group(const PyValue& tmpl,
                         const std::vector<PyValue>& seq, std::size_t& pos,
                         int depth) {
    detail::check_rec_depth(depth);
    std::vector<PyValue> items;
    const std::vector<PyValue>& children = tmpl.items();
    for (std::size_t i = 0; i < children.size(); ++i) {
        const PyValue& item = children[i];
        long long count = 0;
        if (py_template_count(item, count)) {
            for (long long k = 0; k < count; ++k) {
                if (pos >= seq.size()) throw UtilitiesError(kReshapeTemplateError);
                items.push_back(seq[pos++]);
            }
        } else if (item.is_container()) {
            items.push_back(reshape_py_group(item, seq, pos, depth + 1));
        } else {
            throw UtilitiesError(kReshapeTemplateError);
        }
    }
    if (tmpl.is_list()) return PyValue::list(items);
    if (tmpl.is_tuple()) return PyValue::tuple(items);
    return PyValue::set(items);
}

PyValue py_from_reshape_template(const ReshapeTemplate& tmpl) {
    if (tmpl.kind == ReshapeTemplate::COUNT) {
        return PyValue::integer(tmpl.count);
    }
    std::vector<PyValue> children;
    children.reserve(tmpl.children.size());
    for (std::size_t i = 0; i < tmpl.children.size(); ++i) {
        children.push_back(py_from_reshape_template(tmpl.children[i]));
    }
    if (tmpl.kind == ReshapeTemplate::LIST) return PyValue::list(children);
    if (tmpl.kind == ReshapeTemplate::TUPLE) return PyValue::tuple(children);
    return PyValue::set(children);
}

}  // namespace

PyValue flatten(const PyValue& iterable) {
    if (iterable.is_container()) {
        return flatten_py_loop(iterable.items(), false, 0, 0);
    }
    if (iterable.is_string()) {
        const std::vector<PyValue> chars =
            py_string_chars(iterable.as_string());
        return flatten_py_loop(chars, false, 0, 0);
    }
    throw UtilitiesError("object is not iterable");
}

PyValue flatten(const PyValue& iterable, long long levels) {
    if (levels < 0) {
        throw UtilitiesError("expected non-negative number of levels, got " +
                             std::to_string(levels));
    }
    if (levels == 0) return iterable;
    if (iterable.is_container()) {
        return flatten_py_loop(iterable.items(), true, levels - 1, 0);
    }
    if (iterable.is_string()) {
        const std::vector<PyValue> chars =
            py_string_chars(iterable.as_string());
        return flatten_py_loop(chars, true, levels - 1, 0);
    }
    throw UtilitiesError("object is not iterable");
}

PyValue unflatten(const PyValue& iterable, int n) {
    if (!iterable.is_container() && !iterable.is_string()) {
        throw UtilitiesError("object is not iterable");
    }
    const std::vector<PyValue> values = py_iterable_values(iterable);
    if (n < 1 || values.size() % static_cast<std::size_t>(n) != 0) {
        throw UtilitiesError("iter length is not a multiple of " +
                             std::to_string(n));
    }
    const std::size_t width = static_cast<std::size_t>(n);
    std::vector<PyValue> out;
    for (std::size_t i = 0; i < values.size(); i += width) {
        std::vector<PyValue> group(values.begin() +
                                       static_cast<std::ptrdiff_t>(i),
                                   values.begin() +
                                       static_cast<std::ptrdiff_t>(i + width));
        out.push_back(PyValue::tuple(group));
    }
    return PyValue::list(out);
}

PyValue reshape(const PyValue& seq, const PyValue& how) {
    if (!seq.is_container() && !seq.is_string()) {
        throw UtilitiesError("sequence must be a container or string");
    }
    if (!how.is_container()) throw UtilitiesError(kReshapeTemplateError);
    long long total = 0;
    bool invalid = false;
    reshape_py_validate(how, total, invalid, 0);
    const std::vector<PyValue> values = py_iterable_values(seq);
    if (invalid || total <= 0 ||
        values.size() % static_cast<std::size_t>(total) != 0) {
        throw UtilitiesError(kReshapeTemplateError);
    }
    const std::size_t groups =
        values.size() / static_cast<std::size_t>(total);
    std::vector<PyValue> out;
    out.reserve(groups);
    std::size_t pos = 0;
    for (std::size_t g = 0; g < groups; ++g) {
        out.push_back(reshape_py_group(how, values, pos, 0));
    }
    if (seq.is_string()) {
        // Python's type(seq)(rv) calls str(list) when seq is a string.
        return PyValue::string(PyValue::list(out).str());
    }
    if (seq.is_list()) return PyValue::list(out);
    if (seq.is_tuple()) return PyValue::tuple(out);
    return PyValue::set(out);
}

PyValue reshape(const PyValue& seq, const ReshapeTemplate& how) {
    return reshape(seq, py_from_reshape_template(how));
}

bool is_palindromic(const PyValue& seq, long long i, long long j) {
    if (!seq.is_container() && !seq.is_string()) {
        throw UtilitiesError("object is not a sequence");
    }
    const std::vector<PyValue> values = py_iterable_values(seq);
    const long long len = static_cast<long long>(values.size());
    long long start = i;
    long long stop = j;
    if (start < 0) start += len;
    if (stop < 0) stop += len;
    if (start < 0) start = 0;
    if (start > len) start = len;
    if (stop < 0) stop = 0;
    if (stop > len) stop = len;
    if (stop < start) return true;
    const long long m = (stop - start) / 2;
    for (long long k = 0; k < m; ++k) {
        if (!(values[static_cast<std::size_t>(start + k)] ==
              values[static_cast<std::size_t>(stop - 1 - k)])) {
            return false;
        }
    }
    return true;
}

}  // namespace utilities
}  // namespace symcpp
