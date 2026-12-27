// Golden test runner for the polys.polytools first slice.
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/numbers.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"
#include "symcpp/polys/polytools.hpp"

namespace {

using symcpp::ExprPtr;
using symcpp::Poly;
using symcpp::PolyOrExpr;
using symcpp::polys::ExactQuotientFailed;
using symcpp::polys::PythonRational;

std::vector<std::string> split_char(const std::string& text, char sep) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true) {
        std::size_t pos = text.find(sep, start);
        if (pos == std::string::npos) {
            out.push_back(text.substr(start));
            break;
        }
        out.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}

std::vector<std::string> split_csv(const std::string& text) {
    std::vector<std::string> out;
    if (text.empty()) return out;
    return split_char(text, ',');
}

Poly parse_poly_spec(const std::string& spec, std::size_t offset = 0,
                     std::size_t* consumed = 0) {
    std::vector<std::string> parts = split_char(spec, '@');
    if (parts.size() < offset + 3) {
        throw std::runtime_error("bad poly spec: " + spec);
    }
    ExprPtr expr = symcpp::parse_expr(parts[offset]);
    std::vector<std::string> gens = split_csv(parts[offset + 1]);
    if (consumed) *consumed = 3;
    return Poly::from_expr(expr, gens, parts[offset + 2]);
}

std::vector<std::string> fields(const std::string& inp) {
    return split_char(inp, '@');
}

std::string fmt_tuple(const std::vector<int>& v) {
    std::string out = "(";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) out += ", ";
        out += std::to_string(v[i]);
    }
    if (v.size() == 1) out += ",";
    out += ")";
    return out;
}

std::string fmt_tuple_strs(const std::vector<std::string>& v) {
    std::string out = "(";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) out += ", ";
        out += v[i];
    }
    if (v.size() == 1) out += ",";
    out += ")";
    return out;
}

std::string fmt_expr(const ExprPtr& e) {
    return e ? symcpp::printing::sstr(e) : std::string("None");
}

std::string fmt_terms(const std::vector<std::pair<std::vector<int>, ExprPtr> >& terms) {
    std::string out = "[";
    for (std::size_t i = 0; i < terms.size(); ++i) {
        if (i) out += ", ";
        out += "(" + fmt_tuple(terms[i].first) + ", " +
               fmt_expr(terms[i].second) + ")";
    }
    out += "]";
    return out;
}

std::string fmt_monoms(const std::vector<std::vector<int> >& monoms) {
    std::string out = "[";
    for (std::size_t i = 0; i < monoms.size(); ++i) {
        if (i) out += ", ";
        out += fmt_tuple(monoms[i]);
    }
    out += "]";
    return out;
}

std::string fmt_expr_list(const std::vector<ExprPtr>& items) {
    std::string out = "[";
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i) out += ", ";
        out += fmt_expr(items[i]);
    }
    out += "]";
    return out;
}

std::string fmt_degree(long long d) {
    return d < 0 ? std::string("-oo") : std::to_string(d);
}

std::string fmt_bool(bool b) { return b ? "True" : "False"; }

std::string fmt_dict(const std::map<std::vector<int>, PythonRational>& rep) {
    if (rep.empty()) return "{}";
    std::string out = "{";
    bool first = true;
    for (std::map<std::vector<int>, PythonRational>::const_iterator it =
             rep.begin();
         it != rep.end(); ++it) {
        if (!first) out += ", ";
        first = false;
        out += fmt_tuple(it->first) + ": " + it->second.str();
    }
    out += "}";
    return out;
}

std::string error_name(const std::string& op, const std::string& inp) {
    try {
        std::vector<std::string> p = fields(inp);
        if (op == "div_error" || op == "exquo_error") {
            Poly a = parse_poly_spec(inp, 0);
            Poly b = Poly::from_expr(symcpp::parse_expr(p[3]),
                                     split_csv(p[4]), p[5]);
            bool auto_ = p.size() > 6 ? p[6] == "1" : true;
            if (op == "div_error") {
                a.div(b, auto_);
            } else {
                a.exquo(b, auto_);
            }
        } else if (op == "monic_error") {
            Poly a = parse_poly_spec(inp, 0);
            a.monic(p[3] == "1");
        } else if (op == "cofactors_error") {
            Poly a = parse_poly_spec(inp, 0);
            Poly b = Poly::from_expr(symcpp::parse_expr(p[3]),
                                     split_csv(p[4]), p[5]);
            a.cofactors(b);
        }
        return "NoError";
    } catch (const ExactQuotientFailed&) {
        return "ExactQuotientFailed";
    } catch (const symcpp::polys::DomainError&) {
        return "DomainError";
    } catch (const symcpp::polys::PolynomialError&) {
        return "PolynomialError";
    } catch (const std::exception&) {
        return "OtherError";
    }
}

