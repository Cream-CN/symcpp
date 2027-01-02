Imports System
Imports System.Runtime.InteropServices

''' <summary>Status codes returned by the SymC++ C ABI.</summary>
Public Enum SymStatus As Integer
    Ok = 0
    InvalidArgument = 1
    Domain = 2
    OutOfMemory = 3
    NotImplemented = 4
    Internal = 5
End Enum

''' <summary>Exception thrown when a C ABI call reports a non-OK status.</summary>
Public Class SymError
    Inherits Exception

    Private ReadOnly _status As SymStatus

    Public Sub New(ByVal status As SymStatus, ByVal message As String)
        MyBase.New(message)
        _status = status
    End Sub

    Public ReadOnly Property Status As SymStatus
        Get
            Return _status
        End Get
    End Property
End Class

''' <summary>Three-valued result of an assumption query.</summary>
Public Enum TriState As Integer
    Unknown = -1
    No = 0
    Yes = 1
End Enum

''' <summary>Bit flags accepted by Sym.ParseExprEx.</summary>
<Flags>
Public Enum ParseFlags As UInteger
    None = 0UI
    Implicit = 1UI
    ConvertXor = 2UI
    Rational = 4UI
End Enum

''' <summary>Managed counterpart of sym_expand_options_t.</summary>
Public NotInheritable Class ExpandOptions
    Public Property Deep As Boolean = True
    Public Property PowerBase As Boolean = True
    Public Property PowerExp As Boolean = True
    Public Property Mul As Boolean = True
    Public Property Log As Boolean = True
    Public Property Multinomial As Boolean = True
    Public Property Basic As Boolean = True
    Public Property Func As Boolean = False
    Public Property Force As Boolean = False
    Public Property Factor As Boolean = False
    Public Property Exact As Boolean = False
    Public Property Frac As Boolean = False
    Public Property Numer As Boolean = False
    Public Property Denom As Boolean = False
    Public Property HasModulus As Boolean = False
    Public Property Modulus As Long = 0L

    Public Function Clone() As ExpandOptions
        Return DirectCast(Me.MemberwiseClone(), ExpandOptions)
    End Function
End Class

''' <summary>One prime factor and its exponent, as returned by Sym.FactorInt.</summary>
Public Structure Factor
    Public Prime As Long
    Public Exponent As Long

    Public Sub New(ByVal prime As Long, ByVal exponent As Long)
        Me.Prime = prime
        Me.Exponent = exponent
    End Sub
End Structure

''' <summary>Result of Sym.Crt; Found is False when there is no solution.</summary>
Public Structure CrtResult
    Public Found As Boolean
    Public Residue As Long
    Public Modulus As Long
End Structure

<StructLayout(LayoutKind.Sequential)>
Friend Structure SymExpandOptionsRaw
    Public Deep As Integer
    Public PowerBase As Integer
    Public PowerExp As Integer
    Public Mul As Integer
    Public Log As Integer
    Public Multinomial As Integer
    Public Basic As Integer
    Public Func As Integer
    Public Force As Integer
    Public Factor As Integer
    Public Exact As Integer
    Public Frac As Integer
    Public Numer As Integer
    Public Denom As Integer
    Public HasModulus As Integer
    Public Modulus As Long
End Structure
