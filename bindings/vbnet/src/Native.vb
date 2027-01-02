Imports System
Imports System.Runtime.InteropServices

Friend Module Native
    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_last_status() As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_status_message(ByVal status As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Sub sym_expr_free(ByVal expr As IntPtr)
    End Sub

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Sub sym_string_free(ByVal text As IntPtr)
    End Sub

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_symbol(<MarshalAs(UnmanagedType.LPUTF8Str)> ByVal name As String) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_integer(ByVal value As Long) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_rational(ByVal p As Long, ByVal q As Long) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_imaginary_unit() As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_exp1() As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_pi() As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_zoo() As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_exp(ByVal arg As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_log(ByVal arg As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_factorial(ByVal n As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_subfactorial(ByVal arg As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_factorial2(ByVal arg As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_rising_factorial(ByVal x As IntPtr, ByVal k As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_falling_factorial(ByVal x As IntPtr, ByVal k As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_binomial(ByVal n As IntPtr, ByVal k As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_add(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_mul(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_pow(ByVal baseExpr As IntPtr, ByVal expExpr As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_evalf(ByVal expr As IntPtr, ByVal n As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand(ByVal expr As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand_with_options(ByVal expr As IntPtr, ByVal options As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand_mul(ByVal expr As IntPtr, ByVal deep As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand_multinomial(ByVal expr As IntPtr, ByVal deep As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand_log(ByVal expr As IntPtr, ByVal deep As Integer, ByVal force As Integer, ByVal factor As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand_power_base(ByVal expr As IntPtr, ByVal deep As Integer, ByVal force As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand_power_exp(ByVal expr As IntPtr, ByVal deep As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_expand_func(ByVal expr As IntPtr, ByVal deep As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_sympify(<MarshalAs(UnmanagedType.LPUTF8Str)> ByVal text As String) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_parse_expr(<MarshalAs(UnmanagedType.LPUTF8Str)> ByVal text As String) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_parse_expr_ex(<MarshalAs(UnmanagedType.LPUTF8Str)> ByVal text As String, ByVal flags As UInteger) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_assumption(ByVal expr As IntPtr, <MarshalAs(UnmanagedType.LPUTF8Str)> ByVal fact As String) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_str(ByVal expr As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_srepr(ByVal expr As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_latex(ByVal expr As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_boolean_true() As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_boolean_false() As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_as_boolean(ByVal expr As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_not(ByVal expr As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_and(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_or(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_xor(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_nand(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_nor(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_xnor(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_exclusive(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_implies(ByVal a As IntPtr, ByVal b As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_equivalent(ByVal args As IntPtr, ByVal nargs As UIntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ite(ByVal condition As IntPtr, ByVal trueBranch As IntPtr, ByVal falseBranch As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_is_literal(ByVal expr As IntPtr) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_is_nnf(ByVal expr As IntPtr, ByVal simplify As Integer) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_is_cnf(ByVal expr As IntPtr) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_is_dnf(ByVal expr As IntPtr) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_is_anf(ByVal expr As IntPtr) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_to_nnf(ByVal expr As IntPtr, ByVal simplify As Integer, <MarshalAs(UnmanagedType.LPUTF8Str)> ByVal form As String) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_to_cnf(ByVal expr As IntPtr, ByVal simplify As Integer, ByVal force As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_to_dnf(ByVal expr As IntPtr, ByVal simplify As Integer, ByVal force As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_to_anf(ByVal expr As IntPtr, ByVal deep As Integer) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_eliminate_implications(ByVal expr As IntPtr, <MarshalAs(UnmanagedType.LPUTF8Str)> ByVal form As String) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_simplify_logic(ByVal expr As IntPtr, <MarshalAs(UnmanagedType.LPUTF8Str)> ByVal form As String, ByVal deep As Integer, ByVal force As Integer, ByVal dontcareOrNull As IntPtr) As IntPtr
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_gateinputcount(ByVal expr As IntPtr) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_prime(ByVal n As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_primepi(ByVal n As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_nextprime(ByVal n As Long, ByVal ith As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_prevprime(ByVal n As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_primorial(ByVal n As Long, ByVal nth As Integer) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_isprime(ByVal n As Long) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_factorint(ByVal n As Long, ByVal outPrimes As IntPtr, ByVal outExponents As IntPtr, ByVal capacity As UIntPtr) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_divisors(ByVal n As Long, ByVal outValues As IntPtr, ByVal capacity As UIntPtr) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_totient(ByVal n As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_mobius(ByVal n As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_symmetric_residue(ByVal a As Long, ByVal m As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_crt(ByVal moduli As IntPtr, ByVal residues As IntPtr, ByVal n As UIntPtr, ByVal symmetric As Integer, ByVal check As Integer, ByRef outResidue As Long, ByRef outModulus As Long) As Integer
    End Function

    ' NOTE: unlike crt(), the C ABI takes residues before moduli.
    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_solve_congruence(ByVal residues As IntPtr, ByVal moduli As IntPtr, ByVal n As UIntPtr, ByVal symmetric As Integer, ByRef outResidue As Long, ByRef outModulus As Long) As Integer
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_legendre_symbol(ByVal a As Long, ByVal p As Long) As Long
    End Function

    <DllImport("symcpp_c", CallingConvention:=CallingConvention.Cdecl, ExactSpelling:=True)>
    Friend Function sym_ntheory_jacobi_symbol(ByVal m As Long, ByVal n As Long) As Long
    End Function
End Module
