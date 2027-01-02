# SymC++ F# 绑定

基于 `libsymcpp_c` 共享库导出的 C ABI（[`include/symcpp/symcpp.h`](../../include/symcpp/symcpp.h)），
提供 F# 函数式安全封装（顶层模块 `SymCpp`）。不依赖 Python 解释器、NuGet 包或
第三方测试框架，仅依赖 .NET SDK 与系统原生共享库。

## 目录结构

- [`src/SymCpp.fsproj`](src/SymCpp.fsproj)：库项目，`AssemblyName` 为 `SymCpp`。
  Windows 上同时以 `net10.0;net472` 为目标（覆盖 .NET 10 与 .NET Framework 4.7.2+），
  其他平台默认仅 `net10.0`（`net472` 需要 Windows 的 .NET Framework 参考程序集）。
- [`src/Native.fs`](src/Native.fs)：`DllImport` 原始声明，与 `symcpp.h` 一一对应。
- [`src/SymCpp.fs`](src/SymCpp.fs)：全部类型与安全封装：
  `SymStatus`、`SymError`、`TriState`、`ParseFlags`、`ExpandOptions`、`Factor`、
  `CrtResult`、`Expr` 类以及构造/算术/解析/展开/假设/逻辑/数论函数。
- [`tests/Tests.fsproj`](tests/Tests.fsproj) / [`tests/Program.fs`](tests/Program.fs)：
  控制台断言测试程序。
- [`examples/Basic.fsproj`](examples/Basic.fsproj) / [`examples/Program.fs`](examples/Program.fs)：
  基础用法示例。

## 工具链与原生库

- 需要能构建 `net10.0` 的 .NET SDK（本机验证使用 .NET SDK `11.0.101`，包含
  .NET 10 运行时、F# 编译器与引用包）；在 Windows 上构建 `net472` 还需要
  .NET Framework 4.7.2+ 参考程序集（本机存在 `v4.7.2` 至 `v4.8.1`，已验证可离线编译）。
- 需要先构建原生共享库 `symcpp_c`（Linux 为 `libsymcpp_c.so`，Windows 为
  `symcpp_c.dll`）。Linux 上可执行：

  ```bash
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_SHARED=ON
  cmake --build build --target symcpp_c_shared
  ```

  Windows 上可使用仓库的 CMake 构建，或使用已有 MSYS2/MinGW g++ 手动编译
  `src/` 下全部源文件（含 `src/capi/symcpp_c.cpp`）为 `symcpp_c.dll`。运行时需保证
  `symcpp_c.dll` 在可执行文件同目录或 `PATH` 中（Linux 下通过
  `LD_LIBRARY_PATH="$PWD/build"` 指定）。

## 构建与测试

在仓库根目录执行。Linux（仅 `net10.0`）：

```bash
dotnet build bindings/fsharp/tests/Tests.fsproj -c Release
LD_LIBRARY_PATH="$PWD/build" \
  dotnet bindings/fsharp/tests/bin/Release/net10.0/SymCppTests.dll
```

Windows（同时验证 `net10.0` 与 `net472`）：

```powershell
$env:PATH = "$PWD\build\windows;$env:PATH"   # 或把 symcpp_c.dll 放到输出目录
dotnet build bindings\fsharp\tests\Tests.fsproj -c Release
dotnet bindings\fsharp\tests\bin\Release\net10.0\SymCppTests.dll
bindings\fsharp\tests\bin\Release\net472\SymCppTests.exe
```

构建并运行示例：

```bash
dotnet build bindings/fsharp/examples/Basic.fsproj -c Release
LD_LIBRARY_PATH="$PWD/build" dotnet bindings/fsharp/examples/bin/Release/net10.0/Basic.dll
# Windows 另可运行 bindings\fsharp\examples\bin\Release\net472\Basic.exe
```

示例实际输出：

```text
expr: (x + 1)**2
expanded: x**2 + 2*x + 1
latex: x^{2} + 2 x + 1
pi: 3.1415926535897932385
```

测试实际输出：`symcpp F# binding tests passed (105 checks)`（Linux `.NET SDK 10.0.405` `net10.0` 通过；Windows `net10.0` 与 `net472` 历史验证通过）。

## 使用示例

```fsharp
open SymCpp

let demo () =
    use x = symbol "x"
    use one = integer 1L
    use two = integer 2L
    use sum = add [ x; one ]
    use expr = pow sum two
    use expanded = expand expr

    printfn "%s" (expr.Str())          // (x + 1)**2
    printfn "%s" (expr.SRepr())        // Pow(Add(Integer(1), Symbol('x')), Integer(2))
    printfn "%s" (expr.LaTeX())        // \left(x + 1\right)^{2}
    printfn "%s" (expanded.Str())      // x**2 + 2*x + 1
    printfn "%s" (expanded.LaTeX())    // x^{2} + 2 x + 1

    let parsed = parseExprEx "2x^2" (ParseFlags.Implicit ||| ParseFlags.ConvertXor)
    printfn "%s" (parsed.Str())        // 2*x**2
    parsed.Close()

    let options = withModulus (defaultExpandOptions ()) 5L
    use input = parseExpr "(3*x + 1)**2"
    use modded = input |> expandWithOptions options
    printfn "%s" (modded.Str())        // 4*x**2 + x + 1

    use piExpr = pi ()
    use value = piExpr |> evalf 20
    printfn "%s" (value.Str())         // 3.1415926535897932385
    printfn "%b" (assumption "positive" (integer 2L) = TriState.Yes)
```

