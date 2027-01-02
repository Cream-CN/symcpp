using System;
using System.Runtime.InteropServices;

namespace SymCpp
{
    /// <summary>Status codes returned by the SymC++ C ABI.</summary>
    public enum SymStatus : int
    {
        Ok = 0,
        InvalidArgument = 1,
        Domain = 2,
        OutOfMemory = 3,
        NotImplemented = 4,
        Internal = 5,
    }

    /// <summary>Exception thrown when a C ABI call reports a non-OK status.</summary>
    public class SymError : Exception
    {
        public SymStatus Status { get; private set; }

        public SymError(SymStatus status, string message) : base(message)
        {
            Status = status;
        }
    }

    /// <summary>Three-valued result of an assumption query.</summary>
    public enum TriState : int
    {
        Unknown = -1,
        No = 0,
        Yes = 1,
    }

    /// <summary>Bit flags accepted by <see cref="Sym.ParseExprEx"/>.</summary>
    [Flags]
    public enum ParseFlags : uint
    {
        None = 0,
        Implicit = 1,
        ConvertXor = 2,
        Rational = 4,
    }

    /// <summary>Managed counterpart of sym_expand_options_t.</summary>
    public sealed class ExpandOptions
    {
        public bool Deep { get; set; } = true;
        public bool PowerBase { get; set; } = true;
        public bool PowerExp { get; set; } = true;
        public bool Mul { get; set; } = true;
        public bool Log { get; set; } = true;
        public bool Multinomial { get; set; } = true;
        public bool Basic { get; set; } = true;
        public bool Func { get; set; } = false;
        public bool Force { get; set; } = false;
        public bool Factor { get; set; } = false;
        public bool Exact { get; set; } = false;
        public bool Frac { get; set; } = false;
        public bool Numer { get; set; } = false;
        public bool Denom { get; set; } = false;
        public bool HasModulus { get; set; } = false;
        public long Modulus { get; set; } = 0;

        public ExpandOptions Clone()
        {
            return (ExpandOptions)MemberwiseClone();
        }
    }

    /// <summary>One prime factor and its exponent, as returned by <see cref="Sym.FactorInt"/>.</summary>
    public struct Factor
    {
        public long Prime;
        public long Exponent;

        public Factor(long prime, long exponent)
        {
            Prime = prime;
            Exponent = exponent;
        }
    }

    /// <summary>Result of <see cref="Sym.Crt"/>; Found is false when there is no solution.</summary>
    public struct CrtResult
    {
        public bool Found;
        public long Residue;
        public long Modulus;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct SymExpandOptionsRaw
    {
        public int Deep;
        public int PowerBase;
        public int PowerExp;
        public int Mul;
        public int Log;
        public int Multinomial;
        public int Basic;
        public int Func;
        public int Force;
        public int Factor;
        public int Exact;
        public int Frac;
        public int Numer;
        public int Denom;
        public int HasModulus;
        public long Modulus;
    }
}
