// Golden test runner for the polys.domains slice (ZZ, QQ, PythonRational).
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "symcpp/core/numbers.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/polys/domains.hpp"

namespace {

using symcpp::ExprPtr;
using symcpp::polys::PythonRational;
using symcpp::polys::QQ;
using symcpp::polys::ZZ;

std::string bstr(bool value) { return value ? "True" : "False"; }

long long parse_ll(const std::string& text) {
    std::size_t used = 0;
    long long value = std::stoll(text, &used, 10);
    if (used != text.size()) {
        throw std::runtime_error("invalid integer: " + text);
    }
    return value;
}

std::vector<std::string> split_ws(const std::string& text) {
    std::istringstream in(text);
    std::vector<std::string> parts;
    std::string part;
    while (in >> part) {
        parts.push_back(part);
    }
    return parts;
}

PythonRational parse_qq(const std::string& text) {
    std::size_t pos = text.find(':');
    if (pos == std::string::npos) {
        return PythonRational(parse_ll(text), 1);
    }
    return PythonRational(parse_ll(text.substr(0, pos)),
                          parse_ll(text.substr(pos + 1)));
}

std::string fmt_qq(const PythonRational& value) { return value.str(); }

ExprPtr parse_expr_token(const std::string& text) {
    std::size_t pos = text.find(':');
    if (pos == std::string::npos) {
        throw std::runtime_error("invalid expr token: " + text);
    }
    std::string tag = text.substr(0, pos);
    std::string rest = text.substr(pos + 1);
    if (tag == "int") {
        return symcpp::Integer::make(parse_ll(rest));
    }
    if (tag == "rat") {
        std::size_t colon = rest.find(':');
        if (colon == std::string::npos) {
            throw std::runtime_error("invalid rational token: " + text);
        }
        return symcpp::Rational::make(parse_ll(rest.substr(0, colon)),
                                      parse_ll(rest.substr(colon + 1)));
    }
    if (tag == "float") {
        return symcpp::Float::make(rest);
    }
    throw std::runtime_error("unknown expr token: " + text);
}

const symcpp::polys::Domain* lookup_domain(const std::string& name) {
    if (name == "ZZ") return &ZZ;
    if (name == "QQ") return &QQ;
    throw std::runtime_error("unknown domain: " + name);
}

std::string domain_flags(const symcpp::polys::Domain& d) {
    const bool flags[] = {
        d.is_Ring(), d.is_Field(), d.is_PID(),
        d.is_IntegerRing(), d.is_ZZ(), d.is_RationalField(), d.is_QQ(),
        d.is_Numerical(), d.is_Simple(), d.is_ConjugateDomain(),
        d.is_Exact(), d.is_Composite(),
        d.has_assoc_Ring(), d.has_assoc_Field(), d.has_CharacteristicZero()
    };
    std::string out;
    for (std::size_t i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i) {
        if (i != 0) out += ",";
        out += flags[i] ? "1" : "0";
    }
    out += "," + std::to_string(d.characteristic());
    return out;
}

std::string eval(const std::string& op, const std::string& inp) {
    if (op == "domain_meta") {
        const symcpp::polys::Domain* d = lookup_domain(inp);
        return d->str() + "|" + d->str() + "|" + d->alias() + "|" +
               d->class_name();
    }
    if (op == "domain_flags") {
        return domain_flags(*lookup_domain(inp));
    }
    if (op == "domain_ring_field") {
        const symcpp::polys::Domain* d = lookup_domain(inp);
        return d->get_ring()->str() + "|" + d->get_field()->str();
    }
    if (op == "domain_unify") {
        std::vector<std::string> p = split_ws(inp);
        if (p.size() != 2) throw std::runtime_error("bad unify args");
        return lookup_domain(p[0])->unify(*lookup_domain(p[1]))->str();
    }

    if (op == "zz_call" || op == "zz_to_sympy" || op == "zz_sqrt" ||
        op == "zz_factorial" || op == "zz_abs" || op == "zz_neg" ||
        op == "zz_pos" || op == "zz_canonical_unit" || op == "zz_conjugate" ||
        op == "zz_is_zero" || op == "zz_is_one" || op == "zz_is_positive" ||
        op == "zz_is_negative" || op == "zz_is_nonpositive" ||
        op == "zz_is_nonnegative" || op == "zz_is_unit" ||
        op == "zz_revert" || op == "zz_is_square" || op == "zz_exsqrt" ||
        op == "zz_from_sympy" || op == "zz_convert_from_zz") {
        if (op == "zz_from_sympy") {
            return std::to_string(ZZ.from_sympy(parse_expr_token(inp)));
        }
        if (op == "zz_convert_from_zz") {
            return std::to_string(ZZ.convert_from(parse_ll(inp), ZZ));
        }
        long long a = parse_ll(inp);
        if (op == "zz_call") return ZZ.element_str(a);
        if (op == "zz_to_sympy") return symcpp::printing::sstr(ZZ.to_sympy(a));
        if (op == "zz_sqrt") return std::to_string(ZZ.sqrt(a));
        if (op == "zz_factorial") return std::to_string(ZZ.factorial(a));
        if (op == "zz_abs") return std::to_string(ZZ.abs(a));
        if (op == "zz_neg") return std::to_string(ZZ.neg(a));
        if (op == "zz_pos") return std::to_string(ZZ.pos(a));
        if (op == "zz_canonical_unit") {
            return std::to_string(ZZ.canonical_unit(a));
        }
        if (op == "zz_conjugate") return std::to_string(ZZ.conjugate(a));
        if (op == "zz_is_zero") return bstr(ZZ.is_zero(a));
        if (op == "zz_is_one") return bstr(ZZ.is_one(a));
        if (op == "zz_is_positive") return bstr(ZZ.is_positive(a));
        if (op == "zz_is_negative") return bstr(ZZ.is_negative(a));
        if (op == "zz_is_nonpositive") return bstr(ZZ.is_nonpositive(a));
        if (op == "zz_is_nonnegative") return bstr(ZZ.is_nonnegative(a));
        if (op == "zz_is_unit") return bstr(ZZ.is_unit(a));
        if (op == "zz_revert") return std::to_string(ZZ.revert(a));
        if (op == "zz_is_square") return bstr(ZZ.is_square(a));
        if (op == "zz_exsqrt") {
            long long root = 0;
            return ZZ.exsqrt(a, root) ? std::to_string(root) : "None";
        }
    }

    if (op == "qq_call" || op == "qq_to_sympy" || op == "qq_from_sympy" ||
        op == "qq_neg" || op == "qq_abs" || op == "qq_pos" ||
        op == "qq_canonical_unit" || op == "qq_conjugate" ||
        op == "qq_is_zero" || op == "qq_is_one" || op == "qq_is_positive" ||
        op == "qq_is_negative" || op == "qq_is_nonpositive" ||
        op == "qq_is_nonnegative" || op == "qq_numer" || op == "qq_denom" ||
        op == "qq_is_unit" || op == "qq_revert" || op == "qq_is_square" ||
        op == "qq_exsqrt" || op == "qq_convert_from_qq") {
        if (op == "qq_from_sympy") {
            return QQ.from_sympy(parse_expr_token(inp)).str();
        }
        PythonRational a = parse_qq(inp);
        if (op == "qq_call") return QQ(a).str();
        if (op == "qq_to_sympy") {
            return symcpp::printing::sstr(QQ.to_sympy(QQ(a)));
        }
        if (op == "qq_neg") return QQ.neg(a).str();
        if (op == "qq_abs") return QQ.abs(a).str();
        if (op == "qq_pos") return QQ.pos(a).str();
        if (op == "qq_canonical_unit") {
            return QQ.canonical_unit(a).str();
        }
        if (op == "qq_conjugate") return QQ.conjugate(a).str();
        if (op == "qq_is_zero") return bstr(QQ.is_zero(a));
        if (op == "qq_is_one") return bstr(QQ.is_one(a));
        if (op == "qq_is_positive") return bstr(QQ.is_positive(a));
        if (op == "qq_is_negative") return bstr(QQ.is_negative(a));
        if (op == "qq_is_nonpositive") return bstr(QQ.is_nonpositive(a));
        if (op == "qq_is_nonnegative") return bstr(QQ.is_nonnegative(a));
        if (op == "qq_numer") return std::to_string(QQ.numer(a));
        if (op == "qq_denom") return std::to_string(QQ.denom(a));
        if (op == "qq_is_unit") return bstr(QQ.is_unit(a));
        if (op == "qq_revert") return QQ.revert(a).str();
        if (op == "qq_is_square") return bstr(QQ.is_square(a));
        if (op == "qq_exsqrt") {
            PythonRational root;
            return QQ.exsqrt(a, root) ? root.str() : "None";
        }
        if (op == "qq_convert_from_qq") {
            return QQ.convert_from(a, QQ).str();
        }
    }

    if (op == "zz_convert_from_qq") {
        return std::to_string(ZZ.convert_from(parse_qq(inp), QQ));
    }
    if (op == "qq_convert_from_zz") {
        return QQ.convert_from(parse_ll(inp), ZZ).str();
    }

    if (op == "pr_str" || op == "pr_repr" || op == "pr_int" ||
        op == "pr_floor" || op == "pr_ceil" || op == "pr_pow") {
        if (op == "pr_pow") {
            std::vector<std::string> p = split_ws(inp);
            if (p.size() != 2) throw std::runtime_error("bad pr_pow args");
            return parse_qq(p[0]).pow(parse_ll(p[1])).str();
        }
        PythonRational q = parse_qq(inp);
        if (op == "pr_str") return q.str();
        if (op == "pr_repr") return q.repr();
        if (op == "pr_int") return std::to_string(q.int_value());
        if (op == "pr_floor") return std::to_string(q.floor_value());
        if (op == "pr_ceil") return std::to_string(q.ceil_value());
    }

    if (op == "zz_add" || op == "zz_sub" || op == "zz_mul" ||
        op == "zz_quo" || op == "zz_rem" || op == "zz_div" ||
        op == "zz_exquo" || op == "zz_pow" || op == "zz_gcd" ||
        op == "zz_lcm" || op == "zz_gcdex" || op == "zz_half_gcdex" ||
        op == "zz_cofactors" || op == "zz_invert") {
        std::vector<std::string> p = split_ws(inp);
        if (p.size() != 2) throw std::runtime_error("bad zz pair args");
        long long a = parse_ll(p[0]);
        long long b = parse_ll(p[1]);
        if (op == "zz_add") return std::to_string(ZZ.add(a, b));
        if (op == "zz_sub") return std::to_string(ZZ.sub(a, b));
        if (op == "zz_mul") return std::to_string(ZZ.mul(a, b));
        if (op == "zz_quo") return std::to_string(ZZ.quo(a, b));
        if (op == "zz_rem") return std::to_string(ZZ.rem(a, b));
        if (op == "zz_div") {
            std::pair<long long, long long> d = ZZ.div(a, b);
            return std::to_string(d.first) + "," + std::to_string(d.second);
        }
        if (op == "zz_exquo") return std::to_string(ZZ.exquo(a, b));
        if (op == "zz_pow") return std::to_string(ZZ.pow(a, b));
        if (op == "zz_gcd") return std::to_string(ZZ.gcd(a, b));
        if (op == "zz_lcm") return std::to_string(ZZ.lcm(a, b));
        if (op == "zz_gcdex") {
            long long s, t, g;
            std::tie(s, t, g) = ZZ.gcdex(a, b);
            return std::to_string(s) + "," + std::to_string(t) + "," +
                   std::to_string(g);
        }
        if (op == "zz_half_gcdex") {
            std::pair<long long, long long> h = ZZ.half_gcdex(a, b);
            return std::to_string(h.first) + "," + std::to_string(h.second);
        }
        if (op == "zz_cofactors") {
            long long g, ca, cb;
            std::tie(g, ca, cb) = ZZ.cofactors(a, b);
            return std::to_string(g) + "," + std::to_string(ca) + "," +
                   std::to_string(cb);
        }
        if (op == "zz_invert") return std::to_string(ZZ.invert(a, b));
    }

    if (op == "qq_add" || op == "qq_sub" || op == "qq_mul" ||
        op == "qq_rem" || op == "qq_div" || op == "qq_exquo" ||
        op == "qq_quo" || op == "qq_pow" || op == "qq_gcd" ||
        op == "qq_lcm" || op == "qq_gcdex") {
        std::vector<std::string> p = split_ws(inp);
        if (p.size() != 2) throw std::runtime_error("bad qq pair args");
        PythonRational a = parse_qq(p[0]);
        if (op == "qq_pow") return QQ.pow(a, parse_ll(p[1])).str();
        PythonRational b = parse_qq(p[1]);
        if (op == "qq_add") return QQ.add(a, b).str();
        if (op == "qq_sub") return QQ.sub(a, b).str();
        if (op == "qq_mul") return QQ.mul(a, b).str();
        if (op == "qq_rem") return QQ.rem(a, b).str();
        if (op == "qq_exquo") return QQ.exquo(a, b).str();
        if (op == "qq_quo") return QQ.quo(a, b).str();
        if (op == "qq_div") {
            std::pair<PythonRational, PythonRational> d = QQ.div(a, b);
            return d.first.str() + "," + d.second.str();
        }
        if (op == "qq_gcd") return QQ.gcd(a, b).str();
        if (op == "qq_lcm") return QQ.lcm(a, b).str();
        if (op == "qq_gcdex") {
            PythonRational s, t, g;
            std::tie(s, t, g) = QQ.gcdex(a, b);
            return s.str() + "," + t.str() + "," + g.str();
        }
    }

    throw std::runtime_error("unknown op: " + op);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: domains_runner <golden.tsv>\n";
        return 2;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::cerr << "cannot open " << argv[1] << "\n";
        return 2;
    }
    std::string line;
    int total = 0;
    int failed = 0;
    int lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::size_t t1 = line.find('\t');
        std::size_t t2 = (t1 == std::string::npos)
                             ? std::string::npos
                             : line.find('\t', t1 + 1);
        if (t1 == std::string::npos || t2 == std::string::npos ||
            line.find('\t', t2 + 1) != std::string::npos) {
            std::cerr << "malformed line " << lineno << "\n";
            return 2;
        }
        std::string op = line.substr(0, t1);
        std::string inp = line.substr(t1 + 1, t2 - t1 - 1);
        std::string want = line.substr(t2 + 1);
        ++total;
        std::string got;
        try {
            got = eval(op, inp);
        } catch (const std::exception& e) {
            got = std::string("EXCEPTION:") + e.what();
        }
        if (got != want) {
            ++failed;
            if (failed <= 20) {
                std::cerr << "FAIL line " << lineno << " " << op << " ["
                          << inp << "] want [" << want << "] got [" << got
                          << "]\n";
            }
        }
    }
    std::cout << "passed " << (total - failed) << "/" << total << "\n";
    return failed == 0 ? 0 : 1;
}