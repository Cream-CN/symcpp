# SymC++ Swift 绑定

基于 `symcpp_c_shared` 提供的 C ABI（[`include/symcpp/symcpp.h`](../../include/symcpp/symcpp.h)）的 SwiftPM 包，不嵌入 Python 或 C++ 类型。

- Swift 库：`SymCpp`（`Expr`、命名空间 `Sym`、`ExpandOptions`、`ParseFlags`、`Factor`、`CrtResult`、`TriState`、`SymError` 等）
- C 模块：`CSymCpp`（`Sources/CSymCpp/include/module.modulemap` + shim 头，直接重导出仓库 C ABI 并链接 `symcpp_c`）
- 要求：Swift 5.9+（已在 Swift 6.0.3 / Ubuntu 22.04 验证）和已构建的 `libsymcpp_c.so`（或平台对应的共享库）

## 构建与运行

先在仓库根目录构建共享库：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_SHARED=ON
cmake --build build --target symcpp_c_shared
```

再运行 Swift 绑定测试和示例：

```bash
make -C bindings/swift SYMCPP_LIB_DIR="$PWD/build" test example
```

若 `swift` 不在 `PATH` 中，可显式指定：

```bash
make -C bindings/swift SWIFT=/opt/swift-6.0.3/usr/bin/swift \
  SYMCPP_LIB_DIR="$PWD/build" test example
```

`Makefile` 会自动向 SwiftPM 传递 `-Xlinker -L$SYMCPP_LIB_DIR` 与 `-Xlinker -rpath ...`，并在运行时设置 `LD_LIBRARY_PATH`。也可以直接用 SwiftPM：

```bash
swift build --package-path bindings/swift -c release \
  -Xlinker -L"$PWD/build" -Xlinker -rpath -Xlinker "$PWD/build"
```

## 使用示例

```swift
import SymCpp

