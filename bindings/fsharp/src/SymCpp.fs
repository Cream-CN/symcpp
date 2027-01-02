module SymCpp

open System
open System.Runtime.InteropServices
open System.Text

open SymCppNative

/// <summary>Status codes returned by the SymC++ C ABI.</summary>
type SymStatus =
    | Ok = 0
    | InvalidArgument = 1
    | Domain = 2
    | OutOfMemory = 3
    | NotImplemented = 4
    | Internal = 5

/// <summary>Exception thrown when a C ABI call reports a non-OK status.</summary>
type SymError(status: SymStatus, message: string) =
    inherit Exception(message)
    member _.Status = status

/// <summary>Three-valued result of an assumption query.</summary>
type TriState =
    | Unknown = -1
    | No = 0
    | Yes = 1

/// <summary>Bit flags accepted by parseExprEx.</summary>
[<Flags>]
type ParseFlags =
    | None = 0u
    | Implicit = 1u
    | ConvertXor = 2u
    | Rational = 4u

/// <summary>Managed counterpart of sym_expand_options_t.</summary>
type ExpandOptions() =
    member val Deep = true with get, set
    member val PowerBase = true with get, set
    member val PowerExp = true with get, set
    member val Mul = true with get, set
    member val Log = true with get, set
    member val Multinomial = true with get, set
    member val Basic = true with get, set
    member val Func = false with get, set
    member val Force = false with get, set
    member val Factor = false with get, set
    member val Exact = false with get, set
    member val Frac = false with get, set
    member val Numer = false with get, set
    member val Denom = false with get, set
    member val HasModulus = false with get, set
    member val Modulus = 0L with get, set

    member this.Clone() : ExpandOptions =
        this.MemberwiseClone() :?> ExpandOptions

/// <summary>One prime factor and its exponent, as returned by factorInt.</summary>
type Factor = { Prime: int64; Exponent: int64 }

/// <summary>Result of crt; Found is false when there is no solution.</summary>
type CrtResult = { Found: bool; Residue: int64; Modulus: int64 }

[<Struct; StructLayout(LayoutKind.Sequential)>]
type internal ExpandOptionsRaw =
    val mutable Deep: int
    val mutable PowerBase: int
    val mutable PowerExp: int
    val mutable Mul: int
    val mutable Log: int
    val mutable Multinomial: int
    val mutable Basic: int
    val mutable Func: int
    val mutable Force: int
    val mutable Factor: int
    val mutable Exact: int
    val mutable Frac: int
    val mutable Numer: int
    val mutable Denom: int
    val mutable HasModulus: int
    val mutable Modulus: int64

