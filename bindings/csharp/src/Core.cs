using System;
using System.Runtime.InteropServices;
using System.Text;

namespace SymCpp
{
    internal static class Core
    {
        internal static string Utf8FromPtr(IntPtr p)
        {
            if (p == IntPtr.Zero)
            {
                return "";
            }
            int length = 0;
            while (Marshal.ReadByte(p, length) != 0)
            {
                ++length;
            }
            byte[] buffer = new byte[length];
            if (length > 0)
            {
                Marshal.Copy(p, buffer, 0, length);
            }
            return Encoding.UTF8.GetString(buffer);
        }

        internal static SymStatus LastStatus()
        {
            return (SymStatus)Native.sym_last_status();
        }

        internal static string StatusMessage(SymStatus status)
        {
            return Utf8FromPtr(Native.sym_status_message((int)status));
        }

        internal static void CheckStatus()
        {
            SymStatus status = LastStatus();
            if (status != SymStatus.Ok)
            {
                throw new SymError(status, StatusMessage(status));
            }
        }

        internal static IntPtr Handle(Expr expr)
        {
            if (expr == null)
            {
                throw new SymError(SymStatus.InvalidArgument, "expression is null");
            }
            return expr.RequireHandle();
        }

        internal static Expr WrapExpr(IntPtr p)
        {
            SymStatus status = LastStatus();
            if (status != SymStatus.Ok)
            {
                if (p != IntPtr.Zero)
                {
                    Native.sym_expr_free(p);
                }
                throw new SymError(status, StatusMessage(status));
            }
            if (p == IntPtr.Zero)
            {
                throw new SymError(SymStatus.Internal, "SymC++ returned a null expression");
            }
            return new Expr(p);
        }

        internal static string TakeString(IntPtr p)
        {
            try
            {
                CheckStatus();
                if (p == IntPtr.Zero)
                {
                    throw new SymError(SymStatus.Internal, "SymC++ returned a null string");
                }
                return Utf8FromPtr(p);
            }
            finally
            {
                if (p != IntPtr.Zero)
                {
                    Native.sym_string_free(p);
                }
            }
        }

        internal static int Flag(bool value)
        {
            return value ? 1 : 0;
        }

        internal static bool BoolFromC(int value)
        {
            CheckStatus();
            if (value < 0)
            {
                throw new SymError(SymStatus.InvalidArgument, "invalid boolean predicate input");
            }
            return value != 0;
        }

        internal static long NumberFromC(long value)
        {
            CheckStatus();
            return value;
        }
    }
}
