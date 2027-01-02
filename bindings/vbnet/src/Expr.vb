Imports System

''' <summary>
''' Owned expression handle. Dispose()/Close() release the underlying C ABI
''' handle deterministically; the finalizer is a fallback.
''' </summary>
Public NotInheritable Class Expr
    Implements IDisposable

    Private handle As IntPtr

    Friend Sub New(ByVal handle As IntPtr)
        If handle = IntPtr.Zero Then
            Throw New SymError(SymStatus.Internal, "SymC++ returned a null expression")
        End If
        Me.handle = handle
    End Sub

    Protected Overrides Sub Finalize()
        Close()
        MyBase.Finalize()
    End Sub

    Friend Function RequireHandle() As IntPtr
        Dim current As IntPtr = handle
        If current = IntPtr.Zero Then
            Throw New SymError(SymStatus.InvalidArgument, "expression is closed")
        End If
        Return current
    End Function

    ''' <summary>Release the underlying C expression now. Safe to call repeatedly.</summary>
    Public Sub Close()
        Dim current As IntPtr = handle
        If current <> IntPtr.Zero Then
            handle = IntPtr.Zero
            Native.sym_expr_free(current)
        End If
        GC.SuppressFinalize(Me)
    End Sub

    Public Sub Dispose() Implements IDisposable.Dispose
        Close()
    End Sub

    Public Function Str() As String
        Return Core.TakeString(Native.sym_str(Core.Handle(Me)))
    End Function

    Public Function SRepr() As String
        Return Core.TakeString(Native.sym_srepr(Core.Handle(Me)))
    End Function

    Public Function LaTeX() As String
        Return Core.TakeString(Native.sym_latex(Core.Handle(Me)))
    End Function

    Public Overrides Function ToString() As String
        Try
            Return Str()
        Catch ex As Exception
            Return "<error>"
        End Try
    End Function

    Public Function Evalf(Optional ByVal digits As Integer = 15) As Expr
        Return Sym.Evalf(Me, digits)
    End Function

    Public Function Expand() As Expr
        Return Sym.Expand(Me)
    End Function

    Public Function ExpandWithOptions(Optional ByVal options As ExpandOptions = Nothing) As Expr
        Return Sym.ExpandWithOptions(Me, options)
    End Function

    Public Function ExpandMul(Optional ByVal deep As Boolean = True) As Expr
        Return Sym.ExpandMul(Me, deep)
    End Function

    Public Function ExpandMultinomial(Optional ByVal deep As Boolean = True) As Expr
        Return Sym.ExpandMultinomial(Me, deep)
    End Function

    Public Function ExpandLog(Optional ByVal deep As Boolean = True, Optional ByVal force As Boolean = False, Optional ByVal factor As Boolean = False) As Expr
        Return Sym.ExpandLog(Me, deep, force, factor)
    End Function

    Public Function ExpandPowerBase(Optional ByVal deep As Boolean = True, Optional ByVal force As Boolean = False) As Expr
        Return Sym.ExpandPowerBase(Me, deep, force)
    End Function

    Public Function ExpandPowerExp(Optional ByVal deep As Boolean = True) As Expr
        Return Sym.ExpandPowerExp(Me, deep)
    End Function

    Public Function ExpandFunc(Optional ByVal deep As Boolean = True) As Expr
        Return Sym.ExpandFunc(Me, deep)
    End Function

    Public Function Assumption(ByVal fact As String) As TriState
        Return Sym.Assumption(Me, fact)
    End Function

    Public Shared Operator +(ByVal a As Expr, ByVal b As Expr) As Expr
        Return Sym.Add(a, b)
    End Operator

    Public Shared Operator -(ByVal a As Expr, ByVal b As Expr) As Expr
        Return Sym.Subtract(a, b)
    End Operator

    Public Shared Operator -(ByVal a As Expr) As Expr
        Return Sym.Neg(a)
    End Operator

    Public Shared Operator *(ByVal a As Expr, ByVal b As Expr) As Expr
        Return Sym.Mul(a, b)
    End Operator

    Public Shared Operator /(ByVal a As Expr, ByVal b As Expr) As Expr
        Return Sym.Divide(a, b)
    End Operator
End Class
