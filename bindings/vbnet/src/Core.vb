Imports System
Imports System.Runtime.InteropServices
Imports System.Text

Friend Module Core
    Friend Function Utf8FromPtr(ByVal p As IntPtr) As String
        If p = IntPtr.Zero Then
            Return ""
        End If
        Dim length As Integer = 0
        While Marshal.ReadByte(p, length) <> 0
            length += 1
        End While
        Dim buffer(length - 1) As Byte
        If length > 0 Then
            Marshal.Copy(p, buffer, 0, length)
        End If
        Return Encoding.UTF8.GetString(buffer)
    End Function

    Friend Function LastStatus() As SymStatus
        Return CType(Native.sym_last_status(), SymStatus)
    End Function

    Friend Function StatusMessage(ByVal status As SymStatus) As String
        Return Utf8FromPtr(Native.sym_status_message(CInt(status)))
    End Function

    Friend Sub CheckStatus()
        Dim status As SymStatus = LastStatus()
        If status <> SymStatus.Ok Then
            Throw New SymError(status, StatusMessage(status))
        End If
    End Sub

    Friend Function Handle(ByVal expr As Expr) As IntPtr
        If expr Is Nothing Then
            Throw New SymError(SymStatus.InvalidArgument, "expression is null")
        End If
        Return expr.RequireHandle()
    End Function

    Friend Function WrapExpr(ByVal p As IntPtr) As Expr
        Dim status As SymStatus = LastStatus()
        If status <> SymStatus.Ok Then
            If p <> IntPtr.Zero Then
                Native.sym_expr_free(p)
            End If
            Throw New SymError(status, StatusMessage(status))
        End If
        If p = IntPtr.Zero Then
            Throw New SymError(SymStatus.Internal, "SymC++ returned a null expression")
        End If
        Return New Expr(p)
    End Function

    Friend Function TakeString(ByVal p As IntPtr) As String
        Try
            CheckStatus()
            If p = IntPtr.Zero Then
                Throw New SymError(SymStatus.Internal, "SymC++ returned a null string")
            End If
            Return Utf8FromPtr(p)
        Finally
            If p <> IntPtr.Zero Then
                Native.sym_string_free(p)
            End If
        End Try
    End Function

    Friend Function Flag(ByVal value As Boolean) As Integer
        If value Then
            Return 1
        End If
        Return 0
    End Function

    Friend Function BoolFromC(ByVal value As Integer) As Boolean
        CheckStatus()
        If value < 0 Then
            Throw New SymError(SymStatus.InvalidArgument, "invalid boolean predicate input")
        End If
        Return value <> 0
    End Function

    Friend Function NumberFromC(ByVal value As Long) As Long
        CheckStatus()
        Return value
    End Function
End Module
