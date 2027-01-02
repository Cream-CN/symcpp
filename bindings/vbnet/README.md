# SymC++ VB.NET 绑定

基于 `libsymcpp_c` 共享库导出的 C ABI（[`include/symcpp/symcpp.h`](../../include/symcpp/symcpp.h)），
提供 VB.NET 安全封装（命名空间 `SymCpp`，模块 `Sym`）。不依赖 Python 解释器、
NuGet 包或第三方测试框架，仅依赖 .NET SDK 与系统原生共享库。

## 目录结构

- [`src/SymCpp.vbproj`](src/SymCpp.vbproj)：库项目，`AssemblyName` 为 `SymCpp`。
  Windows 上同时以 `net10.0;net472` 为目标（覆盖 .NET 10 与 .NET Framework 4.7.2+），
  其他平台默认仅 `net10.0`（`net472` 需要 Windows 的 .NET Framework 参考程序集）。
- [`src/Native.vb`](src/Native.vb)：`DllImport` 原始声明，与 `symcpp.h` 一一对应。
- [`src/Core.vb`](src/Core.vb)：UTF-8 字符串封送、状态检查、错误包装与通用辅助。
- [`src/Types.vb`](src/Types.vb)：`SymStatus`、`SymError`、`TriState`、`ParseFlags`、
  `ExpandOptions`、`Factor`、`CrtResult` 及 `sym_expand_options_t` 的原始布局结构。
- [`src/Expr.vb`](src/Expr.vb)：`Expr` 句柄类（`IDisposable`、终结器兜底、打印与
  展开方法、算术运算符）。
- [`src/Sym.vb`](src/Sym.vb)：`Sym` 模块 API：构造、算术、解析/打印/求值、展开、
  假设、逻辑与数论封装。
- [`tests/SymCppTests.vbproj`](tests/SymCppTests.vbproj) / [`tests/Program.vb`](tests/Program.vb)：
  控制台断言测试程序。
- [`examples/Basic.vbproj`](examples/Basic.vbproj) / [`examples/Program.vb`](examples/Program.vb)：
  基础用法示例。

## 工具链与原生库

- 需要能构建 `net10.0` 的 .NET SDK（本机验证使用 .NET SDK `11.0.101`，包含
  .NET 10 运行时、VB.NET 编译器与引用包）；在 Windows 上构建 `net472` 还需要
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
dotnet build bindings/vbnet/tests/SymCppTests.vbproj -c Release
LD_LIBRARY_PATH="$PWD/build" \
  dotnet bindings/vbnet/tests/bin/Release/net10.0/SymCppTests.dll
```

Windows（同时验证 `net10.0` 与 `net472`）：

```powershell
$env:PATH = "$PWD\build\windows;$env:PATH"   # 或把 symcpp_c.dll 放到输出目录
dotnet build bindings\vbnet\tests\SymCppTests.vbproj -c Release
dotnet bindings\vbnet\tests\bin\Release\net10.0\SymCppTests.dll
bindings\vbnet\tests\bin\Release\net472\SymCppTests.exe
```

构建并运行示例：

```bash
dotnet build bindings/vbnet/examples/Basic.vbproj -c Release
LD_LIBRARY_PATH="$PWD/build" dotnet bindings/vbnet/examples/bin/Release/net10.0/Basic.dll
# Windows 另可运行 bindings\vbnet\examples\bin\Release\net472\Basic.exe
```

示例实际输出：

```text
expr: (x + 1)**2
expanded: x**2 + 2*x + 1
latex: x^{2} + 2 x + 1
pi: 3.1415926535897932385
```

测试实际输出：`symcpp VB.NET binding tests passed (113 checks)`（Linux `.NET SDK 10.0.405` `net10.0` 通过；Windows `net10.0` 与 `net472` 历史验证通过）。

## 使用示例

```vb
Imports System
Imports SymCpp

Module Demo
    Sub Main()
        Dim x As Expr = Sym.Symbol("x")
        Dim one As Expr = Sym.IntegerValue(1)
        Dim two As Expr = Sym.IntegerValue(2)
        Dim sum As Expr = Sym.Add(x, one)
        Dim expr As Expr = Sym.Pow(sum, two)
        Dim expanded As Expr = expr.Expand()

        Console.WriteLine(expr.Str())        ' (x + 1)**2
        Console.WriteLine(expr.SRepr())      ' Pow(Add(Integer(1), Symbol('x')), Integer(2))
        Console.WriteLine(expr.LaTeX())      ' \left(x + 1\right)^{2}
        Console.WriteLine(expanded.Str())    ' x**2 + 2*x + 1
        Console.WriteLine(expanded.LaTeX())  ' x^{2} + 2 x + 1

        Dim parsed As Expr = Sym.ParseExprEx("2x^2", CType(ParseFlags.Implicit Or ParseFlags.ConvertXor, ParseFlags))
        Console.WriteLine(parsed.Str())      ' 2*x**2

        Dim options As ExpandOptions = Sym.WithModulus(Sym.DefaultExpandOptions(), 5)
        Dim input As Expr = Sym.ParseExpr("(3*x + 1)**2")
        Dim modded As Expr = Sym.ExpandWithOptions(input, options)
        Console.WriteLine(modded.Str())      ' 4*x**2 + x + 1

        Dim piExpr As Expr = Sym.Pi()
        Dim value As Expr = piExpr.Evalf(20)
        Console.WriteLine(value.Str())       ' 3.1415926535897932385
        Console.WriteLine(Sym.Assumption(Sym.IntegerValue(2), "positive") = TriState.Yes)

        value.Close() : piExpr.Close() : modded.Close() : input.Close() : parsed.Close()
        expanded.Close() : expr.Close() : sum.Close() : two.Close() : one.Close() : x.Close()
    End Sub
