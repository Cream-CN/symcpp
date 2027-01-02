module basic;

import symcpp;
import std.stdio : writeln, write;

void main() {
    auto x = symbol("x");
    auto expr = pow(add([x, integer(1)]), integer(2));

    writeln("expr:      ", expr.str());
    writeln("srepr:     ", expr.srepr());
    writeln("latex:     ", expr.latex());
    writeln("expanded:  ", expr.expand().str());
    writeln("pi:        ", pi().evalf(20).str());
    writeln("assumptions: 2 positive -> ", assumption(integer(2), "positive"));

    auto factors = factorInt(360);
    write("factorint(360): ");
    foreach (i, factor; factors) {
        if (i > 0) {
            write(" * ");
        }
        write(factor.prime, "^", factor.exponent);
    }
    writeln();
}
