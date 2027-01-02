import unittest

import symcpp


class ExprTests(unittest.TestCase):
    def test_construction_and_printing(self):
        x = symcpp.Symbol("x")
        e = symcpp.Add(symcpp.Mul(x, x), symcpp.Integer(2) * x, 1)
        self.assertEqual(str(e), "x**2 + 2*x + 1")
        self.assertEqual(e.srepr(), "Add(Integer(1), Mul(Integer(2), Symbol('x')), Pow(Symbol('x'), Integer(2)))")
        self.assertEqual(e.latex(), "x^{2} + 2 x + 1")

    def test_operators(self):
        x = symcpp.Symbol("x")
        self.assertEqual(str((x + 1) ** 2), "(x + 1)**2")
        self.assertEqual(str((x + 1) / 2), "x/2 + 1/2")
        self.assertEqual(str(symcpp.Rational(1, 3) + symcpp.Rational(1, 6)), "1/2")

    def test_parse_and_expand(self):
        e = symcpp.parse_expr("(x + 1)**2")
        self.assertEqual(str(symcpp.expand(e)), "x**2 + 2*x + 1")
        self.assertEqual(str(symcpp.expand_mul(symcpp.parse_expr("x*(y + 1)"))), "x*y + x")
        self.assertEqual(str(symcpp.expand_power_exp(symcpp.parse_expr("2**(x + y)"))), "2**x*2**y")
        self.assertEqual(
            str(symcpp.expand(symcpp.parse_expr("(3*x + 1)**2"), modulus=5)),
            "4*x**2 + x + 1",
        )

    def test_parse_flags(self):
        self.assertEqual(str(symcpp.parse_expr("2x + 1", implicit_multiplication=True)), "2*x + 1")
        self.assertEqual(str(symcpp.parse_expr("0.1", rationalize=True)), "1/10")
        self.assertEqual(
            str(symcpp.parse_expr("2x^2", implicit_multiplication=True, convert_xor=True)),
            "2*x**2",
        )

    def test_evalf(self):
        self.assertEqual(str(symcpp.Integer(2).evalf(15)), "2.00000000000000")
        self.assertEqual(str(symcpp.pi().evalf(15)), "3.14159265358979")
        self.assertEqual(str(symcpp.Symbol("x").evalf(15)), "x")

    def test_assumption(self):
        two = symcpp.Integer(2)
        self.assertIs(two.assumption("positive"), True)
        self.assertIs(two.assumption("even"), True)
        self.assertIs(two.assumption("zero"), False)
        x = symcpp.Symbol("x")
        self.assertIs(x.assumption("commutative"), True)
        self.assertIsNone(x.assumption("positive"))
        with self.assertRaises(symcpp.SymCppError):
            x.assumption("no_such_fact")

    def test_errors(self):
        with self.assertRaises(symcpp.SymCppError) as ctx:
            symcpp.Rational(1, 0)
        self.assertEqual(ctx.exception.status, 2)
        with self.assertRaises(symcpp.SymCppError):
            symcpp.parse_expr("1 +")
        with self.assertRaises(symcpp.SymCppError):
            symcpp.expand(symcpp.Symbol("x"), modulus=0)

    def test_constants_and_functions(self):
        self.assertEqual(str(symcpp.I), "I")
        self.assertEqual(str(symcpp.exp(symcpp.I * symcpp.pi())), "-1")
        self.assertEqual(str(symcpp.log(symcpp.E)), "1")
        self.assertEqual(str(symcpp.factorial(5)), "120")
        self.assertEqual(str(symcpp.binomial(5, 2)), "10")
        self.assertEqual(str(symcpp.rising_factorial(symcpp.Symbol("x"), 3)), "x*(x + 1)*(x + 2)")


