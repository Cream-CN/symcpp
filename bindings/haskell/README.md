# SymC++ Haskell binding

Haskell FFI bindings over the shared SymC++ C ABI (`src/SymCpp.hs`).

## Build and test

Build the shared C library first, then compile with GHC (GHC 9.x). On
Debian/Ubuntu the GHC linker needs `libgmp-dev` (e.g. `sudo apt-get install
ghc libgmp-dev`).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_TESTS=OFF
cmake --build build --target symcpp_c_shared

mkdir -p bindings/haskell/build
ghc -O2 -Wall -ibindings/haskell/src \
  -outputdir bindings/haskell/build \
  bindings/haskell/tests/Main.hs \
  -L"$PWD/build" -lsymcpp_c \
  -o bindings/haskell/build/symcpp-test
LD_LIBRARY_PATH="$PWD/build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  bindings/haskell/build/symcpp-test
```

The example uses the same flags:

```bash
ghc -O1 -Wall -ibindings/haskell/src -outputdir bindings/haskell/build \
  bindings/haskell/examples/Basic.hs \
  -L"$PWD/build" -lsymcpp_c -o bindings/haskell/build/symcpp-example
LD_LIBRARY_PATH="$PWD/build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  bindings/haskell/build/symcpp-example
```

On Windows use the MSYS2 UCRT GHC and add the build directory to `PATH`
instead of `LD_LIBRARY_PATH`. A Cabal file (`symcpp.cabal`) is also provided; its
`extra-lib-dirs` points at `../../build`.

## API

Import qualified to avoid clashes with `Prelude`:

```haskell
import qualified SymCpp as S
```

- `Expr` owns an opaque handle released by a `ForeignPtr` finalizer.
- Fallible operations return `IO (Either SymError Expr)` (or `Either SymError
  Bool`/`Int64`/`String`), where `SymError` carries the C ABI status code and
  message.
- Core: `symbol`, `integer`, `rational`, `imaginaryUnit`, `exp1`, `pi`, `zoo`,
  `exp`, `log`, `factorial`, `subfactorial`, `factorial2`, `risingFactorial`,
  `fallingFactorial`, `binomial`, `add`, `mul`, `pow`, `sub`, `divide`, `neg`.
- Parsing/printing/evaluation: `sympify`, `parseExpr`, `parseExprEx` with
  `ParseFlag` (`ParseImplicit`, `ParseConvertXor`, `ParseRational`), `toString`,
  `toSRepr`, `toLaTeX`, `evalf`.
- Expansion: `expand`, `expandWithOptions` with `ExpandOptions` /
  `defaultExpandOptions` (including `optModulus`), `expandMul`,
  `expandMultinomial`, `expandLog`, `expandPowerBase`, `expandPowerExp`,
  `expandFunc`.
- Assumptions: `assumption` returning `Either SymError (Maybe Bool)`.
- Logic: boolean constructors (`booleanTrue`, `booleanFalse`, `asBoolean`,
  `notE`, `andE`, `orE`, `xorE`, `nandE`, `norE`, `xnorE`, `exclusiveE`,
  `implies`, `equivalent`, `ite`), predicates (`isLiteral`, `isNNF`, `isCNF`,
  `isDNF`, `isANF`), conversions (`toNNF`, `toCNF`, `toDNF`, `toANF`,
  `eliminateImplications`, `simplifyLogic`, `gateInputCount`).
- Number theory: `prime`, `primePi`, `nextPrime`, `prevPrime`, `primorial`,
  `isPrime`, `factorInt`, `divisors`, `totient`, `mobius`, `symmetricResidue`,
  `crt`, `legendreSymbol`, `jacobiSymbol`.

SymC++ is not thread-safe internally; invoke it from one Haskell thread at a
time (or guard calls with an `MVar`).