module internal Core =
    let utf8FromPtr (p: IntPtr) : string =
        if p = IntPtr.Zero then
            ""
        else
            let mutable length = 0
            while Marshal.ReadByte(p, length) <> 0uy do
                length <- length + 1
            let buffer = Array.zeroCreate<byte> length
            if length > 0 then
                Marshal.Copy(p, buffer, 0, length)
            Encoding.UTF8.GetString(buffer)

    let withUtf8 (text: string) (action: IntPtr -> 'a) : 'a =
        if isNull text then
            action IntPtr.Zero
        else
            let bytes = Encoding.UTF8.GetBytes(text)
            let ptr = Marshal.AllocHGlobal(bytes.Length + 1)
            try
                if bytes.Length > 0 then
                    Marshal.Copy(bytes, 0, ptr, bytes.Length)
                Marshal.WriteByte(ptr, bytes.Length, 0uy)
                action ptr
            finally
                Marshal.FreeHGlobal(ptr)

    let lastStatus () : SymStatus =
        enum<SymStatus> (Native.sym_last_status())

    let statusMessage (status: SymStatus) : string =
        utf8FromPtr (Native.sym_status_message(int status))

    let checkStatus () : unit =
        let status = lastStatus ()
        if status <> SymStatus.Ok then
            raise (SymError(status, statusMessage status))

    let checkExprPtr (p: IntPtr) : IntPtr =
        let status = lastStatus ()
        if status <> SymStatus.Ok then
            if p <> IntPtr.Zero then
                Native.sym_expr_free p
            raise (SymError(status, statusMessage status))
        if p = IntPtr.Zero then
            raise (SymError(SymStatus.Internal, "SymC++ returned a null expression"))
        p

    let takeString (p: IntPtr) : string =
        try
            checkStatus ()
            if p = IntPtr.Zero then
                raise (SymError(SymStatus.Internal, "SymC++ returned a null string"))
            utf8FromPtr p
        finally
            if p <> IntPtr.Zero then
                Native.sym_string_free p

    let flag (value: bool) : int =
        if value then 1 else 0

    let boolFromC (value: int) : bool =
        checkStatus ()
        if value < 0 then
            raise (SymError(SymStatus.InvalidArgument, "invalid boolean predicate input"))
        value <> 0

    let numberFromC (value: int64) : int64 =
        checkStatus ()
        value

    let naryRaw (handles: IntPtr[]) (invoke: IntPtr * UIntPtr -> IntPtr) : IntPtr =
        if handles.Length = 0 then
            invoke (IntPtr.Zero, UIntPtr.Zero)
        else
            let pin = GCHandle.Alloc(handles, GCHandleType.Pinned)
            try
                invoke (pin.AddrOfPinnedObject(), UIntPtr(uint64 handles.Length))
            finally
                pin.Free()

    let optionsRaw (options: ExpandOptions) : ExpandOptionsRaw =
        let mutable raw = Unchecked.defaultof<ExpandOptionsRaw>
        raw.Deep <- flag options.Deep
        raw.PowerBase <- flag options.PowerBase
        raw.PowerExp <- flag options.PowerExp
        raw.Mul <- flag options.Mul
        raw.Log <- flag options.Log
        raw.Multinomial <- flag options.Multinomial
        raw.Basic <- flag options.Basic
        raw.Func <- flag options.Func
        raw.Force <- flag options.Force
        raw.Factor <- flag options.Factor
        raw.Exact <- flag options.Exact
        raw.Frac <- flag options.Frac
        raw.Numer <- flag options.Numer
        raw.Denom <- flag options.Denom
        raw.HasModulus <- flag options.HasModulus
        raw.Modulus <- options.Modulus
        raw

    let flagsValue (flags: ParseFlags) : uint32 =
        LanguagePrimitives.EnumToValue flags

[<AllowNullLiteral>]
type Expr internal (initialHandle: IntPtr) =
    let mutable handle = initialHandle

    do
        if handle = IntPtr.Zero then
            raise (SymError(SymStatus.Internal, "SymC++ returned a null expression"))

    override this.Finalize() =
        this.Close()

    member internal this.RequireHandle() : IntPtr =
        if handle = IntPtr.Zero then
            raise (SymError(SymStatus.InvalidArgument, "expression is closed"))
        handle

    /// <summary>Release the underlying C expression now. Safe to call repeatedly.</summary>
    member this.Close() =
        let current = handle
        if current <> IntPtr.Zero then
            handle <- IntPtr.Zero
            Native.sym_expr_free current
        GC.SuppressFinalize(this)

    interface IDisposable with
        member this.Dispose() =
            this.Close()

    member this.Str() : string =
        Core.takeString (Native.sym_str (this.RequireHandle()))

    member this.SRepr() : string =
        Core.takeString (Native.sym_srepr (this.RequireHandle()))

    member this.LaTeX() : string =
        Core.takeString (Native.sym_latex (this.RequireHandle()))

    override this.ToString() : string =
        try
            this.Str()
        with _ ->
            "<error>"

let makeExpr (p: IntPtr) : Expr =
    new Expr(Core.checkExprPtr p)

let handle (expr: Expr) : IntPtr =
    if obj.ReferenceEquals(expr, null) then
        raise (SymError(SymStatus.InvalidArgument, "expression is null"))
    expr.RequireHandle()

// ---------- constructors and arithmetic ----------

let symbol (name: string) : Expr =
    Core.withUtf8 name (fun p -> makeExpr (Native.sym_symbol p))

let integer (value: int64) : Expr =
    makeExpr (Native.sym_integer value)

let rational (numerator: int64) (denominator: int64) : Expr =
    makeExpr (Native.sym_rational(numerator, denominator))

let imaginaryUnit () : Expr =
    makeExpr (Native.sym_imaginary_unit())

let exp1 () : Expr =
    makeExpr (Native.sym_exp1())

let pi () : Expr =
    makeExpr (Native.sym_pi())

let zoo () : Expr =
    makeExpr (Native.sym_zoo())

let exp (arg: Expr) : Expr =
    makeExpr (Native.sym_exp (handle arg))

let log (arg: Expr) : Expr =
    makeExpr (Native.sym_log (handle arg))

let factorial (n: Expr) : Expr =
    makeExpr (Native.sym_factorial (handle n))

let subfactorial (arg: Expr) : Expr =
    makeExpr (Native.sym_subfactorial (handle arg))

let factorial2 (arg: Expr) : Expr =
    makeExpr (Native.sym_factorial2 (handle arg))

let risingFactorial (x: Expr) (k: Expr) : Expr =
    makeExpr (Native.sym_rising_factorial(handle x, handle k))

let fallingFactorial (x: Expr) (k: Expr) : Expr =
    makeExpr (Native.sym_falling_factorial(handle x, handle k))

let binomial (n: Expr) (k: Expr) : Expr =
    makeExpr (Native.sym_binomial(handle n, handle k))

let private nary (exprs: Expr list) (invoke: IntPtr * UIntPtr -> IntPtr) : Expr =
    let handles = exprs |> List.map handle |> List.toArray
    makeExpr (Core.naryRaw handles invoke)

let add (exprs: Expr list) : Expr =
    nary exprs Native.sym_add

let mul (exprs: Expr list) : Expr =
    nary exprs Native.sym_mul

let pow (baseExpr: Expr) (expExpr: Expr) : Expr =
    makeExpr (Native.sym_pow(handle baseExpr, handle expExpr))

let neg (expr: Expr) : Expr =
    use minusOne = integer -1L
    mul [ minusOne; expr ]

let sub (a: Expr) (b: Expr) : Expr =
    use negB = neg b
    add [ a; negB ]

let divide (a: Expr) (b: Expr) : Expr =
    use minusOne = integer -1L
    use inverse = pow b minusOne
    mul [ a; inverse ]

// ---------- parsing, printing, evaluation ----------

let str (expr: Expr) : string =
    Core.takeString (Native.sym_str (handle expr))

let srepr (expr: Expr) : string =
    Core.takeString (Native.sym_srepr (handle expr))

let latex (expr: Expr) : string =
    Core.takeString (Native.sym_latex (handle expr))

let sympify (text: string) : Expr =
    Core.withUtf8 text (fun p -> makeExpr (Native.sym_sympify p))

let parseExpr (text: string) : Expr =
    Core.withUtf8 text (fun p -> makeExpr (Native.sym_parse_expr p))

let parseExprEx (text: string) (flags: ParseFlags) : Expr =
    let rawFlags = Core.flagsValue flags
    Core.withUtf8 text (fun p -> makeExpr (Native.sym_parse_expr_ex(p, rawFlags)))

let evalf (digits: int) (expr: Expr) : Expr =
    makeExpr (Native.sym_evalf(handle expr, digits))

// ---------- expansion ----------

let defaultExpandOptions () : ExpandOptions =
    ExpandOptions()

let withModulus (options: ExpandOptions) (modulus: int64) : ExpandOptions =
    if obj.ReferenceEquals(options, null) then
        raise (SymError(SymStatus.InvalidArgument, "options is null"))
    let copy = options.Clone()
    copy.HasModulus <- true
    copy.Modulus <- modulus
    copy

let expand (expr: Expr) : Expr =
    makeExpr (Native.sym_expand (handle expr))

let expandWithOptions (options: ExpandOptions) (expr: Expr) : Expr =
    let opts = if obj.ReferenceEquals(options, null) then ExpandOptions() else options
    let raw = Core.optionsRaw opts
    let size = Marshal.SizeOf(typeof<ExpandOptionsRaw>)
    let p = Marshal.AllocHGlobal(size)
    try
        Marshal.StructureToPtr(box raw, p, false)
        makeExpr (Native.sym_expand_with_options(handle expr, p))
    finally
        Marshal.FreeHGlobal(p)

let expandMul (deep: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_expand_mul(handle expr, Core.flag deep))

let expandMultinomial (deep: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_expand_multinomial(handle expr, Core.flag deep))

let expandLog (deep: bool) (force: bool) (factor: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_expand_log(handle expr, Core.flag deep, Core.flag force, Core.flag factor))

let expandPowerBase (deep: bool) (force: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_expand_power_base(handle expr, Core.flag deep, Core.flag force))

let expandPowerExp (deep: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_expand_power_exp(handle expr, Core.flag deep))

let expandFunc (deep: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_expand_func(handle expr, Core.flag deep))

// ---------- assumptions ----------

let assumption (fact: string) (expr: Expr) : TriState =
    let result = Core.withUtf8 fact (fun p -> Native.sym_assumption(handle expr, p))
    Core.checkStatus ()
    match result with
    | 1 -> TriState.Yes
    | 0 -> TriState.No
    | -1 -> TriState.Unknown
    | _ -> raise (SymError(SymStatus.Internal, sprintf "unexpected assumption result: %d" result))

// ---------- boolean logic ----------

let booleanTrue () : Expr =
    makeExpr (Native.sym_boolean_true())

let booleanFalse () : Expr =
    makeExpr (Native.sym_boolean_false())

let asBoolean (expr: Expr) : Expr =
    makeExpr (Native.sym_as_boolean (handle expr))

let logicalNot (expr: Expr) : Expr =
    makeExpr (Native.sym_not (handle expr))

let logicalAnd (exprs: Expr list) : Expr =
    nary exprs Native.sym_and

let logicalOr (exprs: Expr list) : Expr =
    nary exprs Native.sym_or

let logicalXor (exprs: Expr list) : Expr =
    nary exprs Native.sym_xor

let logicalNand (exprs: Expr list) : Expr =
    nary exprs Native.sym_nand

let logicalNor (exprs: Expr list) : Expr =
    nary exprs Native.sym_nor

let logicalXnor (exprs: Expr list) : Expr =
    nary exprs Native.sym_xnor

let logicalExclusive (exprs: Expr list) : Expr =
    nary exprs Native.sym_exclusive

let implies (a: Expr) (b: Expr) : Expr =
    makeExpr (Native.sym_implies(handle a, handle b))

let equivalent (exprs: Expr list) : Expr =
    nary exprs Native.sym_equivalent

let ite (condition: Expr) (trueBranch: Expr) (falseBranch: Expr) : Expr =
    makeExpr (Native.sym_ite(handle condition, handle trueBranch, handle falseBranch))

let isLiteral (expr: Expr) : bool =
    Core.boolFromC (Native.sym_is_literal (handle expr))

let isNNF (simplify: bool) (expr: Expr) : bool =
    Core.boolFromC (Native.sym_is_nnf(handle expr, Core.flag simplify))

let isCNF (expr: Expr) : bool =
    Core.boolFromC (Native.sym_is_cnf (handle expr))

let isDNF (expr: Expr) : bool =
    Core.boolFromC (Native.sym_is_dnf (handle expr))

let isANF (expr: Expr) : bool =
    Core.boolFromC (Native.sym_is_anf (handle expr))

let toNNF (simplify: bool) (form: string) (expr: Expr) : Expr =
    Core.withUtf8 form (fun p ->
        makeExpr (Native.sym_to_nnf(handle expr, Core.flag simplify, p)))

let toCNF (simplify: bool) (force: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_to_cnf(handle expr, Core.flag simplify, Core.flag force))

let toDNF (simplify: bool) (force: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_to_dnf(handle expr, Core.flag simplify, Core.flag force))

let toANF (deep: bool) (expr: Expr) : Expr =
    makeExpr (Native.sym_to_anf(handle expr, Core.flag deep))

let eliminateImplications (form: string) (expr: Expr) : Expr =
    Core.withUtf8 form (fun p ->
        makeExpr (Native.sym_eliminate_implications(handle expr, p)))

let simplifyLogic (form: string) (deep: bool) (force: bool) (dontcare: Expr) (expr: Expr) : Expr =
    let dontcarePtr =
        if obj.ReferenceEquals(dontcare, null) then IntPtr.Zero
        else handle dontcare
    Core.withUtf8 form (fun p ->
        makeExpr (Native.sym_simplify_logic(handle expr, p, Core.flag deep, Core.flag force, dontcarePtr)))

let gateInputCount (expr: Expr) : int64 =
    Core.numberFromC (Native.sym_gateinputcount (handle expr))

// ---------- number theory ----------

let prime (n: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_prime n)

let primePi (n: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_primepi n)

let nextPrime (n: int64) (ith: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_nextprime(n, ith))

let prevPrime (n: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_prevprime n)

let primorial (n: int64) (nth: bool) : int64 =
    Core.numberFromC (Native.sym_ntheory_primorial(n, Core.flag nth))

let isPrime (n: int64) : bool =
    Core.boolFromC (Native.sym_ntheory_isprime n)

let factorInt (n: int64) : Factor[] =
    let count = Native.sym_ntheory_factorint(n, IntPtr.Zero, IntPtr.Zero, UIntPtr.Zero)
    Core.checkStatus ()
    if count < 0L then
        raise (SymError(SymStatus.InvalidArgument, "factorint failed"))
    if count = 0L then
        [||]
    else
        if count > int64 Int32.MaxValue then
            raise (SymError(SymStatus.Internal, "result is too large for a managed array"))
        let capacity = int count
        let primes = Array.zeroCreate<int64> capacity
        let exponents = Array.zeroCreate<int64> capacity
        let mutable pPin = Unchecked.defaultof<GCHandle>
        let mutable ePin = Unchecked.defaultof<GCHandle>
        try
            pPin <- GCHandle.Alloc(primes, GCHandleType.Pinned)
            ePin <- GCHandle.Alloc(exponents, GCHandleType.Pinned)
            let written = Native.sym_ntheory_factorint(n, pPin.AddrOfPinnedObject(), ePin.AddrOfPinnedObject(), UIntPtr(uint64 capacity))
            Core.checkStatus ()
            if written < 0L then
                raise (SymError(SymStatus.InvalidArgument, "factorint failed"))
            let length = int written
            Array.init length (fun i -> { Prime = primes.[i]; Exponent = exponents.[i] })
        finally
            if pPin.IsAllocated then pPin.Free()
            if ePin.IsAllocated then ePin.Free()

let divisors (n: int64) : int64[] =
    let count = Native.sym_ntheory_divisors(n, IntPtr.Zero, UIntPtr.Zero)
    Core.checkStatus ()
    if count < 0L then
        raise (SymError(SymStatus.InvalidArgument, "divisors failed"))
    if count = 0L then
        [||]
    else
        if count > int64 Int32.MaxValue then
            raise (SymError(SymStatus.Internal, "result is too large for a managed array"))
        let capacity = int count
        let values = Array.zeroCreate<int64> capacity
        let pin = GCHandle.Alloc(values, GCHandleType.Pinned)
        try
            let written = Native.sym_ntheory_divisors(n, pin.AddrOfPinnedObject(), UIntPtr(uint64 capacity))
            Core.checkStatus ()
            if written < 0L then
                raise (SymError(SymStatus.InvalidArgument, "divisors failed"))
            let length = int written
            if length = capacity then
                values
            else
                Array.sub values 0 length
        finally
            pin.Free()

let totient (n: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_totient n)

let mobius (n: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_mobius n)

let symmetricResidue (a: int64) (m: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_symmetric_residue(a, m))

let crt (moduli: int64[]) (residues: int64[]) (symmetric: bool) (check: bool) : CrtResult =
    if isNull moduli || isNull residues then
        raise (SymError(SymStatus.InvalidArgument, "moduli and residues must not be null"))
    if moduli.Length <> residues.Length then
        raise (SymError(SymStatus.InvalidArgument, "moduli and residues must have the same length"))
    let callNative (moduliPtr: IntPtr) (residuesPtr: IntPtr) (count: UIntPtr) : CrtResult =
        let outResidue = Marshal.AllocHGlobal(8)
        let outModulus = Marshal.AllocHGlobal(8)
        try
            Marshal.WriteInt64(outResidue, 0L)
            Marshal.WriteInt64(outModulus, 0L)
            let found = Native.sym_ntheory_crt(
                            moduliPtr,
                            residuesPtr,
                            count,
                            Core.flag symmetric,
                            Core.flag check,
                            outResidue,
                            outModulus)
            Core.checkStatus ()
            if found < 0 then
                raise (SymError(SymStatus.InvalidArgument, "crt failed"))
            if found <> 0 then
                { Found = true; Residue = Marshal.ReadInt64(outResidue); Modulus = Marshal.ReadInt64(outModulus) }
            else
                { Found = false; Residue = 0L; Modulus = 0L }
        finally
            Marshal.FreeHGlobal(outResidue)
            Marshal.FreeHGlobal(outModulus)
    if moduli.Length = 0 then
        callNative IntPtr.Zero IntPtr.Zero UIntPtr.Zero
    else
        let mutable mPin = Unchecked.defaultof<GCHandle>
        let mutable rPin = Unchecked.defaultof<GCHandle>
        try
            mPin <- GCHandle.Alloc(moduli, GCHandleType.Pinned)
            rPin <- GCHandle.Alloc(residues, GCHandleType.Pinned)
            callNative (mPin.AddrOfPinnedObject()) (rPin.AddrOfPinnedObject()) (UIntPtr(uint64 moduli.Length))
        finally
            if mPin.IsAllocated then mPin.Free()
            if rPin.IsAllocated then rPin.Free()

/// <summary>
/// Solve a system of congruences. Unlike <see cref="crt"/>, the C ABI
/// argument order is residues first, then moduli, and there is no check
/// flag: inconsistent systems return Found=false, while an empty system is
/// a C ABI domain error (SymError with Status=Domain).
/// </summary>
let solveCongruence (residues: int64[]) (moduli: int64[]) (symmetric: bool) : CrtResult =
    if isNull residues || isNull moduli then
        raise (SymError(SymStatus.InvalidArgument, "residues and moduli must not be null"))
    if residues.Length <> moduli.Length then
        raise (SymError(SymStatus.InvalidArgument, "residues and moduli must have the same length"))
    let callNative (residuesPtr: IntPtr) (moduliPtr: IntPtr) (count: UIntPtr) : CrtResult =
        let outResidue = Marshal.AllocHGlobal(8)
        let outModulus = Marshal.AllocHGlobal(8)
        try
            Marshal.WriteInt64(outResidue, 0L)
            Marshal.WriteInt64(outModulus, 0L)
            let found = Native.sym_ntheory_solve_congruence(
                            residuesPtr,
                            moduliPtr,
                            count,
                            Core.flag symmetric,
                            outResidue,
                            outModulus)
            Core.checkStatus ()
            if found < 0 then
                raise (SymError(SymStatus.InvalidArgument, "solve_congruence failed"))
            if found <> 0 then
                { Found = true; Residue = Marshal.ReadInt64(outResidue); Modulus = Marshal.ReadInt64(outModulus) }
            else
                { Found = false; Residue = 0L; Modulus = 0L }
        finally
            Marshal.FreeHGlobal(outResidue)
            Marshal.FreeHGlobal(outModulus)
    if residues.Length = 0 then
        callNative IntPtr.Zero IntPtr.Zero UIntPtr.Zero
    else
        let mutable rPin = Unchecked.defaultof<GCHandle>
        let mutable mPin = Unchecked.defaultof<GCHandle>
        try
            rPin <- GCHandle.Alloc(residues, GCHandleType.Pinned)
            mPin <- GCHandle.Alloc(moduli, GCHandleType.Pinned)
            callNative (rPin.AddrOfPinnedObject()) (mPin.AddrOfPinnedObject()) (UIntPtr(uint64 residues.Length))
        finally
            if rPin.IsAllocated then rPin.Free()
            if mPin.IsAllocated then mPin.Free()

let legendreSymbol (a: int64) (p: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_legendre_symbol(a, p))

let jacobiSymbol (m: int64) (n: int64) : int64 =
    Core.numberFromC (Native.sym_ntheory_jacobi_symbol(m, n))