class LogicTests(unittest.TestCase):
    def test_boolalg(self):
        L = symcpp.logic
        x = symcpp.Symbol("x")
        y = symcpp.Symbol("y")
        self.assertEqual(str(L.Not(x)), "~x")
        self.assertEqual(str(L.And(x, y)), "x & y")
        self.assertEqual(str(L.Or(x, L.Not(y))), "x | ~y")
        self.assertEqual(str(L.Xor(x, y)), "x ^ y")
        self.assertTrue(L.is_cnf(L.And(x, y)))
        self.assertTrue(L.is_dnf(L.Or(x, y)))
        self.assertTrue(L.is_anf(L.Xor(x, y)))
        self.assertEqual(str(L.to_cnf(L.Implies(x, y))), "y | ~x")
        self.assertEqual(str(L.simplify_logic(L.And(L.Or(x, y), L.Or(x, L.Not(y))))), "x")
        self.assertEqual(L.gateinputcount(L.Xor(x, y)), 2)
        self.assertEqual(L.term_to_integer("1010"), 10)
        self.assertEqual(L.integer_to_term(5, 4), [0, 1, 0, 1])
        self.assertEqual(len(L.conjuncts(L.And(x, y))), 2)
        self.assertEqual(L.truth_table(L.Or(x, y), [x, y])[0], ((0, 0), False))
        self.assertEqual(str(L.sop_form([x, y], [1, 3])), "y")
        self.assertEqual(str(L.anf_form([x, y], [0, 1, 1, 0])), "x ^ y")
        self.assertEqual(L.anf_coeffs([0, 1, 1, 0]), [0, 1, 1, 0])

    def test_bool_errors(self):
        with self.assertRaises(symcpp.SymCppError):
            symcpp.logic.And(symcpp.Integer(2), symcpp.Symbol("x"))


class NumberTheoryTests(unittest.TestCase):
    def test_basic(self):
        nt = symcpp.ntheory
        self.assertEqual(nt.prime(10), 29)
        self.assertEqual(nt.primepi(100), 25)
        self.assertEqual(nt.nextprime(7), 11)
        self.assertEqual(nt.prevprime(11), 7)
        self.assertEqual(nt.primorial(5), 2310)
        self.assertEqual(nt.primorial(10, nth=False), 210)
        self.assertEqual(nt.composite(1), 4)
        self.assertTrue(nt.isprime(97))
        self.assertFalse(nt.isprime(91))
        self.assertTrue(nt.is_square(16))

    def test_factor_and_divisors(self):
        nt = symcpp.ntheory
        self.assertEqual(nt.factorint(360), {2: 3, 3: 2, 5: 1})
        self.assertEqual(nt.primefactors(360), [2, 3, 5])
        self.assertEqual(nt.divisors(12), [1, 2, 3, 4, 6, 12])
        self.assertEqual(nt.proper_divisors(12), [1, 2, 3, 4, 6])
        self.assertEqual(nt.divisor_count(12), 6)
        self.assertEqual(nt.divisor_sigma(12), 28)
        self.assertEqual(nt.totient(12), 4)
        self.assertEqual(nt.mobius(30), -1)
        self.assertEqual(nt.multiplicity(2, 360), 3)

    def test_congruences_and_residues(self):
        nt = symcpp.ntheory
        self.assertEqual(nt.symmetric_residue(4, 6), -2)
        self.assertEqual(nt.crt([6, 10], [4, 6]), (16, 30))
        self.assertIsNone(nt.crt([12, 6], [3, 4]))
        self.assertEqual(nt.solve_congruence([2, 3, 2], [3, 5, 7]), (23, 105))
        self.assertEqual(nt.primitive_root(7), 3)
        self.assertIsNone(nt.primitive_root(8))
        self.assertEqual(nt.legendre_symbol(3, 7), -1)
        self.assertEqual(nt.jacobi_symbol(2, 15), 1)
        self.assertEqual(nt.sqrt_mod(4, 12), 4)
        self.assertIsNone(nt.sqrt_mod(3, 7))
        self.assertEqual(nt.sqrt_mod_iter(4, 12), [2, 4, 8, 10])

    def test_digits(self):
        nt = symcpp.ntheory
        self.assertEqual(nt.digits(123, 10), [10, 1, 2, 3])
        self.assertTrue(nt.is_palindromic(12321, 10))

    def test_errors(self):
        with self.assertRaises(symcpp.SymCppError):
            symcpp.ntheory.prime(0)
        with self.assertRaises(symcpp.SymCppError):
            symcpp.ntheory.factorint(0)


