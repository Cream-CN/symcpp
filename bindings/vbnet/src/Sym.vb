Imports System
Imports System.Runtime.InteropServices

''' <summary>Managed wrapper around the SymC++ C ABI (libsymcpp_c).</summary>
Public Module Sym

    Private Function ToSize(ByVal count As Integer) As UIntPtr
        Return New UIntPtr(CULng(count))
    End Function

    Private Function Nary(ByVal exprs() As Expr, ByVal invoke As Func(Of IntPtr, UIntPtr, IntPtr)) As Expr
        If exprs Is Nothing Then
            Throw New SymError(SymStatus.InvalidArgument, "argument array is null")
        End If
        If exprs.Length = 0 Then
            Return Core.WrapExpr(invoke(IntPtr.Zero, UIntPtr.Zero))
        End If
        Dim raw(exprs.Length - 1) As IntPtr
        For i As Integer = 0 To exprs.Length - 1
            raw(i) = Core.Handle(exprs(i))
        Next
        Dim pin As GCHandle = GCHandle.Alloc(raw, GCHandleType.Pinned)
        Try
            Return Core.WrapExpr(invoke(pin.AddrOfPinnedObject(), ToSize(raw.Length)))
        Finally
            pin.Free()
        End Try
    End Function

    ' ---------- constructors and arithmetic ----------

    Public Function Symbol(ByVal name As String) As Expr
        Return Core.WrapExpr(Native.sym_symbol(name))
    End Function

    Public Function IntegerValue(ByVal value As Long) As Expr
        Return Core.WrapExpr(Native.sym_integer(value))
    End Function

    Public Function Rational(ByVal numerator As Long, ByVal denominator As Long) As Expr
        Return Core.WrapExpr(Native.sym_rational(numerator, denominator))
    End Function

    Public Function ImaginaryUnit() As Expr
        Return Core.WrapExpr(Native.sym_imaginary_unit())
    End Function

    Public Function Exp1() As Expr
        Return Core.WrapExpr(Native.sym_exp1())
    End Function

    Public Function Pi() As Expr
        Return Core.WrapExpr(Native.sym_pi())
    End Function

    Public Function Zoo() As Expr
        Return Core.WrapExpr(Native.sym_zoo())
    End Function

    Public Function Exp(ByVal arg As Expr) As Expr
        Return Core.WrapExpr(Native.sym_exp(Core.Handle(arg)))
    End Function

    Public Function Log(ByVal arg As Expr) As Expr
        Return Core.WrapExpr(Native.sym_log(Core.Handle(arg)))
    End Function

    Public Function Factorial(ByVal n As Expr) As Expr
        Return Core.WrapExpr(Native.sym_factorial(Core.Handle(n)))
    End Function

    Public Function Subfactorial(ByVal arg As Expr) As Expr
        Return Core.WrapExpr(Native.sym_subfactorial(Core.Handle(arg)))
    End Function

    Public Function Factorial2(ByVal arg As Expr) As Expr
        Return Core.WrapExpr(Native.sym_factorial2(Core.Handle(arg)))
    End Function

    Public Function RisingFactorial(ByVal x As Expr, ByVal k As Expr) As Expr
        Return Core.WrapExpr(Native.sym_rising_factorial(Core.Handle(x), Core.Handle(k)))
    End Function

    Public Function FallingFactorial(ByVal x As Expr, ByVal k As Expr) As Expr
        Return Core.WrapExpr(Native.sym_falling_factorial(Core.Handle(x), Core.Handle(k)))
    End Function

    Public Function Binomial(ByVal n As Expr, ByVal k As Expr) As Expr
        Return Core.WrapExpr(Native.sym_binomial(Core.Handle(n), Core.Handle(k)))
    End Function

    Public Function Add(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_add(args, n))
    End Function

    Public Function Mul(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_mul(args, n))
    End Function

    Public Function Pow(ByVal baseExpr As Expr, ByVal expExpr As Expr) As Expr
        Return Core.WrapExpr(Native.sym_pow(Core.Handle(baseExpr), Core.Handle(expExpr)))
    End Function

    Public Function Neg(ByVal expr As Expr) As Expr
        Using negOne As Expr = IntegerValue(-1)
            Return Mul(negOne, expr)
        End Using
    End Function

    Public Function Subtract(ByVal a As Expr, ByVal b As Expr) As Expr
        Using negB As Expr = Neg(b)
            Return Add(a, negB)
        End Using
    End Function

    Public Function Divide(ByVal a As Expr, ByVal b As Expr) As Expr
        Using negOne As Expr = IntegerValue(-1)
            Using inverse As Expr = Pow(b, negOne)
                Return Mul(a, inverse)
            End Using
        End Using
    End Function

    ' ---------- parsing, printing, evaluation ----------

    Public Function ToStr(ByVal expr As Expr) As String
        Return Core.TakeString(Native.sym_str(Core.Handle(expr)))
    End Function

    Public Function ToSRepr(ByVal expr As Expr) As String
        Return Core.TakeString(Native.sym_srepr(Core.Handle(expr)))
    End Function

    Public Function ToLaTeX(ByVal expr As Expr) As String
        Return Core.TakeString(Native.sym_latex(Core.Handle(expr)))
    End Function

    Public Function Sympify(ByVal text As String) As Expr
        Return Core.WrapExpr(Native.sym_sympify(text))
    End Function

    Public Function ParseExpr(ByVal text As String) As Expr
        Return Core.WrapExpr(Native.sym_parse_expr(text))
    End Function

    Public Function ParseExprEx(ByVal text As String, Optional ByVal flags As ParseFlags = ParseFlags.None) As Expr
        Return Core.WrapExpr(Native.sym_parse_expr_ex(text, CUInt(flags)))
    End Function

    Public Function Evalf(ByVal expr As Expr, Optional ByVal digits As Integer = 15) As Expr
        Return Core.WrapExpr(Native.sym_evalf(Core.Handle(expr), digits))
    End Function

    ' ---------- expansion ----------

    Public Function DefaultExpandOptions() As ExpandOptions
        Return New ExpandOptions()
    End Function

    Public Function WithModulus(ByVal options As ExpandOptions, ByVal modulus As Long) As ExpandOptions
        If options Is Nothing Then
            Throw New SymError(SymStatus.InvalidArgument, "options is null")
        End If
        Dim copy As ExpandOptions = options.Clone()
        copy.HasModulus = True
        copy.Modulus = modulus
        Return copy
    End Function

    Public Function Expand(ByVal expr As Expr) As Expr
        Return Core.WrapExpr(Native.sym_expand(Core.Handle(expr)))
    End Function

    Public Function ExpandWithOptions(ByVal expr As Expr, Optional ByVal options As ExpandOptions = Nothing) As Expr
        If options Is Nothing Then
            options = New ExpandOptions()
        End If
        Dim raw As New SymExpandOptionsRaw()
        raw.Deep = Core.Flag(options.Deep)
        raw.PowerBase = Core.Flag(options.PowerBase)
        raw.PowerExp = Core.Flag(options.PowerExp)
        raw.Mul = Core.Flag(options.Mul)
        raw.Log = Core.Flag(options.Log)
        raw.Multinomial = Core.Flag(options.Multinomial)
        raw.Basic = Core.Flag(options.Basic)
        raw.Func = Core.Flag(options.Func)
        raw.Force = Core.Flag(options.Force)
        raw.Factor = Core.Flag(options.Factor)
        raw.Exact = Core.Flag(options.Exact)
        raw.Frac = Core.Flag(options.Frac)
        raw.Numer = Core.Flag(options.Numer)
        raw.Denom = Core.Flag(options.Denom)
        raw.HasModulus = Core.Flag(options.HasModulus)
        raw.Modulus = options.Modulus
        Dim size As Integer = Marshal.SizeOf(GetType(SymExpandOptionsRaw))
        Dim p As IntPtr = Marshal.AllocHGlobal(size)
        Try
            Marshal.StructureToPtr(DirectCast(raw, Object), p, False)
            Return Core.WrapExpr(Native.sym_expand_with_options(Core.Handle(expr), p))
        Finally
            Marshal.FreeHGlobal(p)
        End Try
    End Function

    Public Function ExpandMul(ByVal expr As Expr, Optional ByVal deep As Boolean = True) As Expr
        Return Core.WrapExpr(Native.sym_expand_mul(Core.Handle(expr), Core.Flag(deep)))
    End Function

    Public Function ExpandMultinomial(ByVal expr As Expr, Optional ByVal deep As Boolean = True) As Expr
        Return Core.WrapExpr(Native.sym_expand_multinomial(Core.Handle(expr), Core.Flag(deep)))
    End Function

    Public Function ExpandLog(ByVal expr As Expr, Optional ByVal deep As Boolean = True, Optional ByVal force As Boolean = False, Optional ByVal factor As Boolean = False) As Expr
        Return Core.WrapExpr(Native.sym_expand_log(Core.Handle(expr), Core.Flag(deep), Core.Flag(force), Core.Flag(factor)))
    End Function

    Public Function ExpandPowerBase(ByVal expr As Expr, Optional ByVal deep As Boolean = True, Optional ByVal force As Boolean = False) As Expr
        Return Core.WrapExpr(Native.sym_expand_power_base(Core.Handle(expr), Core.Flag(deep), Core.Flag(force)))
    End Function

    Public Function ExpandPowerExp(ByVal expr As Expr, Optional ByVal deep As Boolean = True) As Expr
        Return Core.WrapExpr(Native.sym_expand_power_exp(Core.Handle(expr), Core.Flag(deep)))
    End Function

    Public Function ExpandFunc(ByVal expr As Expr, Optional ByVal deep As Boolean = True) As Expr
        Return Core.WrapExpr(Native.sym_expand_func(Core.Handle(expr), Core.Flag(deep)))
    End Function

    ' ---------- assumptions ----------

    Public Function Assumption(ByVal expr As Expr, ByVal fact As String) As TriState
        Dim result As Integer = Native.sym_assumption(Core.Handle(expr), fact)
        Core.CheckStatus()
        If result = 1 Then
            Return TriState.Yes
        End If
        If result = 0 Then
            Return TriState.No
        End If
        If result = -1 Then
            Return TriState.Unknown
        End If
        Throw New SymError(SymStatus.Internal, "unexpected assumption result: " & result.ToString())
    End Function

    ' ---------- boolean logic ----------

    Public Function BooleanTrue() As Expr
        Return Core.WrapExpr(Native.sym_boolean_true())
    End Function

    Public Function BooleanFalse() As Expr
        Return Core.WrapExpr(Native.sym_boolean_false())
    End Function

    Public Function AsBoolean(ByVal expr As Expr) As Expr
        Return Core.WrapExpr(Native.sym_as_boolean(Core.Handle(expr)))
    End Function

    Public Function LogicalNot(ByVal expr As Expr) As Expr
        Return Core.WrapExpr(Native.sym_not(Core.Handle(expr)))
    End Function

    Public Function LogicalAnd(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_and(args, n))
    End Function

    Public Function LogicalOr(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_or(args, n))
    End Function

    Public Function LogicalXor(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_xor(args, n))
    End Function

    Public Function LogicalNand(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_nand(args, n))
    End Function

    Public Function LogicalNor(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_nor(args, n))
    End Function

    Public Function LogicalXnor(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_xnor(args, n))
    End Function

    Public Function LogicalExclusive(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_exclusive(args, n))
    End Function

    Public Function Implies(ByVal a As Expr, ByVal b As Expr) As Expr
        Return Core.WrapExpr(Native.sym_implies(Core.Handle(a), Core.Handle(b)))
    End Function

    Public Function Equivalent(ByVal ParamArray exprs() As Expr) As Expr
        Return Nary(exprs, Function(args As IntPtr, n As UIntPtr) Native.sym_equivalent(args, n))
    End Function

    Public Function Ite(ByVal condition As Expr, ByVal trueBranch As Expr, ByVal falseBranch As Expr) As Expr
        Return Core.WrapExpr(Native.sym_ite(Core.Handle(condition), Core.Handle(trueBranch), Core.Handle(falseBranch)))
    End Function

    Public Function IsLiteral(ByVal expr As Expr) As Boolean
        Return Core.BoolFromC(Native.sym_is_literal(Core.Handle(expr)))
    End Function

    Public Function IsNNF(ByVal expr As Expr, Optional ByVal simplify As Boolean = True) As Boolean
        Return Core.BoolFromC(Native.sym_is_nnf(Core.Handle(expr), Core.Flag(simplify)))
    End Function

    Public Function IsCNF(ByVal expr As Expr) As Boolean
        Return Core.BoolFromC(Native.sym_is_cnf(Core.Handle(expr)))
    End Function

    Public Function IsDNF(ByVal expr As Expr) As Boolean
        Return Core.BoolFromC(Native.sym_is_dnf(Core.Handle(expr)))
    End Function

    Public Function IsANF(ByVal expr As Expr) As Boolean
        Return Core.BoolFromC(Native.sym_is_anf(Core.Handle(expr)))
    End Function

    Public Function ToNNF(ByVal expr As Expr, Optional ByVal simplify As Boolean = True, Optional ByVal form As String = Nothing) As Expr
        Return Core.WrapExpr(Native.sym_to_nnf(Core.Handle(expr), Core.Flag(simplify), form))
    End Function

    Public Function ToCNF(ByVal expr As Expr, Optional ByVal simplify As Boolean = False, Optional ByVal force As Boolean = False) As Expr
        Return Core.WrapExpr(Native.sym_to_cnf(Core.Handle(expr), Core.Flag(simplify), Core.Flag(force)))
    End Function

    Public Function ToDNF(ByVal expr As Expr, Optional ByVal simplify As Boolean = False, Optional ByVal force As Boolean = False) As Expr
        Return Core.WrapExpr(Native.sym_to_dnf(Core.Handle(expr), Core.Flag(simplify), Core.Flag(force)))
    End Function

    Public Function ToANF(ByVal expr As Expr, Optional ByVal deep As Boolean = True) As Expr
        Return Core.WrapExpr(Native.sym_to_anf(Core.Handle(expr), Core.Flag(deep)))
    End Function

    Public Function EliminateImplications(ByVal expr As Expr, Optional ByVal form As String = Nothing) As Expr
        Return Core.WrapExpr(Native.sym_eliminate_implications(Core.Handle(expr), form))
    End Function

    Public Function SimplifyLogic(ByVal expr As Expr, Optional ByVal form As String = Nothing, Optional ByVal deep As Boolean = True, Optional ByVal force As Boolean = False, Optional ByVal dontcare As Expr = Nothing) As Expr
        Dim dontcarePtr As IntPtr = IntPtr.Zero
        If dontcare IsNot Nothing Then
            dontcarePtr = Core.Handle(dontcare)
        End If
        Return Core.WrapExpr(Native.sym_simplify_logic(Core.Handle(expr), form, Core.Flag(deep), Core.Flag(force), dontcarePtr))
    End Function

    Public Function GateInputCount(ByVal expr As Expr) As Long
        Return Core.NumberFromC(Native.sym_gateinputcount(Core.Handle(expr)))
    End Function

    ' ---------- number theory ----------

    Public Function Prime(ByVal n As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_prime(n))
    End Function

    Public Function PrimePi(ByVal n As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_primepi(n))
    End Function

    Public Function NextPrime(ByVal n As Long, Optional ByVal ith As Long = 1L) As Long
        Return Core.NumberFromC(Native.sym_ntheory_nextprime(n, ith))
    End Function

    Public Function PrevPrime(ByVal n As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_prevprime(n))
    End Function

    Public Function Primorial(ByVal n As Long, Optional ByVal nth As Boolean = True) As Long
        Return Core.NumberFromC(Native.sym_ntheory_primorial(n, Core.Flag(nth)))
    End Function

    Public Function IsPrime(ByVal n As Long) As Boolean
        Return Core.BoolFromC(Native.sym_ntheory_isprime(n))
    End Function

    Public Function FactorInt(ByVal n As Long) As Factor()
        Dim count As Long = Native.sym_ntheory_factorint(n, IntPtr.Zero, IntPtr.Zero, UIntPtr.Zero)
        Core.CheckStatus()
        If count < 0L Then
            Throw New SymError(SymStatus.InvalidArgument, "factorint failed")
        End If
        If count = 0L Then
            Return Array.Empty(Of Factor)()
        End If
        If count > Integer.MaxValue Then
            Throw New SymError(SymStatus.Internal, "factorint result is too large")
        End If
        Dim capacity As Integer = CInt(count)
        Dim primes(capacity - 1) As Long
        Dim exponents(capacity - 1) As Long
        Dim pPin As GCHandle = Nothing
        Dim ePin As GCHandle = Nothing
        Try
            pPin = GCHandle.Alloc(primes, GCHandleType.Pinned)
            ePin = GCHandle.Alloc(exponents, GCHandleType.Pinned)
            Dim written As Long = Native.sym_ntheory_factorint(n, pPin.AddrOfPinnedObject(), ePin.AddrOfPinnedObject(), ToSize(capacity))
            Core.CheckStatus()
            If written < 0L Then
                Throw New SymError(SymStatus.InvalidArgument, "factorint failed")
            End If
            If written > Integer.MaxValue Then
                Throw New SymError(SymStatus.Internal, "factorint result is too large")
            End If
            Dim length As Integer = CInt(written)
            Dim result(length - 1) As Factor
            For i As Integer = 0 To length - 1
                result(i) = New Factor(primes(i), exponents(i))
            Next
            Return result
        Finally
            If pPin.IsAllocated Then pPin.Free()
            If ePin.IsAllocated Then ePin.Free()
        End Try
    End Function

    Public Function Divisors(ByVal n As Long) As Long()
        Dim count As Long = Native.sym_ntheory_divisors(n, IntPtr.Zero, UIntPtr.Zero)
        Core.CheckStatus()
        If count < 0L Then
            Throw New SymError(SymStatus.InvalidArgument, "divisors failed")
        End If
        If count = 0L Then
            Return Array.Empty(Of Long)()
        End If
        If count > Integer.MaxValue Then
            Throw New SymError(SymStatus.Internal, "divisors result is too large")
        End If
        Dim capacity As Integer = CInt(count)
        Dim values(capacity - 1) As Long
        Dim pin As GCHandle = Nothing
        Try
            pin = GCHandle.Alloc(values, GCHandleType.Pinned)
            Dim written As Long = Native.sym_ntheory_divisors(n, pin.AddrOfPinnedObject(), ToSize(capacity))
            Core.CheckStatus()
            If written < 0L Then
                Throw New SymError(SymStatus.InvalidArgument, "divisors failed")
            End If
            If written > Integer.MaxValue Then
                Throw New SymError(SymStatus.Internal, "divisors result is too large")
            End If
            Dim length As Integer = CInt(written)
            If length = capacity Then
                Return values
            End If
            Dim result(length - 1) As Long
            Array.Copy(values, result, length)
            Return result
        Finally
            If pin.IsAllocated Then pin.Free()
        End Try
    End Function

    Public Function Totient(ByVal n As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_totient(n))
    End Function

    Public Function Mobius(ByVal n As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_mobius(n))
    End Function

    Public Function SymmetricResidue(ByVal a As Long, ByVal m As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_symmetric_residue(a, m))
    End Function

    Public Function Crt(ByVal moduli As Long(), ByVal residues As Long(), Optional ByVal symmetric As Boolean = False, Optional ByVal check As Boolean = True) As CrtResult
        If moduli Is Nothing OrElse residues Is Nothing Then
            Throw New SymError(SymStatus.InvalidArgument, "moduli and residues must not be null")
        End If
        If moduli.Length <> residues.Length Then
            Throw New SymError(SymStatus.InvalidArgument, "moduli and residues must have the same length")
        End If
        Dim residue As Long = 0L
        Dim modulus As Long = 0L
        Dim found As Integer
        If moduli.Length = 0 Then
            found = Native.sym_ntheory_crt(
                IntPtr.Zero,
                IntPtr.Zero,
                UIntPtr.Zero,
                Core.Flag(symmetric),
                Core.Flag(check),
                residue,
                modulus)
            Core.CheckStatus()
        Else
            Dim mPin As GCHandle = Nothing
            Dim rPin As GCHandle = Nothing
            Try
                mPin = GCHandle.Alloc(moduli, GCHandleType.Pinned)
                rPin = GCHandle.Alloc(residues, GCHandleType.Pinned)
                found = Native.sym_ntheory_crt(
                    mPin.AddrOfPinnedObject(),
                    rPin.AddrOfPinnedObject(),
                    ToSize(moduli.Length),
                    Core.Flag(symmetric),
                    Core.Flag(check),
                    residue,
                    modulus)
                Core.CheckStatus()
            Finally
                If mPin.IsAllocated Then mPin.Free()
                If rPin.IsAllocated Then rPin.Free()
            End Try
        End If
        If found < 0 Then
            Throw New SymError(SymStatus.InvalidArgument, "crt failed")
        End If
        Dim result As New CrtResult()
        result.Found = found <> 0
        If result.Found Then
            result.Residue = residue
            result.Modulus = modulus
        End If
        Return result
    End Function

    ''' <summary>
    ''' Solve a system of congruences. Unlike <see cref="Crt"/>, the C ABI
    ''' argument order is residues first, then moduli, and there is no check
    ''' flag: inconsistent systems return Found=False, while an empty system is
    ''' a C ABI domain error (SymError with Status=Domain).
    ''' </summary>
    Public Function SolveCongruence(ByVal residues As Long(), ByVal moduli As Long(), Optional ByVal symmetric As Boolean = False) As CrtResult
        If residues Is Nothing OrElse moduli Is Nothing Then
            Throw New SymError(SymStatus.InvalidArgument, "residues and moduli must not be null")
        End If
        If residues.Length <> moduli.Length Then
            Throw New SymError(SymStatus.InvalidArgument, "residues and moduli must have the same length")
        End If
        Dim residue As Long = 0L
        Dim modulus As Long = 0L
        Dim found As Integer
        If residues.Length = 0 Then
            found = Native.sym_ntheory_solve_congruence(
                IntPtr.Zero,
                IntPtr.Zero,
                UIntPtr.Zero,
                Core.Flag(symmetric),
                residue,
                modulus)
            Core.CheckStatus()
        Else
            Dim rPin As GCHandle = Nothing
            Dim mPin As GCHandle = Nothing
            Try
                rPin = GCHandle.Alloc(residues, GCHandleType.Pinned)
                mPin = GCHandle.Alloc(moduli, GCHandleType.Pinned)
                found = Native.sym_ntheory_solve_congruence(
                    rPin.AddrOfPinnedObject(),
                    mPin.AddrOfPinnedObject(),
                    ToSize(residues.Length),
                    Core.Flag(symmetric),
                    residue,
                    modulus)
                Core.CheckStatus()
            Finally
                If rPin.IsAllocated Then rPin.Free()
                If mPin.IsAllocated Then mPin.Free()
            End Try
        End If
        If found < 0 Then
            Throw New SymError(SymStatus.InvalidArgument, "solve_congruence failed")
        End If
        Dim result As New CrtResult()
        result.Found = found <> 0
        If result.Found Then
            result.Residue = residue
            result.Modulus = modulus
        End If
        Return result
    End Function

    Public Function LegendreSymbol(ByVal a As Long, ByVal p As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_legendre_symbol(a, p))
    End Function

    Public Function JacobiSymbol(ByVal m As Long, ByVal n As Long) As Long
        Return Core.NumberFromC(Native.sym_ntheory_jacobi_symbol(m, n))
    End Function

End Module
