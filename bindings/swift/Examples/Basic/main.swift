import Foundation
import SymCpp

do {
    let x = try Sym.symbol("x")
    let one = try Sym.integer(1)
    let two = try Sym.integer(2)
    let sum = try Sym.add(x, one)
    let expr = try Sym.pow(sum, two)
    print("expr: \(try expr.str())")
    let expanded = try expr.expand()
    print("expanded: \(try expanded.str())")
    print("latex: \(try expanded.latex())")
    let pi = try Sym.pi()
    let value = try pi.evalf(20)
    print("pi: \(try value.str())")
} catch {
    fputs("error: \(error)\n", stderr)
    exit(1)
}
