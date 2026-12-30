// SymC++ core/assumptions.cpp
// Port of sympy/core/facts.py (FactKB) and the `_ask` driver of
// sympy/core/assumptions.py.
#include "symcpp/core/assumptions.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "symcpp/core/add.hpp"
#include "symcpp/core/coreerrors.hpp"
#include "symcpp/core/expr.hpp"
#include "symcpp/core/mul.hpp"
#include "symcpp/core/numbers.hpp"
#include "symcpp/core/power.hpp"
#include "symcpp/core/symbol.hpp"
#include "core/assumptions_internal.hpp"
#include "core/rat_internal.hpp"
#include "core/tri_internal.hpp"

namespace symcpp {

bool expr_is_number(const Basic& expr);

const char* tri_str(Tri value) {
    switch (value) {
        case Tri_True:
            return "True";
        case Tri_False:
            return "False";
        case Tri_Unknown:
            break;
    }
    return "None";
}

Tri tri_not(Tri value) {
    switch (value) {
        case Tri_True:
            return Tri_False;
        case Tri_False:
            return Tri_True;
        case Tri_Unknown:
            break;
    }
    return Tri_Unknown;
}

namespace detail {

Tri fuzzy_and(const std::vector<Tri>& args) {
    // sympy: rv starts True and stops updating once None was seen.
    Tri rv = Tri_True;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (tri_is_false(args[i])) return Tri_False;
        if (tri_is_true(rv)) rv = args[i];
    }
    return rv;
}

Tri fuzzy_or(const std::vector<Tri>& args) {
    Tri rv = Tri_False;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (tri_is_true(args[i])) return Tri_True;
        if (tri_is_false(rv)) rv = args[i];
    }
    return rv;
}

Tri fuzzy_group(const std::vector<Tri>& args, bool quick_exit) {
    bool saw_other = false;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (tri_is_true(args[i])) continue;
        if (args[i] == Tri_Unknown) return Tri_Unknown;
        if (quick_exit && saw_other) return Tri_Unknown;
        saw_other = true;
    }
    return tri_from_bool(!saw_other);
}

int fact_id(const std::string& name) {
    for (int i = 0; i < kFactCount; ++i) {
        if (name == kFactNames[i]) return i;
    }
    return -1;
}

FactIds::FactIds()
    : algebraic(fact_id("algebraic")),
      commutative(fact_id("commutative")),
      complex(fact_id("complex")),
      composite(fact_id("composite")),
      even(fact_id("even")),
      extended_negative(fact_id("extended_negative")),
      extended_nonnegative(fact_id("extended_nonnegative")),
      extended_nonpositive(fact_id("extended_nonpositive")),
      extended_nonzero(fact_id("extended_nonzero")),
      extended_positive(fact_id("extended_positive")),
      extended_real(fact_id("extended_real")),
      finite(fact_id("finite")),
      imaginary(fact_id("imaginary")),
      infinite(fact_id("infinite")),
      integer(fact_id("integer")),
      irrational(fact_id("irrational")),
      negative(fact_id("negative")),
      noninteger(fact_id("noninteger")),
      nonnegative(fact_id("nonnegative")),
      nonpositive(fact_id("nonpositive")),
      nonzero(fact_id("nonzero")),
      odd(fact_id("odd")),
      polar(fact_id("polar")),
      positive(fact_id("positive")),
      prime(fact_id("prime")),
      rational(fact_id("rational")),
      real(fact_id("real")),
      transcendental(fact_id("transcendental")),
      zero(fact_id("zero")) {}

const FactIds& fact_ids() {
    static const FactIds ids;
    return ids;
}

FactKB::FactKB() : slots_(static_cast<std::size_t>(kFactCount), -1) {}

bool FactKB::has(int fact) const {
    return slots_[static_cast<std::size_t>(fact)] >= 0;
}

Tri FactKB::get(int fact) const {
    switch (slots_[static_cast<std::size_t>(fact)]) {
        case 0:
            return Tri_False;
        case 1:
            return Tri_True;
        default:
            return Tri_Unknown;
    }
}