std::string eval_op(const std::string& op, const std::string& inp) {
    if (op == "div_error" || op == "exquo_error" || op == "monic_error" ||
        op == "cofactors_error") {
        return error_name(op, inp);
    }
    std::vector<std::string> p = fields(inp);

    if (op == "poly_str" || op == "as_expr" || op == "terms" ||
        op == "coeffs" || op == "monoms" || op == "as_dict" ||
        op == "length" || op == "degree0" || op == "total_degree" ||
        op == "degree_list" || op == "LC" || op == "TC" || op == "LM" ||
        op == "LT" || op == "homogeneous_order" || op == "is_zero" ||
        op == "is_one" || op == "is_monic" || op == "is_primitive" ||
        op == "is_ground" || op == "is_linear" || op == "is_quadratic" ||
        op == "is_monomial" || op == "is_homogeneous" ||
        op == "is_univariate" || op == "is_multivariate" ||
        op == "all_coeffs" || op == "all_monoms" || op == "all_terms" ||
        op == "gens" || op == "domain" || op == "content" ||
        op == "primitive" || op == "diff0" || op == "sqf_part" ||
        op == "is_sqf" || op == "discriminant") {
        Poly f = parse_poly_spec(inp, 0);
        if (op == "poly_str") return f.str();
        if (op == "as_expr") return fmt_expr(f.as_expr());
        if (op == "terms") return fmt_terms(f.terms());
        if (op == "coeffs") return fmt_expr_list(f.coeffs());
        if (op == "monoms") return fmt_monoms(f.monoms());
        if (op == "as_dict") return fmt_dict(f.as_dict());
        if (op == "length") return std::to_string(f.length());
        if (op == "degree0") return fmt_degree(f.degree());
        if (op == "total_degree") return fmt_degree(f.total_degree());
        if (op == "degree_list") {
            std::vector<long long> d = f.degree_list();
            std::vector<std::string> ss;
            for (std::size_t i = 0; i < d.size(); ++i) ss.push_back(fmt_degree(d[i]));
            return fmt_tuple_strs(ss);
        }
        if (op == "LC") return fmt_expr(f.LC());
        if (op == "TC") return fmt_expr(f.TC());
        if (op == "LM") return fmt_tuple(f.LM());
        if (op == "LT") {
            std::pair<std::vector<int>, ExprPtr> lt = f.LT();
            return "(" + fmt_tuple(lt.first) + ", " + fmt_expr(lt.second) + ")";
        }
        if (op == "homogeneous_order") {
            long long out = 0;
            if (!f.homogeneous_order(out)) return "None";
            return fmt_degree(out);
        }
        if (op == "is_zero") return fmt_bool(f.is_zero());
        if (op == "is_one") return fmt_bool(f.is_one());
        if (op == "is_monic") return fmt_bool(f.is_monic());
        if (op == "is_primitive") return fmt_bool(f.is_primitive());
        if (op == "is_ground") return fmt_bool(f.is_ground());
        if (op == "is_linear") return fmt_bool(f.is_linear());
        if (op == "is_quadratic") return fmt_bool(f.is_quadratic());
        if (op == "is_monomial") return fmt_bool(f.is_monomial());
        if (op == "is_homogeneous") return fmt_bool(f.is_homogeneous());
        if (op == "is_univariate") return fmt_bool(f.is_univariate());
        if (op == "is_multivariate") return fmt_bool(f.is_multivariate());
        if (op == "all_coeffs") return fmt_expr_list(f.all_coeffs());
        if (op == "all_monoms") return fmt_monoms(f.all_monoms());
        if (op == "all_terms") return fmt_terms(f.all_terms());
        if (op == "gens") {
            std::vector<std::string> g = f.gens();
            return fmt_tuple_strs(g);
        }
        if (op == "domain") return f.domain_name();
        if (op == "content") return fmt_expr(f.content());
        if (op == "primitive") {
            std::pair<ExprPtr, Poly> pr = f.primitive();
            return fmt_expr(pr.first) + " ; " + pr.second.str();
        }
        if (op == "diff0") return f.diff().str();
        if (op == "sqf_part") return f.sqf_part().str();
        if (op == "is_sqf") return fmt_bool(f.is_sqf());
        if (op == "discriminant") return fmt_expr(f.discriminant());
    }

    if (op == "degree_name") {
        Poly f = parse_poly_spec(inp, 0);
        return fmt_degree(f.degree(p[3]));
    }
    if (op == "coeff_monomial") {
        Poly f = parse_poly_spec(inp, 0);
        std::vector<std::string> exps = split_csv(p[3]);
        std::vector<int> monom;
        for (std::size_t i = 0; i < exps.size(); ++i) {
            monom.push_back(std::stoi(exps[i]));
        }
        return fmt_expr(f.coeff_monomial(monom));
    }
    if (op == "add" || op == "sub" || op == "mul" || op == "gcd" ||
        op == "lcm" || op == "cofactors" || op == "resultant") {
        Poly a = parse_poly_spec(inp, 0);
        Poly b = Poly::from_expr(symcpp::parse_expr(p[3]),
                                 split_csv(p[4]), p[5]);
        if (op == "add") return a.add(b).str();
        if (op == "sub") return a.sub(b).str();
        if (op == "mul") return a.mul(b).str();
        if (op == "gcd") return a.gcd(b).str();
        if (op == "lcm") return a.lcm(b).str();
        if (op == "resultant") return fmt_expr(a.resultant(b));
        std::pair<Poly, Poly> c = a.cofactors(b);
        return a.gcd(b).str() + " ; " + c.first.str() + " ; " +
               c.second.str();
    }
    if (op == "neg" || op == "abs" || op == "sqr") {
        Poly a = parse_poly_spec(inp, 0);
        if (op == "neg") return a.neg().str();
        if (op == "abs") return a.abs().str();
        return a.sqr().str();
    }
    if (op == "pow") {
        Poly a = parse_poly_spec(inp, 0);
        return a.pow(std::stoi(p[3])).str();
    }
    if (op == "add_ground" || op == "sub_ground" || op == "mul_ground") {
        Poly a = parse_poly_spec(inp, 0);
        ExprPtr g = symcpp::parse_expr(p[3]);
        if (op == "add_ground") return a.add_ground(g).str();
        if (op == "sub_ground") return a.sub_ground(g).str();
        return a.mul_ground(g).str();
    }
    if (op == "div" || op == "rem" || op == "quo" || op == "exquo") {
        Poly a = parse_poly_spec(inp, 0);
        Poly b = Poly::from_expr(symcpp::parse_expr(p[3]),
                                 split_csv(p[4]), p[5]);
        bool auto_ = p.size() > 6 ? p[6] == "1" : true;
        if (op == "div") {
            std::pair<Poly, Poly> qr = a.div(b, auto_);
            return qr.first.str() + " ; " + qr.second.str();
        }
        if (op == "rem") return a.rem(b, auto_).str();
        if (op == "quo") return a.quo(b, auto_).str();
        return a.exquo(b, auto_).str();
    }
    if (op == "monic") {
        Poly a = parse_poly_spec(inp, 0);
        return a.monic(p[3] == "1").str();
    }
    if (op == "diff") {
        Poly a = parse_poly_spec(inp, 0);
        return a.diff(p[3], std::stoi(p[4])).str();
    }
    if (op == "eval") {
        Poly a = parse_poly_spec(inp, 0);
        PolyOrExpr r = a.eval(p[3], symcpp::parse_expr(p[4]));
        return r.str();
    }
    if (op == "eval_then") {
        Poly a = parse_poly_spec(inp, 0);
        PolyOrExpr r1 = a.eval(p[3], symcpp::parse_expr(p[4]));
        if (!r1.is_poly()) return r1.str();
        PolyOrExpr r2 = r1.as_poly().eval(p[5], symcpp::parse_expr(p[6]));
        return r2.str();
    }
    if (op == "homogenize") {
        Poly a = parse_poly_spec(inp, 0);
        return a.homogenize(p[3]).str();
    }
    throw std::runtime_error("unknown op: " + op);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: polytools_runner <golden.tsv>\n";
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
            got = eval_op(op, inp);
        } catch (const std::exception& e) {
            got = std::string("EXCEPTION:") + e.what();
        }
        if (got != want) {
            ++failed;
            if (failed <= 30) {
                std::cerr << "FAIL line " << lineno << " " << op << " ["
                          << inp << "] want [" << want << "] got [" << got
                          << "]\n";
            }
        }
    }
    std::cout << "passed " << (total - failed) << "/" << total << "\n";
    return failed == 0 ? 0 : 1;
}