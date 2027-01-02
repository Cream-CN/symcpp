using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace SymCpp
{
    /// <summary>Managed wrapper around the SymC++ C ABI (libsymcpp_c).</summary>
    public static class Sym
    {
        private static Expr Nary(Expr[] exprs, Func<IntPtr, UIntPtr, IntPtr> call)
        {
            if (exprs == null)
            {
                throw new SymError(SymStatus.InvalidArgument, "argument array is null");
            }
            if (exprs.Length == 0)
            {
                return Core.WrapExpr(call(IntPtr.Zero, UIntPtr.Zero));
            }
            IntPtr[] raw = new IntPtr[exprs.Length];
            for (int i = 0; i < exprs.Length; ++i)
            {
                raw[i] = Core.Handle(exprs[i]);
            }
            GCHandle pin = GCHandle.Alloc(raw, GCHandleType.Pinned);
            try
            {
                return Core.WrapExpr(call(pin.AddrOfPinnedObject(), (UIntPtr)raw.Length));
            }
            finally
            {
                pin.Free();
            }
        }

        // ---------- constructors and arithmetic ----------

        public static Expr Symbol(string name)
        {
            return Core.WrapExpr(Native.sym_symbol(name));
        }

        public static Expr Integer(long value)
        {
            return Core.WrapExpr(Native.sym_integer(value));
        }

        public static Expr Rational(long numerator, long denominator)
        {
            return Core.WrapExpr(Native.sym_rational(numerator, denominator));
        }

        public static Expr ImaginaryUnit()
        {
            return Core.WrapExpr(Native.sym_imaginary_unit());
        }

        public static Expr Exp1()
        {
            return Core.WrapExpr(Native.sym_exp1());
        }

        public static Expr Pi()
        {
            return Core.WrapExpr(Native.sym_pi());
        }

        public static Expr Zoo()
        {
            return Core.WrapExpr(Native.sym_zoo());
        }

        public static Expr Exp(Expr arg)
        {
            return Core.WrapExpr(Native.sym_exp(Core.Handle(arg)));
        }

        public static Expr Log(Expr arg)
        {
            return Core.WrapExpr(Native.sym_log(Core.Handle(arg)));
        }

        public static Expr Factorial(Expr n)
        {
            return Core.WrapExpr(Native.sym_factorial(Core.Handle(n)));
        }

        public static Expr Subfactorial(Expr arg)
        {
            return Core.WrapExpr(Native.sym_subfactorial(Core.Handle(arg)));
        }

        public static Expr Factorial2(Expr arg)
        {
            return Core.WrapExpr(Native.sym_factorial2(Core.Handle(arg)));
        }

        public static Expr RisingFactorial(Expr x, Expr k)
        {
            return Core.WrapExpr(Native.sym_rising_factorial(Core.Handle(x), Core.Handle(k)));
        }

        public static Expr FallingFactorial(Expr x, Expr k)
        {
            return Core.WrapExpr(Native.sym_falling_factorial(Core.Handle(x), Core.Handle(k)));
        }

        public static Expr Binomial(Expr n, Expr k)
        {
            return Core.WrapExpr(Native.sym_binomial(Core.Handle(n), Core.Handle(k)));
        }

        public static Expr Add(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_add(args, n));
        }

        public static Expr Mul(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_mul(args, n));
        }

        public static Expr Pow(Expr baseExpr, Expr expExpr)
        {
            return Core.WrapExpr(Native.sym_pow(Core.Handle(baseExpr), Core.Handle(expExpr)));
        }

        public static Expr Neg(Expr expr)
        {
            using (Expr negOne = Integer(-1))
            {
                return Mul(negOne, expr);
            }
        }

        public static Expr Sub(Expr a, Expr b)
        {
            using (Expr negB = Neg(b))
            {
                return Add(a, negB);
            }
        }

        public static Expr Divide(Expr a, Expr b)
        {
            using (Expr negOne = Integer(-1))
            using (Expr inverse = Pow(b, negOne))
            {
                return Mul(a, inverse);
            }
        }

        // ---------- parsing, printing, evaluation ----------

        public static string ToStr(Expr expr)
        {
            return Core.TakeString(Native.sym_str(Core.Handle(expr)));
        }

        public static string ToSRepr(Expr expr)
        {
            return Core.TakeString(Native.sym_srepr(Core.Handle(expr)));
        }

        public static string ToLaTeX(Expr expr)
        {
            return Core.TakeString(Native.sym_latex(Core.Handle(expr)));
        }

        public static Expr Sympify(string text)
        {
            return Core.WrapExpr(Native.sym_sympify(text));
        }

        public static Expr ParseExpr(string text)
        {
            return Core.WrapExpr(Native.sym_parse_expr(text));
        }

        public static Expr ParseExprEx(string text, ParseFlags flags = ParseFlags.None)
        {
            return Core.WrapExpr(Native.sym_parse_expr_ex(text, (uint)flags));
        }

        public static Expr Evalf(Expr expr, int digits = 15)
        {
            return Core.WrapExpr(Native.sym_evalf(Core.Handle(expr), digits));
        }

        // ---------- expansion ----------

        public static ExpandOptions DefaultExpandOptions()
        {
            return new ExpandOptions();
        }

        public static ExpandOptions WithModulus(ExpandOptions options, long modulus)
        {
            if (options == null)
            {
                throw new SymError(SymStatus.InvalidArgument, "options is null");
            }
            ExpandOptions copy = options.Clone();
            copy.HasModulus = true;
            copy.Modulus = modulus;
            return copy;
        }

        public static Expr Expand(Expr expr)
        {
            return Core.WrapExpr(Native.sym_expand(Core.Handle(expr)));
        }

        public static Expr ExpandWithOptions(Expr expr, ExpandOptions options = null)
        {
            if (options == null)
            {
                options = new ExpandOptions();
            }
            SymExpandOptionsRaw raw = new SymExpandOptionsRaw
            {
                Deep = Core.Flag(options.Deep),
                PowerBase = Core.Flag(options.PowerBase),
                PowerExp = Core.Flag(options.PowerExp),
                Mul = Core.Flag(options.Mul),
                Log = Core.Flag(options.Log),
                Multinomial = Core.Flag(options.Multinomial),
                Basic = Core.Flag(options.Basic),
                Func = Core.Flag(options.Func),
                Force = Core.Flag(options.Force),
                Factor = Core.Flag(options.Factor),
                Exact = Core.Flag(options.Exact),
                Frac = Core.Flag(options.Frac),
                Numer = Core.Flag(options.Numer),
                Denom = Core.Flag(options.Denom),
                HasModulus = Core.Flag(options.HasModulus),
                Modulus = options.Modulus,
            };
            int size = Marshal.SizeOf(typeof(SymExpandOptionsRaw));
            IntPtr p = Marshal.AllocHGlobal(size);
            try
            {
                Marshal.StructureToPtr((object)raw, p, false);
                return Core.WrapExpr(Native.sym_expand_with_options(Core.Handle(expr), p));
            }
            finally
            {
                Marshal.FreeHGlobal(p);
            }
        }

        public static Expr ExpandMul(Expr expr, bool deep = true)
        {
            return Core.WrapExpr(Native.sym_expand_mul(Core.Handle(expr), Core.Flag(deep)));
        }

        public static Expr ExpandMultinomial(Expr expr, bool deep = true)
        {
            return Core.WrapExpr(Native.sym_expand_multinomial(Core.Handle(expr), Core.Flag(deep)));
        }

        public static Expr ExpandLog(Expr expr, bool deep = true, bool force = false, bool factor = false)
        {
            return Core.WrapExpr(Native.sym_expand_log(Core.Handle(expr), Core.Flag(deep), Core.Flag(force), Core.Flag(factor)));
        }

        public static Expr ExpandPowerBase(Expr expr, bool deep = true, bool force = false)
        {
            return Core.WrapExpr(Native.sym_expand_power_base(Core.Handle(expr), Core.Flag(deep), Core.Flag(force)));
        }

        public static Expr ExpandPowerExp(Expr expr, bool deep = true)
        {
            return Core.WrapExpr(Native.sym_expand_power_exp(Core.Handle(expr), Core.Flag(deep)));
        }

        public static Expr ExpandFunc(Expr expr, bool deep = true)
        {
            return Core.WrapExpr(Native.sym_expand_func(Core.Handle(expr), Core.Flag(deep)));
        }

        // ---------- assumptions ----------

        public static TriState Assumption(Expr expr, string fact)
        {
            int result = Native.sym_assumption(Core.Handle(expr), fact);
            Core.CheckStatus();
            if (result == 1)
            {
                return TriState.Yes;
            }
            if (result == 0)
            {
                return TriState.No;
            }
            if (result == -1)
            {
                return TriState.Unknown;
            }
            throw new SymError(SymStatus.Internal, "unexpected assumption result: " + result);
        }

        // ---------- boolean logic ----------

        public static Expr BooleanTrue()
        {
            return Core.WrapExpr(Native.sym_boolean_true());
        }

        public static Expr BooleanFalse()
        {
            return Core.WrapExpr(Native.sym_boolean_false());
        }

        public static Expr AsBoolean(Expr expr)
        {
            return Core.WrapExpr(Native.sym_as_boolean(Core.Handle(expr)));
        }

        public static Expr LogicalNot(Expr expr)
        {
            return Core.WrapExpr(Native.sym_not(Core.Handle(expr)));
        }

        public static Expr LogicalAnd(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_and(args, n));
        }

        public static Expr LogicalOr(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_or(args, n));
        }

        public static Expr LogicalXor(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_xor(args, n));
        }

        public static Expr LogicalNand(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_nand(args, n));
        }

        public static Expr LogicalNor(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_nor(args, n));
        }

        public static Expr LogicalXnor(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_xnor(args, n));
        }

        public static Expr LogicalExclusive(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_exclusive(args, n));
        }

        public static Expr Implies(Expr a, Expr b)
        {
            return Core.WrapExpr(Native.sym_implies(Core.Handle(a), Core.Handle(b)));
        }

        public static Expr Equivalent(params Expr[] exprs)
        {
            return Nary(exprs, (args, n) => Native.sym_equivalent(args, n));
        }

        public static Expr Ite(Expr condition, Expr trueBranch, Expr falseBranch)
        {
            return Core.WrapExpr(Native.sym_ite(Core.Handle(condition), Core.Handle(trueBranch), Core.Handle(falseBranch)));
        }

        public static bool IsLiteral(Expr expr)
        {
            return Core.BoolFromC(Native.sym_is_literal(Core.Handle(expr)));
        }

        public static bool IsNNF(Expr expr, bool simplify = true)
        {
            return Core.BoolFromC(Native.sym_is_nnf(Core.Handle(expr), Core.Flag(simplify)));
        }

        public static bool IsCNF(Expr expr)
        {
            return Core.BoolFromC(Native.sym_is_cnf(Core.Handle(expr)));
        }

        public static bool IsDNF(Expr expr)
        {
            return Core.BoolFromC(Native.sym_is_dnf(Core.Handle(expr)));
        }

        public static bool IsANF(Expr expr)
        {
            return Core.BoolFromC(Native.sym_is_anf(Core.Handle(expr)));
        }

        public static Expr ToNNF(Expr expr, bool simplify = true, string form = null)
        {
            return Core.WrapExpr(Native.sym_to_nnf(Core.Handle(expr), Core.Flag(simplify), form));
        }

        public static Expr ToCNF(Expr expr, bool simplify = false, bool force = false)
        {
            return Core.WrapExpr(Native.sym_to_cnf(Core.Handle(expr), Core.Flag(simplify), Core.Flag(force)));
        }

        public static Expr ToDNF(Expr expr, bool simplify = false, bool force = false)
        {
            return Core.WrapExpr(Native.sym_to_dnf(Core.Handle(expr), Core.Flag(simplify), Core.Flag(force)));
        }

        public static Expr ToANF(Expr expr, bool deep = true)
        {
            return Core.WrapExpr(Native.sym_to_anf(Core.Handle(expr), Core.Flag(deep)));
        }

        public static Expr EliminateImplications(Expr expr, string form = null)
        {
            return Core.WrapExpr(Native.sym_eliminate_implications(Core.Handle(expr), form));
        }

        public static Expr SimplifyLogic(Expr expr, string form = null, bool deep = true, bool force = false, Expr dontcare = null)
        {
            IntPtr dontcarePtr = dontcare == null ? IntPtr.Zero : Core.Handle(dontcare);
            return Core.WrapExpr(Native.sym_simplify_logic(Core.Handle(expr), form, Core.Flag(deep), Core.Flag(force), dontcarePtr));
        }

        public static long GateInputCount(Expr expr)
        {
            return Core.NumberFromC(Native.sym_gateinputcount(Core.Handle(expr)));
        }

        // ---------- number theory ----------

        public static long Prime(long n)
        {
            return Core.NumberFromC(Native.sym_ntheory_prime(n));
        }

        public static long PrimePi(long n)
        {
            return Core.NumberFromC(Native.sym_ntheory_primepi(n));
        }

        public static long NextPrime(long n, long ith = 1)
        {
            return Core.NumberFromC(Native.sym_ntheory_nextprime(n, ith));
        }

        public static long PrevPrime(long n)
        {
            return Core.NumberFromC(Native.sym_ntheory_prevprime(n));
        }

        public static long Primorial(long n, bool nth = true)
        {
            return Core.NumberFromC(Native.sym_ntheory_primorial(n, Core.Flag(nth)));
        }

        public static bool IsPrime(long n)
        {
            return Core.BoolFromC(Native.sym_ntheory_isprime(n));
        }

        public static Factor[] FactorInt(long n)
        {
            long count = Native.sym_ntheory_factorint(n, IntPtr.Zero, IntPtr.Zero, UIntPtr.Zero);
            Core.CheckStatus();
            if (count < 0)
            {
                throw new SymError(SymStatus.InvalidArgument, "factorint failed");
            }
            if (count == 0)
            {
                return new Factor[0];
            }
            int capacity = checked((int)count);
            long[] primes = new long[capacity];
            long[] exponents = new long[capacity];
            GCHandle pPin = default(GCHandle);
            GCHandle ePin = default(GCHandle);
            try
            {
                pPin = GCHandle.Alloc(primes, GCHandleType.Pinned);
                ePin = GCHandle.Alloc(exponents, GCHandleType.Pinned);
                long written = Native.sym_ntheory_factorint(n, pPin.AddrOfPinnedObject(), ePin.AddrOfPinnedObject(), (UIntPtr)capacity);
                Core.CheckStatus();
                if (written < 0)
                {
                    throw new SymError(SymStatus.InvalidArgument, "factorint failed");
                }
                int length = checked((int)written);
                Factor[] result = new Factor[length];
                for (int i = 0; i < length; ++i)
                {
                    result[i] = new Factor(primes[i], exponents[i]);
                }
                return result;
            }
            finally
            {
                if (pPin.IsAllocated)
                {
                    pPin.Free();
                }
                if (ePin.IsAllocated)
                {
                    ePin.Free();
                }
            }
        }

        public static long[] Divisors(long n)
        {
            long count = Native.sym_ntheory_divisors(n, IntPtr.Zero, UIntPtr.Zero);
            Core.CheckStatus();
            if (count < 0)
            {
                throw new SymError(SymStatus.InvalidArgument, "divisors failed");
            }
            if (count == 0)
            {
                return new long[0];
            }
            int capacity = checked((int)count);
            long[] values = new long[capacity];
            GCHandle pin = GCHandle.Alloc(values, GCHandleType.Pinned);
            try
            {
                long written = Native.sym_ntheory_divisors(n, pin.AddrOfPinnedObject(), (UIntPtr)capacity);
                Core.CheckStatus();
                if (written < 0)
                {
                    throw new SymError(SymStatus.InvalidArgument, "divisors failed");
                }
                int length = checked((int)written);
                if (length == capacity)
                {
                    return values;
                }
                long[] result = new long[length];
                Array.Copy(values, result, length);
                return result;
            }
            finally
            {
                pin.Free();
            }
        }

        public static long Totient(long n)
        {
            return Core.NumberFromC(Native.sym_ntheory_totient(n));
        }

        public static long Mobius(long n)
        {
            return Core.NumberFromC(Native.sym_ntheory_mobius(n));
        }

        public static long SymmetricResidue(long a, long m)
        {
            return Core.NumberFromC(Native.sym_ntheory_symmetric_residue(a, m));
        }

        public static CrtResult Crt(long[] moduli, long[] residues, bool symmetric = false, bool check = true)
        {
            if (moduli == null || residues == null)
            {
                throw new SymError(SymStatus.InvalidArgument, "moduli and residues must not be null");
            }
            if (moduli.Length != residues.Length)
            {
                throw new SymError(SymStatus.InvalidArgument, "moduli and residues must have the same length");
            }
            IntPtr moduliPtr = IntPtr.Zero;
            IntPtr residuesPtr = IntPtr.Zero;
            GCHandle mPin = default(GCHandle);
            GCHandle rPin = default(GCHandle);
            try
            {
                if (moduli.Length > 0)
                {
                    mPin = GCHandle.Alloc(moduli, GCHandleType.Pinned);
                    rPin = GCHandle.Alloc(residues, GCHandleType.Pinned);
                    moduliPtr = mPin.AddrOfPinnedObject();
                    residuesPtr = rPin.AddrOfPinnedObject();
                }
                long residue;
                long modulus;
                int found = Native.sym_ntheory_crt(
                    moduliPtr,
                    residuesPtr,
                    (UIntPtr)moduli.Length,
                    Core.Flag(symmetric),
                    Core.Flag(check),
                    out residue,
                    out modulus);
                Core.CheckStatus();
                if (found < 0)
                {
                    throw new SymError(SymStatus.InvalidArgument, "crt failed");
                }
                CrtResult result = new CrtResult();
                result.Found = found != 0;
                result.Residue = found != 0 ? residue : 0;
                result.Modulus = found != 0 ? modulus : 0;
                return result;
            }
            finally
            {
                if (mPin.IsAllocated)
                {
                    mPin.Free();
                }
                if (rPin.IsAllocated)
                {
                    rPin.Free();
                }
            }
        }

        /// <summary>
        /// Solve a system of congruences. Unlike <see cref="Crt"/>, the C ABI
        /// argument order is residues first, then moduli, and there is no
        /// <c>check</c> flag: inconsistent systems return <c>Found=false</c>,
        /// while an empty system is a C ABI domain error.
        /// </summary>
        public static CrtResult SolveCongruence(long[] residues, long[] moduli, bool symmetric = false)
        {
            if (residues == null || moduli == null)
            {
                throw new SymError(SymStatus.InvalidArgument, "residues and moduli must not be null");
            }
            if (residues.Length != moduli.Length)
            {
                throw new SymError(SymStatus.InvalidArgument, "residues and moduli must have the same length");
            }
            IntPtr residuesPtr = IntPtr.Zero;
            IntPtr moduliPtr = IntPtr.Zero;
            GCHandle rPin = default(GCHandle);
            GCHandle mPin = default(GCHandle);
            try
            {
                if (residues.Length > 0)
                {
                    rPin = GCHandle.Alloc(residues, GCHandleType.Pinned);
                    mPin = GCHandle.Alloc(moduli, GCHandleType.Pinned);
                    residuesPtr = rPin.AddrOfPinnedObject();
                    moduliPtr = mPin.AddrOfPinnedObject();
                }
                long residue;
                long modulus;
                int found = Native.sym_ntheory_solve_congruence(
                    residuesPtr,
                    moduliPtr,
                    (UIntPtr)residues.Length,
                    Core.Flag(symmetric),
                    out residue,
                    out modulus);
                Core.CheckStatus();
                if (found < 0)
                {
                    throw new SymError(SymStatus.InvalidArgument, "solve_congruence failed");
                }
                CrtResult result = new CrtResult();
                result.Found = found != 0;
                result.Residue = found != 0 ? residue : 0;
                result.Modulus = found != 0 ? modulus : 0;
                return result;
            }
            finally
            {
                if (rPin.IsAllocated)
                {
                    rPin.Free();
                }
                if (mPin.IsAllocated)
                {
                    mPin.Free();
                }
            }
        }

        public static long LegendreSymbol(long a, long p)
        {
            return Core.NumberFromC(Native.sym_ntheory_legendre_symbol(a, p));
        }

        public static long JacobiSymbol(long m, long n)
        {
            return Core.NumberFromC(Native.sym_ntheory_jacobi_symbol(m, n));
        }
    }
}