bool FactKB::tell(int fact, Tri value) {
    signed char code = 2;
    if (value == Tri_True) {
        code = 1;
    } else if (value == Tri_False) {
        code = 0;
    }
    signed char& slot = slots_[static_cast<std::size_t>(fact)];
    // sympy `_tell`: an already known fact reports "not updated" so the closure
    // does not re-expand it (that is what keeps the loop finite).  A known None
    // is re-tellable, matching upstream's `self[k] is not None` guard.
    if (slot >= 0 && slot != 2) {
        return false;
    }
    slot = code;
    return true;
}

void FactKB::deduce(int fact, Tri value) {
    std::vector<std::pair<int, Tri> > one(1, std::make_pair(fact, value));
    deduce_all(one);
}

void FactKB::deduce_all(const std::vector<std::pair<int, Tri> >& facts_in) {
    std::vector<std::pair<int, Tri> > facts = facts_in;
    std::vector<int> beta;

    while (!facts.empty()) {
        beta.clear();
        // --- alpha chains ---
        for (std::size_t i = 0; i < facts.size(); ++i) {
            const int fact = facts[i].first;
            const Tri value = facts[i].second;
            if (!tell(fact, value) || value == Tri_Unknown) continue;
            const int slot = fact * 2 + (value == Tri_True ? 1 : 0);
            for (int k = kImplStart[slot]; k < kImplStart[slot + 1]; ++k) {
                const Impl& im = kImplData[k];
                tell(im.fact, im.value ? Tri_True : Tri_False);
            }
            for (int k = kBetaTriggerStart[slot]; k < kBetaTriggerStart[slot + 1]; ++k) {
                beta.push_back(kBetaTriggerData[k]);
            }
        }

        // --- beta chains ---
        // Upstream collects triggered rules in a set; iterate in table order so
        // the result stays deterministic.
        std::sort(beta.begin(), beta.end());
        beta.erase(std::unique(beta.begin(), beta.end()), beta.end());
        facts.clear();
        for (std::size_t i = 0; i < beta.size(); ++i) {
            const BetaRuleIndex& rule = kBetaRuleIdx[beta[i]];
            bool holds = true;
            for (int k = rule.cond_start; k < rule.cond_start + rule.cond_count; ++k) {
                const Impl& cond = kBetaCond[k];
                const Tri want = cond.value ? Tri_True : Tri_False;
                if (get(cond.fact) != want) {
                    holds = false;
                    break;
                }
            }
            if (holds) {
                facts.push_back(std::make_pair(rule.fact, rule.value ? Tri_True : Tri_False));
            }
        }
    }
}

namespace {

struct Seed {
    int fact;
    Tri value;
};

void seed_list(FactKB& kb, const Seed* seeds, std::size_t count) {
    std::vector<std::pair<int, Tri> > facts;
    facts.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        facts.push_back(std::make_pair(seeds[i].fact, seeds[i].value));
    }
    kb.deduce_all(facts);
}

}  // namespace