let x = try Sym.symbol("x")
let expr = try Sym.pow(try Sym.add(x, try Sym.integer(1)), try Sym.integer(2))
let expanded = try expr.expand()
print(try expanded.str())        // x**2 + 2*x + 1
print(try expanded.latex())      // x^{2} + 2 x + 1
let pi = try Sym.evalf(try Sym.pi(), digits: 20)
print(try pi.str())              // 3.1415926535897932385
```

`Expr` 拥有底层句柄，`deinit` 自动释放；也可显式 `close()`（幂等）。关闭后再调用任何 API 抛 `SymError(status: .invalidArgument, ...)`，`description` 返回 `<error>`。

## API 覆盖

- **核心**：`symbol`、`integer`、`rational`、`imaginaryUnit`、`exp1`、`pi`、`zoo`、`exp`、`log`、`factorial`、`subfactorial`、`factorial2`、`risingFactorial`、`fallingFactorial`、`binomial`、`add`、`mul`、`pow`、`neg`、`sub`、`divide`、`str`、`srepr`、`latex`、`sympify`、`parseExpr`、`parseExprEx`、`evalf`。
- **展开**：`defaultExpandOptions`、`withModulus`、`expand`、`expandWithOptions`、`expandMul`、`expandMultinomial`、`expandLog`、`expandPowerBase`、`expandPowerExp`、`expandFunc`；`ExpandOptions` 完整映射 16 个 C 结构体字段。
- **默认值**：`evalf` 默认 15 位；`primorial` 默认 `nth: true`；`dra`/`drm` 默认 `base: 10`；`isNnf`/`toNnf` 默认 `simplify: true`；`toAnf` 默认 `deep: true`；`crt([], [])` 返回 `residue = 0, modulus = 1`，`solveCongruence([], [])` 返回域错误。
- **假设**：`assumption`（返回 `TriState.yes/no/unknown`）。
- **逻辑**：`booleanTrue`/`booleanFalse`、`asBoolean`、`logicalNot`、`logicalAnd`/`logicalOr`/`logicalXor`/`logicalNand`/`logicalNor`/`logicalXnor`/`logicalExclusive`/`equivalent`/`implies`/`ite`、`isLiteral`/`isNnf`/`isCnf`/`isDnf`/`isAnf`、`toNnf`/`toCnf`/`toDnf`/`toAnf`、`eliminateImplications`、`simplifyLogic`、`conjuncts`/`disjuncts`、`gateInputCount`、`termToInteger`/`integerToTerm`。
- **数论**：完整覆盖当前 C ABI 数论切片，包括素数生成/计数、`isPrime`/`isSquare`/`isMersennePrime`、`factorInt`、`primeFactors`、`divisors`/`properDivisors`、`divisorCount`/`divisorSigma`（`divisorCount` 默认 `modulus: 1` 统计全部约数，传 `0` 返回 0）、`multiplicity`/`multiplicityInFactorial`、`totient`/`reducedTotient`/`primenu`/`primeOmega`/`mobius`/`core`、完全数/丰数/亏数/亲和数/Carmichael 判定与 `abundance`/`dra`/`drm`、`symmetricResidue`、`crt`/`solveCongruence`、`nOrder`、`primitiveRoot`/`isPrimitiveRoot`、`legendreSymbol`/`jacobiSymbol`、`quadraticResidues`/`isQuadResidue`、`sqrtMod`/`sqrtModIter`、`digits`/`isPalindromic`。
- **便捷方法**：`Expr.str()`、`srepr()`、`latex()`、`evalf(_:)`、`expand()`、`expandWithOptions(_:)`、`expandMul(_:)`、`expandMultinomial(_:)`、`expandLog(...)`、`expandPowerBase(...)`、`expandPowerExp(_:)`、`expandFunc(_:)`、`assumption(_:)`。
- **错误处理**：所有 C ABI 失败转换为 `SymError`，包含 `SymStatus`（`ok`/`invalidArgument`/`domain`/`outOfMemory`/`notImplemented`/`internalError`）与 C 状态消息，绑定层不改写 C ABI 状态码。Swift 侧在调用前额外检查已关闭表达式、nil 文本/符号/假设、`crt`/`solveCongruence` 长度不一致、负位宽与 `Int32` 溢出；`digits` 非法进制、`termToInteger` 非二进制串、数值越界等输入由 C ABI 以 `domain`/`invalidArgument` 状态返回（例如 `digits(123, base: 1)` 为 `domain`）。空 `crt` 与 C ABI 一致返回 `(0, 1)`，空 `solveCongruence` 返回域错误。

## 边界与线程约定

- 测试覆盖闭合表达式重复 `close()`、释放后使用（算术/阶乘/`str`/`evalf`/`assumption`/逻辑/展开/数组）、空数组恒等（`add([])=0`、`mul([])=1` 以及空 `and/or/xor/nand/nor/xnor/exclusive/equivalent` 的 C ABI 恒等结果）、nil 文本/符号/假设、非法解析输入与未知 flag、模数 0 展开错误、`crt` 空输入返回 `(0, 1)` / 对称解 / `check=false` / 无解 / 长度不匹配、`solveCongruence` 空输入返回域错误 / 对称解 / 无解、`termToInteger` 非二进制字符/空串/溢出、负位宽与负值、`integerToTerm` 位宽不足、无原根返回 `nil`、无平方根返回 `nil`、`digits` 非默认进制/0/负数标记位，以及各错误的显式 `SymStatus`。
- SymC++ 内部缓存与单例**不保证线程安全**：Swift 绑定不加锁，调用方须保证单线程或自行加锁。不要跨线程同时访问同一 `Expr` 的底层 C ABI 调用。
- `Expr` 关闭后其句柄不再可用；不要依赖 `deinit` 的线程或时机，长期运行请显式 `close()`。

## 目录结构

```text
bindings/swift/
├── Package.swift
├── Makefile
├── README.md
├── Sources/CSymCpp/include/   # module.modulemap + C ABI shim 头
├── Sources/SymCpp/            # Swift 封装（Types/CSupport/Expr/Sym/SymLogic/SymNTheory）
├── Tests/SymCppTests/main.swift
└── Examples/Basic/main.swift
```
