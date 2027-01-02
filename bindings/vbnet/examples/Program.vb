Imports System
Imports SymCpp

Module Program
    Function Main() As Integer
        Try
            Dim x As Expr = Sym.Symbol("x")
            Dim one As Expr = Sym.IntegerValue(1)
            Dim two As Expr = Sym.IntegerValue(2)
            Dim sum As Expr = Sym.Add(x, one)
            Dim expr As Expr = Sym.Pow(sum, two)
            Dim expanded As Expr = expr.Expand()
            Console.WriteLine("expr: " & expr.Str())
            Console.WriteLine("expanded: " & expanded.Str())
            Console.WriteLine("latex: " & expanded.LaTeX())
            Dim piExpr As Expr = Sym.Pi()
            Dim value As Expr = piExpr.Evalf(20)
            Console.WriteLine("pi: " & value.Str())
            value.Close()
            piExpr.Close()
            expanded.Close()
            expr.Close()
            sum.Close()
            two.Close()
            one.Close()
            x.Close()
            Return 0
        Catch ex As Exception
            Console.Error.WriteLine("symcpp VB.NET example failed: " & ex.Message)
            Return 1
        End Try
    End Function
End Module