void seed_kb(FactKB& kb, const Basic& expr) {
    // sympy `default_assumptions`, i.e. the `is_<fact> = ...` class attributes
    // collected by `_prepare_class_assumptions`.
    const FactIds& f = fact_ids();
    switch (expr.kind()) {
        case NodeKind_Symbol: {
            // Symbol.assumptions0: `commutative=True` is the only default.
            const Seed seeds[] = {{f.commutative, Tri_True}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_Integer: {
            const Seed seeds[] = {{f.commutative, Tri_True},
                                  {f.real, Tri_True},
                                  {f.rational, Tri_True},
                                  {f.integer, Tri_True}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_Rational: {
            const Seed seeds[] = {{f.commutative, Tri_True},
                                  {f.real, Tri_True},
                                  {f.rational, Tri_True},
                                  {f.integer, Tri_False}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        // Float (sympy.core.numbers.Float): class attributes
        //   is_rational = None, is_irrational = None, is_number = True,
        //   is_real = True, is_extended_real = True
        // plus the Expr default is_commutative = True.  The two explicit
        // None class attributes behave like seeded "known None" facts: a
        // direct query returns None even if the knowledge base later derives
        // e.g. rational=True from integer=True (Float(0.0)).
        case NodeKind_Float: {
            const Seed seeds[] = {{f.commutative, Tri_True},
                                  {f.real, Tri_True},
                                  {f.extended_real, Tri_True},
                                  {f.rational, Tri_Unknown},
                                  {f.irrational, Tri_Unknown}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_ImaginaryUnit: {
            const Seed seeds[] = {{f.commutative, Tri_True},
                                  {f.imaginary, Tri_True},
                                  {f.finite, Tri_True},
                                  {f.algebraic, Tri_True}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_Exp1:
        case NodeKind_Pi: {
            // NumberSymbol class attributes: real/positive/irrational/
            // transcendental; the inference rules fill in the rest.
            const Seed seeds[] = {{f.commutative, Tri_True},
                                  {f.complex, Tri_True},
                                  {f.real, Tri_True},
                                  {f.extended_real, Tri_True},
                                  {f.finite, Tri_True},
                                  {f.positive, Tri_True},
                                  {f.nonzero, Tri_True},
                                  {f.zero, Tri_False},
                                  {f.negative, Tri_False},
                                  {f.irrational, Tri_True},
                                  {f.transcendental, Tri_True},
                                  {f.algebraic, Tri_False},
                                  {f.rational, Tri_False},
                                  {f.integer, Tri_False},
                                  {f.noninteger, Tri_True}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial: {
            const Seed seeds[] = {{f.commutative, Tri_True}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_ComplexInfinity: {
            // ComplexInfinity.default_assumptions (collected from the class
            // attributes and the assumption rules).
            const Seed seeds[] = {
                {f.algebraic, Tri_False},          {f.commutative, Tri_True},
                {f.complex, Tri_False},            {f.composite, Tri_False},
                {f.even, Tri_False},               {f.extended_negative, Tri_False},
                {f.extended_nonnegative, Tri_False}, {f.extended_nonpositive, Tri_False},
                {f.extended_nonzero, Tri_False},   {f.extended_positive, Tri_False},
                {f.extended_real, Tri_False},      {f.finite, Tri_False},
                {f.imaginary, Tri_False},          {f.infinite, Tri_True},
                {f.integer, Tri_False},            {f.irrational, Tri_False},
                {f.negative, Tri_False},           {f.noninteger, Tri_False},
                {f.nonnegative, Tri_False},        {f.nonpositive, Tri_False},
                {f.nonzero, Tri_False},            {f.odd, Tri_False},
                {f.positive, Tri_False},           {f.prime, Tri_False},
                {f.rational, Tri_False},           {f.real, Tri_False},
                {f.transcendental, Tri_False},     {f.zero, Tri_False}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_Add:
        case NodeKind_Mul:
        case NodeKind_And:
        case NodeKind_Or: {
            // operations.AssocOp / LatticeOp: `is_commutative = True`.
            const Seed seeds[] = {{f.commutative, Tri_True}};
            seed_list(kb, seeds, sizeof(seeds) / sizeof(seeds[0]));
            return;
        }
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_Not:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            return;
        case NodeKind_Pow: {
            // power.Pow.__new__ stores the flag on the instance:
            //     obj.is_commutative = (base.is_commutative and exp.is_commutative)
            const std::vector<ExprPtr>& args = expr.args();
            const Tri commutative =
                fuzzy_and(std::vector<Tri>{ask_fact(*args[0], f.commutative),
                                           ask_fact(*args[1], f.commutative)});
            if (commutative != Tri_Unknown) kb.deduce(f.commutative, commutative);
            return;
        }
    }
}

namespace {

// True when arg is a rational multiple of pi (including pi itself) and the
// other factors are exact numbers; matches `(arg/pi).is_rational` for the
// shapes produced by this slice.
bool arg_is_rational_pi(const ExprPtr& arg) {
    if (arg->is_Pi()) return true;
    if (!arg->is_Mul()) return false;
    int n_pi = 0;
    const std::vector<ExprPtr>& args = arg->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->is_Pi()) {
            ++n_pi;
        } else if (!args[i]->is_Rational()) {
            return false;
        }
    }
    return n_pi == 1;
}

// True when arg is a rational multiple of pi*I, matching
// `(arg/(pi*I)).is_rational` in exp._eval_is_algebraic.
bool arg_is_rational_pi_i(const ExprPtr& arg) {
    if (!arg->is_Mul()) return false;
    int n_pi = 0;
    int n_i = 0;
    const std::vector<ExprPtr>& args = arg->args();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->is_Pi()) {
            ++n_pi;
        } else if (args[i]->is_ImaginaryUnit()) {
            ++n_i;
        } else if (!args[i]->is_Rational()) {
            return false;
        }
    }
    return n_pi == 1 && n_i == 1;
}

Tri handler_exp_expr(const Basic& expr, int fact) {
    const FactIds& f = fact_ids();
    const ExprPtr& arg = expr.args()[0];
    if (fact == f.zero) {
        // exp class override: self.exp is S.NegativeInfinity -> False here.
        return Tri_False;
    }
    if (fact == f.finite) {
        if (ask_fact(*arg, f.finite) == Tri_True) return Tri_True;
        return Tri_Unknown;
    }
    if (fact == f.extended_real) {
        const Tri er = ask_fact(*arg, f.extended_real);
        if (er == Tri_True) return Tri_True;
        if (ask_fact(*arg, f.imaginary) == Tri_True) return Tri_False;
        return er;
    }
    if (fact == f.extended_positive) {
        if (ask_fact(*arg, f.extended_real) == Tri_True) return Tri_True;
        return Tri_Unknown;
    }
    if (fact == f.rational) {
        const Tri z = ask_fact(*arg, f.zero);
        if (z == Tri_True) return Tri_True;
        if (ask_fact(*arg, f.rational) == Tri_True && z == Tri_False) return Tri_False;
        return Tri_Unknown;
    }
    if (fact == f.algebraic) {
        if (arg_is_rational_pi_i(arg)) return Tri_True;
        if (ask_fact(*arg, f.zero) == Tri_False) {
            if (ask_fact(*arg, f.algebraic) == Tri_True) return Tri_False;
            if (arg_is_rational_pi(arg)) return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.complex) {
        if (ask_fact(*arg, f.complex) == Tri_True) return Tri_True;
        if (ask_fact(*arg, f.extended_negative) == Tri_True) return Tri_True;
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

Tri handler_log_expr(const Basic& expr, int fact) {
    const FactIds& f = fact_ids();
    const ExprPtr& arg = expr.args()[0];
    const ExprPtr shifted = Add::make(
        std::vector<ExprPtr>{negative_one(), arg});
    if (fact == f.rational) {
        const Tri z = ask_fact(*shifted, f.zero);
        if (z == Tri_True) return Tri_True;
        if (ask_fact(*arg, f.rational) == Tri_True && z == Tri_False) return Tri_False;
        return Tri_Unknown;
    }
    if (fact == f.algebraic) {
        if (ask_fact(*shifted, f.zero) == Tri_False &&
            ask_fact(*arg, f.algebraic) == Tri_True) {
            return Tri_False;
        }
        return Tri_Unknown;
    }
    if (fact == f.extended_real) {
        return ask_fact(*arg, f.extended_positive);
    }
    if (fact == f.complex) {
        if (ask_fact(*arg, f.complex) == Tri_True &&
            ask_fact(*arg, f.zero) == Tri_False) {
            return Tri_True;
        }
        return Tri_Unknown;
    }
    if (fact == f.finite) {
        if (ask_fact(*arg, f.finite) == Tri_True &&
            ask_fact(*arg, f.zero) == Tri_False) {
            return Tri_True;
        }
        return Tri_Unknown;
    }
    if (fact == f.extended_positive) {
        return ask_fact(*shifted, f.extended_positive);
    }
    if (fact == f.zero) {
        return ask_fact(*shifted, f.zero);
    }
    if (fact == f.extended_nonnegative) {
        return ask_fact(*shifted, f.extended_nonnegative);
    }
    return Tri_Unknown;
}

bool integer_nonnegative(const ExprPtr& x) {
    const FactIds& f = fact_ids();
    return ask_fact(*x, f.integer) == Tri_True &&
           ask_fact(*x, f.nonnegative) == Tri_True;
}

// Sign of Gamma(p/q) for rational p/q. Returns +1/-1 for finite nonzero
// values, 0 for poles, and 2 when no sign can be decided.
int gamma_sign_rational(const cpp_int& p, const cpp_int& q) {
    if (p > 0) return 1;
    if (p == 0) return 0;
    cpp_int rem = p % q;
    if (rem == 0) return 0;  // negative integer pole
    cpp_int flo = p / q - 1;  // trunc division rounds toward zero
    cpp_int n = -flo;
    return (n % 2 == 0) ? 1 : -1;
}

// Sign of Gamma(e) for a real numeric expression e; 0 for poles and 2 when
// unknown or complex.
int gamma_sign_expr(const ExprPtr& e) {
    const FactIds& f = fact_ids();
    if (e->is_Rational()) {
        const RatData& d = rat_data(e);
        return gamma_sign_rational(d.p, d.q);
    }
    if (ask_fact(*e, f.zero) == Tri_True) return 0;
    if (ask_fact(*e, f.extended_real) == Tri_False) return 2;
    if (ask_fact(*e, f.extended_positive) == Tri_True) return 1;
    if (ask_fact(*e, f.extended_negative) == Tri_True &&
        ask_fact(*e, f.integer) == Tri_True) {
        return 0;
    }
    return 2;
}

// Expression._eval_is_extended_positive_negative for a numeric unevaluated
// function node: +1 positive, -1 negative, 0 zero/infinite or non-real
// numeric whose evalf(2) has no significance (None upstream), 2 unknown.
Tri sign_fact_answer(int sign, int fact, const FactIds& f) {
    if (sign == 2) return Tri_Unknown;
    if (sign == 0) return Tri_False;
    if (sign == 1) return (fact == f.extended_positive) ? Tri_True : Tri_False;
    return (fact == f.extended_positive) ? Tri_False : Tri_True;
}

int factorial_numeric_sign(const ExprPtr& arg) {
    const FactIds& f = fact_ids();
    if (arg->is_Rational()) {
        const RatData& d = rat_data(arg);
        if (d.q == 1) return 2;
        return gamma_sign_rational(d.p + d.q, d.q);
    }
    if (ask_fact(*arg, f.extended_real) == Tri_False) return 2;
    if (ask_fact(*arg, f.extended_positive) == Tri_True) return 1;
    if (arg->is_Float()) {
        // Float factorial is auto-evaluated upstream, so this is a boundary.
        return 2;
    }
    return 2;
}

int rising_falling_numeric_sign(const ExprPtr& x, const ExprPtr& k, bool rising) {
    const FactIds& f = fact_ids();
    int s_den;
    int s_num;
    if (x->is_Rational() && k->is_Rational()) {
        const RatData& dx = rat_data(x);
        const RatData& dk = rat_data(k);
        cpp_int den = dx.q * dk.q;
        cpp_int num;
        if (rising) {
            // Gamma(x + k) / Gamma(x)
            num = dx.p * dk.q + dk.p * dx.q;
            s_den = gamma_sign_rational(dx.p, dx.q);
        } else {
            // Gamma(x - k + 1) / Gamma(x + 1)
            num = dx.p * dk.q - dk.p * dx.q + dx.q * dk.q;
            s_den = gamma_sign_rational(dx.p + dx.q, dx.q);
        }
        s_num = gamma_sign_rational(num, den);
    } else {
        if (ask_fact(*x, f.extended_real) == Tri_False ||
            ask_fact(*k, f.extended_real) == Tri_False) {
            return 2;
        }
        if (rising) {
            s_num = gamma_sign_expr(add(x, k));
            s_den = gamma_sign_expr(x);
        } else {
            s_num = gamma_sign_expr(add(sub(x, k), one()));
            s_den = gamma_sign_expr(add(x, one()));
        }
    }
    if (s_num == 2 || s_den == 2) return 2;
    if (s_num == 0 || s_den == 0) return 0;
    return s_num * s_den;
}

// sympy.functions.combinatorial.factorials.factorial._eval_is_*
Tri handler_factorial_expr(const Basic& expr, int fact) {
    const FactIds& f = fact_ids();
    const ExprPtr& x = expr.args()[0];
    if (fact == f.extended_positive || fact == f.extended_negative) {
        if (!expr_is_number(expr)) return Tri_Unknown;
        return sign_fact_answer(factorial_numeric_sign(x), fact, f);
    }
    if (fact == f.integer || fact == f.positive) {
        if (integer_nonnegative(x)) return Tri_True;
        return Tri_Unknown;
    }
    if (fact == f.even) {
        if (integer_nonnegative(x)) {
            return ask_fact(*sub(x, detail::make_int(2)), f.nonnegative);
        }
        return Tri_Unknown;
    }
    if (fact == f.composite) {
        if (integer_nonnegative(x)) {
            return ask_fact(*sub(x, detail::make_int(3)), f.nonnegative);
        }
        return Tri_Unknown;
    }
    if (fact == f.real) {
        if (ask_fact(*x, f.nonnegative) == Tri_True ||
            ask_fact(*x, f.noninteger) == Tri_True) {
            return Tri_True;
        }
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

// sympy.functions.combinatorial.factorials.subfactorial._eval_is_*
Tri handler_subfactorial_expr(const Basic& expr, int fact) {
    const FactIds& f = fact_ids();
    const ExprPtr& x = expr.args()[0];
    if (fact == f.integer || fact == f.nonnegative) {
        if (integer_nonnegative(x)) return Tri_True;
        return Tri_Unknown;
    }
    if (fact == f.even) {
        if (ask_fact(*x, f.odd) == Tri_True &&
            ask_fact(*x, f.nonnegative) == Tri_True) {
            return Tri_True;
        }
        return Tri_Unknown;
    }
    if (fact == f.odd) {
        if (ask_fact(*x, f.even) == Tri_True &&
            ask_fact(*x, f.nonnegative) == Tri_True) {
            return Tri_True;
        }
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

// sympy.functions.combinatorial.factorials.factorial2._eval_is_*
Tri handler_factorial2_expr(const Basic& expr, int fact) {
    const FactIds& f = fact_ids();
    const ExprPtr& n = expr.args()[0];
    if (fact == f.even) {
        if (ask_fact(*n, f.integer) == Tri_True) {
            if (ask_fact(*n, f.odd) == Tri_True) return Tri_False;
            if (ask_fact(*n, f.even) == Tri_True) {
                if (ask_fact(*n, f.positive) == Tri_True) return Tri_True;
                if (ask_fact(*n, f.zero) == Tri_True) return Tri_False;
            }
        }
        return Tri_Unknown;
    }
    if (fact == f.integer) {
        if (ask_fact(*n, f.integer) == Tri_True) {
            if (ask_fact(*add(n, one()), f.nonnegative) == Tri_True) {
                return Tri_True;
            }
            if (ask_fact(*n, f.odd) == Tri_True) {
                return ask_fact(*add(n, detail::make_int(3)), f.nonnegative);
            }
        }
        return Tri_Unknown;
    }
    if (fact == f.odd) {
        if (ask_fact(*n, f.odd) == Tri_True) {
            return ask_fact(*add(n, detail::make_int(3)), f.nonnegative);
        }
        if (ask_fact(*n, f.even) == Tri_True) {
            if (ask_fact(*n, f.positive) == Tri_True) return Tri_False;
            if (ask_fact(*n, f.zero) == Tri_True) return Tri_True;
        }
        return Tri_Unknown;
    }
    if (fact == f.positive) {
        if (ask_fact(*n, f.integer) == Tri_True) {
            if (ask_fact(*add(n, one()), f.nonnegative) == Tri_True) {
                return Tri_True;
            }
            if (ask_fact(*n, f.odd) == Tri_True) {
                return ask_fact(*div(add(n, one()), detail::make_int(2)), f.even);
            }
        }
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

// RisingFactorial / FallingFactorial share the same _eval_is_integer.
Tri handler_rising_falling_expr(const Basic& expr, int fact) {
    const FactIds& f = fact_ids();
    const ExprPtr& x = expr.args()[0];
    const ExprPtr& k = expr.args()[1];
    if (fact == f.extended_positive || fact == f.extended_negative) {
        if (!expr_is_number(expr)) return Tri_Unknown;
        const bool rising = expr.is_RisingFactorial();
        return sign_fact_answer(rising_falling_numeric_sign(x, k, rising),
                                fact, f);
    }
    if (fact != f.integer) return Tri_Unknown;
    std::vector<Tri> args;
    args.push_back(ask_fact(*x, f.integer));
    args.push_back(ask_fact(*k, f.integer));
    args.push_back(ask_fact(*k, f.nonnegative));
    return fuzzy_and(args);
}

// sympy.functions.combinatorial.factorials.binomial._eval_is_*
Tri handler_binomial_expr(const Basic& expr, int fact) {
    const FactIds& f = fact_ids();
    const ExprPtr& n = expr.args()[0];
    const ExprPtr& k = expr.args()[1];
    if (fact == f.integer) {
        if (ask_fact(*n, f.integer) == Tri_True &&
            ask_fact(*k, f.integer) == Tri_True) {
            return Tri_True;
        }
        if (ask_fact(*k, f.integer) == Tri_False) return Tri_False;
        return Tri_Unknown;
    }
    if (fact == f.nonnegative) {
        if (ask_fact(*n, f.integer) == Tri_True &&
            ask_fact(*k, f.integer) == Tri_True) {
            if (ask_fact(*n, f.nonnegative) == Tri_True ||
                ask_fact(*k, f.negative) == Tri_True ||
                ask_fact(*k, f.even) == Tri_True) {
                return Tri_True;
            }
            if (ask_fact(*k, f.even) == Tri_False) return Tri_False;
        }
        return Tri_Unknown;
    }
    return Tri_Unknown;
}

}  // namespace

Tri eval_handler(const Basic& expr, int fact) {
    switch (expr.kind()) {
        case NodeKind_Integer:
            if (fact == fact_ids().odd || fact == fact_ids().prime ||
                fact == fact_ids().composite) {
                return handler_integer(expr, fact);
            }
            return handler_number(expr, fact);
        case NodeKind_Rational:
            return handler_number(expr, fact);
        case NodeKind_Float:
            return handler_float(expr, fact);
        case NodeKind_Add:
            return handler_add(expr, fact);
        case NodeKind_Mul:
            return handler_mul(expr, fact);
        case NodeKind_Pow:
            return handler_pow(expr, fact);
        case NodeKind_Exp:
            return handler_exp_expr(expr, fact);
        case NodeKind_Log:
            return handler_log_expr(expr, fact);
        case NodeKind_Factorial:
            return handler_factorial_expr(expr, fact);
        case NodeKind_Subfactorial:
            return handler_subfactorial_expr(expr, fact);
        case NodeKind_Factorial2:
            return handler_factorial2_expr(expr, fact);
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
            return handler_rising_falling_expr(expr, fact);
        case NodeKind_Binomial:
            return handler_binomial_expr(expr, fact);
        case NodeKind_Exp1:
        case NodeKind_Pi:
        case NodeKind_ComplexInfinity:
        case NodeKind_Symbol:
        case NodeKind_ImaginaryUnit:
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Not:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            break;
    }
    return Tri_Unknown;
}

namespace {

// Cache slots hold -1 (absent), 0 (False), 1 (True) or 2 (None).
Tri cache_decode(signed char slot) {
    switch (slot) {
        case 0:
            return Tri_False;
        case 1:
            return Tri_True;
        default:
            return Tri_Unknown;
    }
}

Tri remember(signed char* cache, int fact, Tri value) {
    if (fact < Basic::kAssumptionSlots) {
        cache[fact] = (value == Tri_True) ? 1 : ((value == Tri_False) ? 0 : 2);
    }
    return value;
}

}  // namespace

const unsigned kMaxAskDepth = 512;
thread_local unsigned t_ask_depth = 0;

struct AskDepthGuard {
    AskDepthGuard() {
        if (t_ask_depth >= kMaxAskDepth) {
            throw BaseCoreError("assumptions: maximum recursion depth exceeded");
        }
        ++t_ask_depth;
    }
    ~AskDepthGuard() { --t_ask_depth; }
    AskDepthGuard(const AskDepthGuard&) = delete;
    AskDepthGuard& operator=(const AskDepthGuard&) = delete;
};

Tri ask_fact(const Basic& expr, int fact) {
    if (fact < 0 || fact >= kFactCount) return Tri_Unknown;
    AskDepthGuard depth_guard;

    // sympy memoizes every answer on the instance (`obj._assumptions`); without
    // that, nested handlers re-derive the same subtree facts exponentially.
    signed char* cache = expr.assumption_cache();
    if (fact < Basic::kAssumptionSlots && cache[fact] >= 0) {
        return cache_decode(cache[fact]);
    }

    FactKB kb;
    seed_kb(kb, expr);

    // sympy `_ask`: breadth first over the handler that answers `fact` and the
    // facts that could imply it.  Upstream shuffles the prerequisites; we walk
    // them in table order so results are reproducible.
    std::vector<int> queue;
    std::vector<char> queued(static_cast<std::size_t>(kFactCount), 0);
    queue.push_back(fact);
    queued[static_cast<std::size_t>(fact)] = 1;

    for (std::size_t i = 0; i < queue.size(); ++i) {
        const int current = queue[i];
        if (kb.has(current)) continue;

        const Tri value = eval_handler(expr, current);
        if (value != Tri_Unknown) kb.deduce(current, value);

        const Tri answered = kb.get(fact);
        if (answered != Tri_Unknown) return remember(cache, fact, answered);

        for (int k = kPrereqStart[current]; k < kPrereqStart[current + 1]; ++k) {
            const int prereq = kPrereqData[k];
            if (queued[static_cast<std::size_t>(prereq)] != 0) continue;
            queued[static_cast<std::size_t>(prereq)] = 1;
            queue.push_back(prereq);
        }
    }

    if (kb.has(fact)) return remember(cache, fact, kb.get(fact));
    kb.tell(fact, Tri_Unknown);
    return remember(cache, fact, Tri_Unknown);
}

}  // namespace detail

bool expr_is_number(const Basic& expr) {
    // sympy Expr.is_number: `all(obj.is_number for obj in self.args)`, with
    // Number/ImaginaryUnit overriding the flag to True and Atom leaving it
    // False.
    switch (expr.kind()) {
        case NodeKind_Symbol:
        case NodeKind_BooleanTrue:
        case NodeKind_BooleanFalse:
        case NodeKind_And:
        case NodeKind_Or:
        case NodeKind_Not:
        case NodeKind_Xor:
        case NodeKind_Implies:
        case NodeKind_Equivalent:
        case NodeKind_ITE:
        case NodeKind_FiniteSet:
        case NodeKind_Interval:
        case NodeKind_Union:
        case NodeKind_Intersection:
        case NodeKind_Complement:
        case NodeKind_EmptySet:
        case NodeKind_UniversalSet:
            return false;
        case NodeKind_Integer:
        case NodeKind_Rational:
        case NodeKind_Float:
        case NodeKind_ImaginaryUnit:
        case NodeKind_Exp1:
        case NodeKind_Pi:
        case NodeKind_ComplexInfinity:
            return true;
        case NodeKind_Exp:
        case NodeKind_Log:
        case NodeKind_Factorial:
        case NodeKind_Subfactorial:
        case NodeKind_Factorial2:
        case NodeKind_RisingFactorial:
        case NodeKind_FallingFactorial:
        case NodeKind_Binomial:
        case NodeKind_Add:
        case NodeKind_Mul:
        case NodeKind_Pow: {
            const std::vector<ExprPtr>& args = expr.args();
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (!expr_is_number(*args[i])) return false;
            }
            return true;
        }
    }
    return false;
}

const std::vector<std::string>& fact_names() {
    static const std::vector<std::string> names([]() {
        std::vector<std::string> out;
        for (int i = 0; i < detail::kFactCount; ++i) {
            out.push_back(detail::kFactNames[i]);
        }
        return out;
    }());
    return names;
}

bool is_known_fact(const std::string& fact) {
    // `number` is not stored in the fact table (SymPy computes `is_number`
    // structurally), but it is part of the public assumption surface.
    if (fact == "number") return true;
    return detail::fact_id(fact) >= 0;
}

Tri ask(const Basic& expr, const std::string& fact) {
    if (fact == "number") return expr_is_number(expr) ? Tri_True : Tri_False;
    const int id = detail::fact_id(fact);
    if (id < 0) return Tri_Unknown;
    return detail::ask_fact(expr, id);
}

Tri ask(const ExprPtr& expr, const std::string& fact) {
    if (!expr) return Tri_Unknown;
    return ask(*expr, fact);
}

std::map<std::string, Tri> known_assumptions(const ExprPtr& expr) {
    std::map<std::string, Tri> out;
    if (!expr) return out;
    const std::vector<std::string>& names = fact_names();
    for (std::size_t i = 0; i < names.size(); ++i) {
        const Tri value = ask(*expr, names[i]);
        if (value != Tri_Unknown) out[names[i]] = value;
    }
    return out;
}

}  // namespace symcpp
