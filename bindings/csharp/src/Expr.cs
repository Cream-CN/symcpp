using System;

namespace SymCpp
{
    /// <summary>
    /// Owned expression handle. Dispose()/Close() release the underlying C ABI
    /// handle deterministically; the finalizer is a fallback.
    /// </summary>
    public sealed class Expr : IDisposable
    {
        private IntPtr handle;

        internal Expr(IntPtr handle)
        {
            this.handle = handle;
            if (this.handle == IntPtr.Zero)
            {
                throw new SymError(SymStatus.Internal, "SymC++ returned a null expression");
            }
        }

        ~Expr()
        {
            Close();
        }

        internal IntPtr RequireHandle()
        {
            IntPtr current = handle;
            if (current == IntPtr.Zero)
            {
                throw new SymError(SymStatus.InvalidArgument, "expression is closed");
            }
            return current;
        }

        /// <summary>Release the underlying C expression now. Safe to call repeatedly.</summary>
        public void Close()
        {
            IntPtr current = handle;
            if (current != IntPtr.Zero)
            {
                handle = IntPtr.Zero;
                Native.sym_expr_free(current);
            }
            GC.SuppressFinalize(this);
        }

        public void Dispose()
        {
            Close();
        }

        public string Str()
        {
            return Core.TakeString(Native.sym_str(Core.Handle(this)));
        }

        public string SRepr()
        {
            return Core.TakeString(Native.sym_srepr(Core.Handle(this)));
        }

        public string LaTeX()
        {
            return Core.TakeString(Native.sym_latex(Core.Handle(this)));
        }

        public override string ToString()
        {
            try
            {
                return Str();
            }
            catch (Exception)
            {
                return "<error>";
            }
        }

        public Expr Evalf(int digits = 15)
        {
            return Sym.Evalf(this, digits);
        }

        public Expr Expand()
        {
            return Sym.Expand(this);
        }

        public Expr ExpandWithOptions(ExpandOptions options = null)
        {
            return Sym.ExpandWithOptions(this, options);
        }

        public Expr ExpandMul(bool deep = true)
        {
            return Sym.ExpandMul(this, deep);
        }

        public Expr ExpandMultinomial(bool deep = true)
        {
            return Sym.ExpandMultinomial(this, deep);
        }

        public Expr ExpandLog(bool deep = true, bool force = false, bool factor = false)
        {
            return Sym.ExpandLog(this, deep, force, factor);
        }

        public Expr ExpandPowerBase(bool deep = true, bool force = false)
        {
            return Sym.ExpandPowerBase(this, deep, force);
        }

        public Expr ExpandPowerExp(bool deep = true)
        {
            return Sym.ExpandPowerExp(this, deep);
        }

        public Expr ExpandFunc(bool deep = true)
        {
            return Sym.ExpandFunc(this, deep);
        }

        public TriState Assumption(string fact)
        {
            return Sym.Assumption(this, fact);
        }

        public static Expr operator +(Expr a, Expr b)
        {
            return Sym.Add(a, b);
        }

        public static Expr operator -(Expr a, Expr b)
        {
            return Sym.Sub(a, b);
        }

        public static Expr operator -(Expr a)
        {
            return Sym.Neg(a);
        }

        public static Expr operator *(Expr a, Expr b)
        {
            return Sym.Mul(a, b);
        }

        public static Expr operator /(Expr a, Expr b)
        {
            return Sym.Divide(a, b);
        }
    }
}
