using System;
using SymCpp;

internal static class Program
{
    private static int Main()
    {
        try
        {
            using (Expr x = Sym.Symbol("x"))
            using (Expr one = Sym.Integer(1))
            using (Expr two = Sym.Integer(2))
            using (Expr sum = Sym.Add(x, one))
            using (Expr expr = Sym.Pow(sum, two))
            using (Expr expanded = expr.Expand())
            {
                Console.WriteLine("expr: " + expr.Str());
                Console.WriteLine("expanded: " + expanded.Str());
                Console.WriteLine("latex: " + expanded.LaTeX());
            }
            using (Expr pi = Sym.Pi())
            using (Expr value = pi.Evalf(20))
            {
                Console.WriteLine("pi: " + value.Str());
            }
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("symcpp C# example failed: " + ex.Message);
            return 1;
        }
    }
}