## 接口覆盖

- **构造与算术**：`symbol`、`integer`、`rational`、`imaginaryUnit`、`exp1`、`pi`、
  `zoo`、`exp`、`log`、`factorial`、`subfactorial`、`factorial2`、`risingFactorial`、
  `fallingFactorial`、`binomial`、`add`（列表）、`mul`（列表）、`pow`，以及便捷的
  `neg`、`sub`、`divide`。
- **打印、解析与求值**：`str`、`srepr`、`latex` 函数与 `Expr.Str()`/`SRepr()`/`LaTeX()`、
  `Expr.ToString()`、`sympify`、`parseExpr`、`parseExprEx`（`ParseFlags.Implicit`、
  `ConvertXor`、`Rational`）、`evalf digits expr`（`digits >= 1`，否则抛 `SymError`）。
- **展开**：`expand`、`expandWithOptions options expr`、`expandMul deep expr`、
  `expandMultinomial deep expr`、`expandLog deep force factor expr`、
  `expandPowerBase deep force expr`、`expandPowerExp deep expr`、`expandFunc deep expr`；
  `ExpandOptions` 字段对应 `sym_expand_options_t`，`defaultExpandOptions ()` 给出
  默认选项，`withModulus options m` 返回设置了 `HasModulus`/`Modulus` 的副本。
  原始结构体为顺序布局（15 个 `int` 后接 `int64 Modulus`，大小 72 字节、`Modulus`
  偏移 64），已由模数展开测试覆盖。
- **假设**：`assumption fact expr` 返回 `TriState`（`Yes`/`No`/`Unknown`）；未知谓词
  或错误时抛 `SymError`。
- **逻辑**：`booleanTrue`、`booleanFalse`、`asBoolean`、`logicalNot`、`logicalAnd`、
  `logicalOr`、`logicalXor`、`logicalNand`、`logicalNor`、`logicalXnor`、
  `logicalExclusive`、`implies`、`equivalent`、`ite`（多元函数接收 `Expr list`）；
  谓词 `isLiteral`、`isNNF simplify expr`、`isCNF`、`isDNF`、`isANF`；转换
  `toNNF simplify form expr`、`toCNF simplify force expr`、`toDNF simplify force expr`、
  `toANF deep expr`、`eliminateImplications form expr`、
  `simplifyLogic form deep force dontcare expr`、`gateInputCount expr`。
- **数论**：`prime`、`primePi`、`nextPrime`、`prevPrime`、`primorial`、`isPrime`、
  `factorInt`（返回 `Factor[]` 记录数组）、`divisors`（返回 `int64[]`）、`totient`、
  `mobius`、`symmetricResidue`、`crt moduli residues symmetric check`（返回
  `CrtResult` 记录，`Found = false` 表示无解，长度不一致或空输入抛 `SymError`）、
  `legendreSymbol`、`jacobiSymbol`。`factorInt`/`divisors` 内部先调用 C ABI 查询
  数量，再固定托管数组填充。

## 内存、错误与线程约定

- `Expr` 类持有 `sym_expr_t*` 句柄，实现 `IDisposable` 并有终结器兜底：
  `Close()`（或 `(expr :> IDisposable).Dispose()`）立即调用 `sym_expr_free` 且可重复
  调用；`use` 绑定会在作用域结束时释放。已关闭表达式或 `null` 传给包装函数会抛
  `SymError(SymStatus.InvalidArgument, ...)`。
- C ABI 返回非 `SYM_OK` 状态时统一抛 `SymError`（带 `Status` 与状态消息）；字符串
  参数与返回值均由绑定手动按 UTF-8 分配/读取，返回值使用后调用 `sym_string_free`。
- SymC++ 内部缓存与表达式单例不保证线程安全；本绑定与其它语言绑定一致，
  **默认调用方为单线程，或自行对所有 SymC++ 调用加锁**。.NET 终结器可能在线程池 /
  GC 线程运行，因此多线程或长期运行程序应显式调用 `Close()` 或用 `use` 管理
  `Expr` 生命周期，避免依赖终结器释放句柄。

## Windows 验证记录

- 环境：Windows PC，.NET SDK `11.0.101`，运行时包含 `10.0.14/10.0.15/10.0.16`
  与 `11.0.1`；参考程序集 `v4.7.2`、`v4.8.1` 等存在；使用已有 MSYS2 UCRT64
  g++ 16.2.0 构建 `build\windows\symcpp_c.dll`。
- 绑定测试：`net10.0` 与 `net472` 均输出
  `symcpp F# binding tests passed (105 checks)`，覆盖构造/算术/打印/解析/展开
  （含模数选项）/假设/逻辑/数论、异常路径、`crt` 无解与长度不匹配、`Close()`/`Dispose()`
  后使用抛错、重复释放与 `null` 表达式等。
- 示例：`net10.0` 与 `net472` 均编译并运行成功，输出见上文。
