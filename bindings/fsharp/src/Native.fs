namespace SymCppNative

module internal Native =
    open System
    open System.Runtime.InteropServices

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_last_status()

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_status_message(int status)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern void sym_expr_free(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern void sym_string_free(IntPtr text)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_symbol(IntPtr name)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_integer(int64 value)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_rational(int64 p, int64 q)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_imaginary_unit()

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_exp1()

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_pi()

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_zoo()

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_exp(IntPtr arg)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_log(IntPtr arg)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_factorial(IntPtr n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_subfactorial(IntPtr arg)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_factorial2(IntPtr arg)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_rising_factorial(IntPtr x, IntPtr k)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_falling_factorial(IntPtr x, IntPtr k)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_binomial(IntPtr n, IntPtr k)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_add(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_mul(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_pow(IntPtr baseExpr, IntPtr expExpr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_evalf(IntPtr expr, int n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand_with_options(IntPtr expr, IntPtr options)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand_mul(IntPtr expr, int deep)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand_multinomial(IntPtr expr, int deep)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand_log(IntPtr expr, int deep, int force, int factor)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand_power_base(IntPtr expr, int deep, int force)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand_power_exp(IntPtr expr, int deep)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_expand_func(IntPtr expr, int deep)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_sympify(IntPtr text)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_parse_expr(IntPtr text)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_parse_expr_ex(IntPtr text, uint32 flags)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_assumption(IntPtr expr, IntPtr fact)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_str(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_srepr(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_latex(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_boolean_true()

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_boolean_false()

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_as_boolean(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_not(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_and(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_or(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_xor(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_nand(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_nor(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_xnor(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_exclusive(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_implies(IntPtr a, IntPtr b)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_equivalent(IntPtr args, UIntPtr nargs)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_ite(IntPtr condition, IntPtr trueBranch, IntPtr falseBranch)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_is_literal(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_is_nnf(IntPtr expr, int simplify)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_is_cnf(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_is_dnf(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_is_anf(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_to_nnf(IntPtr expr, int simplify, IntPtr form)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_to_cnf(IntPtr expr, int simplify, int force)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_to_dnf(IntPtr expr, int simplify, int force)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_to_anf(IntPtr expr, int deep)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_eliminate_implications(IntPtr expr, IntPtr form)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern IntPtr sym_simplify_logic(IntPtr expr, IntPtr form, int deep, int force, IntPtr dontcareOrNull)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_gateinputcount(IntPtr expr)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_prime(int64 n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_primepi(int64 n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_nextprime(int64 n, int64 ith)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_prevprime(int64 n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_primorial(int64 n, int nth)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_ntheory_isprime(int64 n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_factorint(int64 n, IntPtr outPrimes, IntPtr outExponents, UIntPtr capacity)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_divisors(int64 n, IntPtr outValues, UIntPtr capacity)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_totient(int64 n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_mobius(int64 n)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_symmetric_residue(int64 a, int64 m)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_ntheory_crt(IntPtr moduli, IntPtr residues, UIntPtr n, int symmetric, int check, IntPtr outResidue, IntPtr outModulus)

    // NOTE: unlike crt(), the C ABI takes residues before moduli.
    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int sym_ntheory_solve_congruence(IntPtr residues, IntPtr moduli, UIntPtr n, int symmetric, IntPtr outResidue, IntPtr outModulus)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_legendre_symbol(int64 a, int64 p)

    [<DllImport("symcpp_c", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)>]
    extern int64 sym_ntheory_jacobi_symbol(int64 m, int64 n)
