// SymC++ matrices eigen golden runner: replays golden_matrices_eigen.tsv
// generated from the frozen SymPy checkout.
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/matrices/matrices.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/latex.hpp"
#include "symcpp/printing/repr.hpp"
#include "symcpp/printing/str.hpp"

namespace {

using symcpp::ExprPtr;
using symcpp::Matrix;

std::vector<std::string> split(const std::string& text, char delim) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true) {
        std::size_t pos = text.find(delim, start);
        if (pos == std::string::npos) {
            out.push_back(text.substr(start));
            break;
        }
        out.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        std::size_t tab = line.find('\t', start);
        if (tab == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
    return fields;
}

std::string unescape(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n') {
            out.push_back('\n');
            ++i;
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

Matrix parse_rows(const std::string& encoded) {
    using namespace symcpp::parsing;
    if (encoded.empty()) return Matrix();
    std::vector<std::string> row_strings = split(encoded, ';');
    Matrix::RowList rows;
    rows.reserve(row_strings.size());
    for (std::size_t i = 0; i < row_strings.size(); ++i) {
        std::vector<std::string> cell_strings = split(row_strings[i], '|');
        Matrix::FlatList row;
        row.reserve(cell_strings.size());
        for (std::size_t j = 0; j < cell_strings.size(); ++j) {
            row.push_back(parse_expr(cell_strings[j]));
        }
        rows.push_back(row);
    }
    return Matrix(rows);
}

Matrix::FlatList parse_flat(const std::string& encoded) {
    using namespace symcpp::parsing;
    Matrix::FlatList out;
    if (encoded.empty()) return out;
    std::vector<std::string> parts = split(encoded, '|');
    for (std::size_t i = 0; i < parts.size(); ++i) {
        out.push_back(parse_expr(parts[i]));
    }
    return out;
}

std::vector<std::ptrdiff_t> parse_index_list(const std::string& encoded) {
    std::vector<std::ptrdiff_t> out;
    if (encoded.empty()) return out;
    std::vector<std::string> parts = split(encoded, ',');
    for (std::size_t i = 0; i < parts.size(); ++i) {
        out.push_back(std::stoll(parts[i]));
    }
    return out;
}

std::pair<std::size_t, std::size_t> parse_dims(const std::string& param) {
    std::size_t comma = param.find(',');
    if (comma == std::string::npos) {
        std::size_t n = static_cast<std::size_t>(std::stoull(param));
        return std::make_pair(n, n);
    }
    return std::make_pair(
        static_cast<std::size_t>(std::stoull(param.substr(0, comma))),
        static_cast<std::size_t>(std::stoull(param.substr(comma + 1))));
}

struct Rendered {
    std::string str;
    std::string repr;
    std::string latex;
};

Rendered render_matrix(const Matrix& m) {
    Rendered r;
    r.str = symcpp::printing::sstr(m);
    r.repr = symcpp::printing::srepr(m);
    r.latex = symcpp::printing::latex(m);
    return r;
}

Rendered render_expr(const ExprPtr& e) {
    Rendered r;
    r.str = symcpp::printing::sstr(e);
    r.repr = symcpp::printing::srepr(e);
    r.latex = symcpp::printing::latex(e);
    return r;
}

Rendered render_diagonalize(const std::pair<Matrix, Matrix>& pair) {
    Rendered r;
    r.str = symcpp::printing::sstr(pair.first) + " @@ " +
            symcpp::printing::sstr(pair.second);
    r.repr = symcpp::printing::srepr(pair.first) + " @@ " +
             symcpp::printing::srepr(pair.second);
    r.latex = symcpp::printing::latex(pair.first) + " @@ " +
              symcpp::printing::latex(pair.second);
    return r;
}

int run_file(const std::string& path) {
    std::ifstream in(path.c_str());
    if (!in) {
        std::cerr << "cannot open " << path << "\n";
        return 1;
    }
    int total = 0;
    int failures = 0;
    std::string line;
    int lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = split_tabs(line);
        if (f.size() != 7) {
            std::cerr << path << ":" << lineno << ": expected 7 fields\n";
            return 1;
        }
        ++total;
        const std::string& op = f[0];
        try {
            Rendered got;
            if (op == "rows_matrix") {
                got = render_matrix(parse_rows(f[1]));
            } else if (op == "empty_matrix") {
                if (f[3] == "empty") got = render_matrix(Matrix());
                else if (f[3] == "z03") got = render_matrix(Matrix::zeros(0, 3));
                else if (f[3] == "z20") got = render_matrix(Matrix::zeros(2, 0));
                else throw std::runtime_error("bad empty_matrix param");
            } else if (op == "flat_col") {
                got = render_matrix(Matrix(parse_flat(f[1])));
            } else if (op == "flat_empty") {
                got = render_matrix(Matrix(Matrix::FlatList()));
            } else if (op == "rcf") {
                std::pair<std::size_t, std::size_t> dims = parse_dims(f[3]);
                got = render_matrix(
                    Matrix(dims.first, dims.second, parse_flat(f[1])));
            } else if (op == "zeros") {
                std::pair<std::size_t, std::size_t> dims = parse_dims(f[3]);
                got = render_matrix(Matrix::zeros(dims.first, dims.second));
            } else if (op == "ones") {
                std::pair<std::size_t, std::size_t> dims = parse_dims(f[3]);
                got = render_matrix(Matrix::ones(dims.first, dims.second));
            } else if (op == "eye") {
                std::pair<std::size_t, std::size_t> dims = parse_dims(f[3]);
                got = render_matrix(
                    f[3].find(',') == std::string::npos
                        ? Matrix::eye(dims.first)
                        : Matrix::eye(dims.first, dims.second));
            } else if (op == "diag") {
                got = render_matrix(Matrix::diag(parse_flat(f[1])));
            } else if (op == "add") {
                got = render_matrix(parse_rows(f[1]) + parse_rows(f[2]));
            } else if (op == "sub") {
                got = render_matrix(parse_rows(f[1]) - parse_rows(f[2]));
            } else if (op == "neg") {
                got = render_matrix(-parse_rows(f[1]));
            } else if (op == "hadamard") {
                got = render_matrix(
                    parse_rows(f[1]).multiply_elementwise(parse_rows(f[2])));
            } else if (op == "mul") {
                got = render_matrix(parse_rows(f[1]) * parse_rows(f[2]));
            } else if (op == "scalar_left") {
                got = render_matrix(symcpp::parsing::parse_expr(f[3]) *
                                    parse_rows(f[1]));
            } else if (op == "scalar_right") {
                got = render_matrix(parse_rows(f[1]) *
                                    symcpp::parsing::parse_expr(f[3]));
            } else if (op == "scalar_div") {
                got = render_matrix(parse_rows(f[1]) /
                                    symcpp::parsing::parse_expr(f[3]));
            } else if (op == "pow") {
                got = render_matrix(parse_rows(f[1]).pow(std::stoll(f[3])));
            } else if (op == "transpose") {
                got = render_matrix(parse_rows(f[1]).transpose());
            } else if (op == "trace") {
                got = render_expr(parse_rows(f[1]).trace());
            } else if (op == "row") {
                got = render_matrix(parse_rows(f[1]).row(std::stoll(f[3])));
            } else if (op == "col") {
                got = render_matrix(parse_rows(f[1]).col(std::stoll(f[3])));
            } else if (op == "extract") {
                std::vector<std::string> parts = split(f[3], ';');
                got = render_matrix(parse_rows(f[1]).extract(
                    parse_index_list(parts[0]), parse_index_list(parts[1])));
            } else if (op == "reshape") {
                std::pair<std::size_t, std::size_t> dims = parse_dims(f[3]);
                got = render_matrix(
                    parse_rows(f[1]).reshape(dims.first, dims.second));
            } else if (op == "charpoly") {
                got = render_expr(parse_rows(f[1]).charpoly_expr());
            } else if (op == "charpoly_conflict") {
                got = render_expr(parse_rows(f[1]).charpoly_expr(f[3]));
            } else if (op == "eigenvals") {
                symcpp::Eigenvalues vals = parse_rows(f[1]).eigenvals();
                Rendered out;
                for (std::size_t i = 0; i < vals.size(); ++i) {
                    if (i != 0) {
                        out.str += " @@ ";
                        out.repr += " @@ ";
                        out.latex += " @@ ";
                    }
                    out.str += symcpp::printing::sstr(vals[i].first) + "##" +
                               std::to_string(vals[i].second);
                    out.repr += symcpp::printing::srepr(vals[i].first) + "##" +
                                std::to_string(vals[i].second);
                    out.latex += symcpp::printing::latex(vals[i].first) + "##" +
                                 std::to_string(vals[i].second);
                }
                got = out;
            } else if (op == "eigenvects") {
                symcpp::EigenvectList vals = parse_rows(f[1]).eigenvects();
                Rendered out;
                for (std::size_t i = 0; i < vals.size(); ++i) {
                    if (i != 0) {
                        out.str += " @@ ";
                        out.repr += " @@ ";
                        out.latex += " @@ ";
                    }
                    out.str += symcpp::printing::sstr(vals[i].value) + "##" +
                               std::to_string(vals[i].multiplicity) + "##";
                    out.repr += symcpp::printing::srepr(vals[i].value) + "##" +
                                std::to_string(vals[i].multiplicity) + "##";
                    out.latex += symcpp::printing::latex(vals[i].value) + "##" +
                                 std::to_string(vals[i].multiplicity) + "##";
                    for (std::size_t j = 0; j < vals[i].basis.size(); ++j) {
                        if (j != 0) {
                            out.str += "%%";
                            out.repr += "%%";
                            out.latex += "%%";
                        }
                        out.str += symcpp::printing::sstr(vals[i].basis[j]);
                        out.repr += symcpp::printing::srepr(vals[i].basis[j]);
                        out.latex += symcpp::printing::latex(vals[i].basis[j]);
                    }
                }
                got = out;
            } else if (op == "is_diagonalizable") {
                std::string flag =
                    parse_rows(f[1]).is_diagonalizable() ? "True" : "False";
                got.str = flag;
                got.repr = flag;
                got.latex = flag;
            } else if (op == "diagonalize") {
                got = render_diagonalize(parse_rows(f[1]).diagonalize());
            } else if (op == "det") {
                got = render_expr(parse_rows(f[1]).det());
            } else if (op == "det_method") {
                got = render_expr(parse_rows(f[1]).det(f[3]));
            } else if (op == "cofactor_matrix") {
                got = render_matrix(parse_rows(f[1]).cofactor_matrix());
            } else if (op == "adjugate") {
                got = render_matrix(parse_rows(f[1]).adjugate());
            } else if (op == "inv") {
                got = render_matrix(parse_rows(f[1]).inv());
            } else if (op == "inverse_adj") {
                got = render_matrix(parse_rows(f[1]).inverse_ADJ());
            } else if (op == "minor" || op == "cofactor" ||
                       op == "minor_submatrix") {
                std::size_t comma = f[3].find(',');
                std::ptrdiff_t i = std::stoll(f[3].substr(0, comma));
                std::ptrdiff_t j = std::stoll(f[3].substr(comma + 1));
                if (op == "minor") {
                    got = render_expr(parse_rows(f[1]).minor(i, j));
                } else if (op == "cofactor") {
                    got = render_expr(parse_rows(f[1]).cofactor(i, j));
                } else {
                    got = render_matrix(
                        parse_rows(f[1]).minor_submatrix(i, j));
                }
            } else if (op == "applyfunc_square") {
                ExprPtr two = symcpp::Integer::make(2);
                got = render_matrix(parse_rows(f[1]).applyfunc(
                    [two](const ExprPtr& e) { return symcpp::pow(e, two); }));
            } else {
                std::cerr << path << ":" << lineno << ": unknown op " << op
                          << "\n";
                return 1;
            }
            std::string want_str = unescape(f[4]);
            std::string want_repr = unescape(f[5]);
            std::string want_latex = unescape(f[6]);
            if (got.str != want_str || got.repr != want_repr ||
                got.latex != want_latex) {
                ++failures;
                if (failures <= 40) {
                    std::cerr << "FAIL " << path << ":" << lineno
                              << " op=" << op << " a=" << f[1]
                              << " b=" << f[2] << " param=" << f[3] << "\n";
                    if (got.str != want_str)
                        std::cerr << "  str got: [" << got.str << "]\n  str want: ["
                                  << want_str << "]\n";
                    if (got.repr != want_repr)
                        std::cerr << "  repr got: [" << got.repr
                                  << "]\n  repr want: [" << want_repr << "]\n";
                    if (got.latex != want_latex)
                        std::cerr << "  latex got: [" << got.latex
                                  << "]\n  latex want: [" << want_latex << "]\n";
                }
            }
        } catch (const std::exception& ex) {
            ++failures;
            if (failures <= 40) {
                std::cerr << "FAIL " << path << ":" << lineno
                          << " op=" << op << " a=" << f[1] << "\n  exception: "
                          << ex.what() << "\n";
            }
        }
    }
    std::cout << path << ": " << (total - failures) << "/" << total
              << " passed\n";
    return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " GOLDEN_TSV\n";
        return 2;
    }
    return run_file(argv[1]);
}
