using System;
using System.Runtime.InteropServices;

namespace SymCpp
{
    internal static class Native
    {
        private const string Library = "symcpp_c";
        private const CallingConvention Cdecl = CallingConvention.Cdecl;

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_last_status();

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_status_message(int status);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern void sym_expr_free(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern void sym_string_free(IntPtr text);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_symbol([MarshalAs(UnmanagedType.LPUTF8Str)] string name);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_integer(long value);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_rational(long p, long q);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_imaginary_unit();

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_exp1();

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_pi();

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_zoo();

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_exp(IntPtr arg);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_log(IntPtr arg);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_factorial(IntPtr n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_subfactorial(IntPtr arg);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_factorial2(IntPtr arg);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_rising_factorial(IntPtr x, IntPtr k);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_falling_factorial(IntPtr x, IntPtr k);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_binomial(IntPtr n, IntPtr k);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_add(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_mul(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_pow(IntPtr baseExpr, IntPtr expExpr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_evalf(IntPtr expr, int n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand_with_options(IntPtr expr, IntPtr options);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand_mul(IntPtr expr, int deep);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand_multinomial(IntPtr expr, int deep);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand_log(IntPtr expr, int deep, int force, int factor);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand_power_base(IntPtr expr, int deep, int force);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand_power_exp(IntPtr expr, int deep);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_expand_func(IntPtr expr, int deep);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_sympify([MarshalAs(UnmanagedType.LPUTF8Str)] string text);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_parse_expr([MarshalAs(UnmanagedType.LPUTF8Str)] string text);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_parse_expr_ex([MarshalAs(UnmanagedType.LPUTF8Str)] string text, uint flags);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_assumption(IntPtr expr, [MarshalAs(UnmanagedType.LPUTF8Str)] string fact);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_str(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_srepr(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_latex(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_boolean_true();

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_boolean_false();

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_as_boolean(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_not(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_and(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_or(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_xor(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_nand(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_nor(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_xnor(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_exclusive(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_implies(IntPtr a, IntPtr b);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_equivalent(IntPtr args, UIntPtr nargs);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_ite(IntPtr condition, IntPtr trueBranch, IntPtr falseBranch);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_is_literal(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_is_nnf(IntPtr expr, int simplify);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_is_cnf(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_is_dnf(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_is_anf(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_to_nnf(IntPtr expr, int simplify, [MarshalAs(UnmanagedType.LPUTF8Str)] string form);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_to_cnf(IntPtr expr, int simplify, int force);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_to_dnf(IntPtr expr, int simplify, int force);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_to_anf(IntPtr expr, int deep);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_eliminate_implications(IntPtr expr, [MarshalAs(UnmanagedType.LPUTF8Str)] string form);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern IntPtr sym_simplify_logic(IntPtr expr, [MarshalAs(UnmanagedType.LPUTF8Str)] string form, int deep, int force, IntPtr dontcareOrNull);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_gateinputcount(IntPtr expr);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_prime(long n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_primepi(long n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_nextprime(long n, long ith);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_prevprime(long n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_primorial(long n, int nth);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_ntheory_isprime(long n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_factorint(long n, IntPtr outPrimes, IntPtr outExponents, UIntPtr capacity);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_divisors(long n, IntPtr outValues, UIntPtr capacity);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_totient(long n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_mobius(long n);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_symmetric_residue(long a, long m);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_ntheory_crt(IntPtr moduli, IntPtr residues, UIntPtr n, int symmetric, int check, out long outResidue, out long outModulus);

        // NOTE: unlike crt(), the C ABI takes residues before moduli.
        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern int sym_ntheory_solve_congruence(IntPtr residues, IntPtr moduli, UIntPtr n, int symmetric, out long outResidue, out long outModulus);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_legendre_symbol(long a, long p);

        [DllImport(Library, CallingConvention = Cdecl, ExactSpelling = true)]
        internal static extern long sym_ntheory_jacobi_symbol(long m, long n);
    }
}