End Module
```

> VB 关键字差异：`Integer` 与 `Sub` 是保留字，因此对应封装命名为
> `Sym.IntegerValue` 与 `Sym.Subtract`；其余名称与 C# 版本保持相同风格
> （PascalCase）。`Expr` 同样重载了 `+`、`-`（二元/一元）、`*`、`/` 运算符。

## 接口覆盖

- **构造与算术**：`Sym.Symbol`、`IntegerValue`、`Rational`、`ImaginaryUnit`、`Exp1`、
  `Pi`、`Zoo`、`Exp`、`Log`、`Factorial`、`Subfactorial`、`Factorial2`、
  `RisingFactorial`、`FallingFactorial`、`Binomial`、`Add`、`Mul`、`Pow`，以及便捷的
  `Neg`、`Subtract`、`Divide`；`Expr` 还重载了 `+`、`-`（二元/一元）、`*`、`/`。
- **打印、解析与求值**：`Expr.Str`/`SRepr`/`LaTeX` 与 `Sym.ToStr`/`ToSRepr`/`ToLaTeX`、
  `Expr.ToString()`、`Sympify`、`ParseExpr`、`ParseExprEx`（`ParseFlags.Implicit`、
  `ConvertXor`、`Rational`）、`Evalf`（`digits >= 1`，否则抛 `SymError`）。
- **展开**：`Expand`、`ExpandWithOptions`、`ExpandMul`、`ExpandMultinomial`、
  `ExpandLog`、`ExpandPowerBase`、`ExpandPowerExp`、`ExpandFunc`；
  `ExpandOptions` 字段对应 `sym_expand_options_t`，`Sym.DefaultExpandOptions()` 给出
  默认值，`Sym.WithModulus(options, m)` 返回设置了 `HasModulus`/`Modulus` 的副本。
  原始结构体为顺序布局（15 个 `Integer` 后接 `Long Modulus`，大小 72 字节、`Modulus`
  偏移 64），已由模数展开测试覆盖。
- **假设**：`Sym.Assumption(expr, fact)` / `expr.Assumption(fact)` 返回 `TriState`
  （`Yes`/`No`/`Unknown`）；未知谓词或错误时抛 `SymError`。
- **逻辑**：`BooleanTrue`、`BooleanFalse`、`AsBoolean`、`LogicalNot`、`LogicalAnd`、
  `LogicalOr`、`LogicalXor`、`LogicalNand`、`LogicalNor`、`LogicalXnor`、
  `LogicalExclusive`、`Implies`、`Equivalent`、`Ite`；谓词 `IsLiteral`、`IsNNF`、
  `IsCNF`、`IsDNF`、`IsANF`；转换 `ToNNF`、`ToCNF`、`ToDNF`、`ToANF`、
  `EliminateImplications`、`SimplifyLogic`、`GateInputCount`。多元逻辑函数与方法
  支持 `ParamArray Expr()` 或数组参数。
- **数论**：`Prime`、`PrimePi`、`NextPrime`、`PrevPrime`、`Primorial`、`IsPrime`、
  `FactorInt`（返回 `Factor()`）、`Divisors`（返回 `Long()`）、`Totient`、`Mobius`、
  `SymmetricResidue`、`Crt`（返回 `CrtResult`，`Found = False` 表示无解，长度不一致
  或空输入抛 `SymError`）、`LegendreSymbol`、`JacobiSymbol`。`FactorInt`/`Divisors`
  内部先调用 C ABI 查询数量，再固定托管数组填充。

## 内存、错误与线程约定

- `Expr` 持有 `sym_expr_t*` 句柄，实现 `IDisposable`：`Close()` / `Dispose()` 立即调用
  `sym_expr_free` 且可重复调用；对象还有终结器兜底。已关闭表达式或 `Nothing` 传给
  包装函数会抛 `SymError(SymStatus.InvalidArgument, ...)`。
- C ABI 返回非 `SYM_OK` 状态时统一抛 `SymError`（带 `Status` 与状态消息）；字符串返回值
  按 UTF-8 手动读取后调用 `sym_string_free`，输入字符串通过 `LPUTF8Str` 封送。
- SymC++ 内部缓存与表达式单例不保证线程安全；本绑定与其它语言绑定一致，
  **默认调用方为单线程，或自行对所有 SymC++ 调用加锁**。.NET 终结器可能在线程池 /
  GC 线程运行，因此多线程或长期运行程序应显式调用 `Close()`/`Dispose()`（或用
  `Using`），避免依赖终结器释放句柄。

## Windows 验证记录

- 环境：Windows PC，.NET SDK `11.0.101`，运行时包含 `10.0.14/10.0.15/10.0.16`
  与 `11.0.1`；参考程序集 `v4.7.2`、`v4.8.1` 等存在；使用已有 MSYS2 UCRT64
  g++ 16.2.0 构建 `build\windows\symcpp_c.dll`。
- 绑定测试：`net10.0` 与 `net472` 均输出
  `symcpp VB.NET binding tests passed (113 checks)`，覆盖构造/算术/运算符/打印/解析/展开
  （含模数选项）/假设/逻辑/数论、异常路径、`crt` 无解与长度不匹配、`Close()`/`Dispose()`
  后使用抛错、重复释放与 `Nothing` 表达式等。
- 示例：`net10.0` 与 `net472` 均编译并运行成功，输出见上文。
