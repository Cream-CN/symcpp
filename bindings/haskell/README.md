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

## 字符串编码与默认参数

- 所有 C 字符串按 **UTF-8** 显式编解码（`withUtf8CString` /
  `peekUtf8CString`），不依赖进程 `localeEncoding`；非 ASCII 符号名可原样
  往返。
- Haskell 没有默认参数语法，因此 `evalf`（位数）、`primorial`（`nth`）、
  `isNNF`/`toNNF`（`simplify`）、`toANF`（`deep`）等均需显式传参。调用方
  应与 C++ 默认值保持一致：`evalf` 用 `15`，`primorial` 的 `nth=True`，
  `isNNF`/`toNNF` 的 `simplify=True`，`toANF` 的 `deep=True`。
- 空 n-ary 列表（如 `add []`、`andE []`）按 C ABI 返回代数/布尔恒等元
  （`0`、`1`、`True`、`False` 等）；空 `crt [] []` 成功返回 `Just (0, 1)`。