class PolyTests(unittest.TestCase):
    def test_from_expr_and_queries(self):
        x = symcpp.Symbol("x")
        p = symcpp.Poly.from_expr(symcpp.expand((x + 1) ** 2), ["x"])
        self.assertEqual(str(p), "Poly(x**2 + 2*x + 1, x, domain='ZZ')")
        self.assertEqual(p.domain_name, "ZZ")
        self.assertEqual(len(p), 3)
        self.assertEqual(p.degree(), 2)
        self.assertEqual(p.total_degree(), 2)
        self.assertEqual(str(p.lc()), "1")
        self.assertEqual(str(p.tc()), "1")
        self.assertTrue(p.is_monic)
        self.assertFalse(p.is_zero)

    def test_arithmetic_and_div(self):
        x = symcpp.Symbol("x")
        f = symcpp.Poly.from_expr(symcpp.parse_expr("x**2 - 1"), ["x"])
        g = symcpp.Poly.from_expr(symcpp.parse_expr("x - 1"), ["x"])
        self.assertEqual(str(f + g), "Poly(x**2 + x - 2, x, domain='ZZ')")
        self.assertEqual(str(f - g), "Poly(x**2 - x, x, domain='ZZ')")
        self.assertEqual(str(f * g), "Poly(x**3 - x**2 - x + 1, x, domain='ZZ')")
        self.assertEqual(str(f.gcd(g)), "Poly(x - 1, x, domain='ZZ')")
        q, r = f.div(g)
        self.assertEqual(str(q), "Poly(x + 1, x, domain='ZZ')")
        self.assertEqual(str(r), "Poly(0, x, domain='ZZ')")
        cff, cfg = f.cofactors(g)
        self.assertEqual(str(cff), "Poly(x + 1, x, domain='ZZ')")
        self.assertEqual(str(cfg), "Poly(1, x, domain='ZZ')")

    def test_eval_diff_homogenize(self):
        x = symcpp.Symbol("x")
        p = symcpp.Poly.from_expr(symcpp.parse_expr("x**2 + 2*x + 3"), ["x"])
        self.assertEqual(str(p.diff(0, 1)), "Poly(2*x + 2, x, domain='ZZ')")
        self.assertEqual(str(p.eval("x", 2)), "11")
        q = symcpp.Poly.from_expr(symcpp.parse_expr("x**2 + y"), ["x", "y"])
        self.assertEqual(str(q.eval("x", 2)), "Poly(y + 4, y, domain='ZZ')")
        self.assertEqual(str(q.homogenize("z")), "Poly(x**2 + y*z, x, y, z, domain='ZZ')")

    def test_sqf_and_resultant(self):
        x = symcpp.Symbol("x")
        f = symcpp.Poly.from_expr(symcpp.parse_expr("x**2 - 1"), ["x"])
        g = symcpp.Poly.from_expr(symcpp.parse_expr("x**2 - 3*x + 2"), ["x"])
        self.assertEqual(str(f.resultant(g)), "0")
        self.assertEqual(str(f.discriminant()), "4")
        h = symcpp.Poly.from_expr(symcpp.parse_expr("x**2 - 2*x + 1"), ["x"])
        self.assertFalse(h.is_sqf)
        self.assertEqual(str(h.sqf_part()), "Poly(x - 1, x, domain='ZZ')")

    def test_from_dict(self):
        p = symcpp.Poly.from_dict(["x"], [((1,), 2, 1), ((0,), 3, 1)])
        self.assertEqual(str(p), "Poly(2*x + 3, x, domain='ZZ')")
        with self.assertRaises(symcpp.SymCppError):
            symcpp.Poly.from_expr(symcpp.parse_expr("x/2"), ["x"], "ZZ")


if __name__ == "__main__":
    unittest.main()
