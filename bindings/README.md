# SymC++ language bindings

这些绑定统一基于 `symcpp_c_shared` 共享库提供的 C ABI（见
[`include/symcpp/symcpp.h`](../include/symcpp/symcpp.h)），不引入 Python 解释器或
C++ 类型到调用方。所有句柄由语言侧对象持有并释放，失败经该语言的错误类型返回。

## 共享库构建

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_SHARED=ON
cmake --build build --target symcpp_c_shared
```

Linux 生成 `build/libsymcpp_c.so`；macOS 生成 `build/libsymcpp_c.dylib`；Windows
MinGW/MSYS2 生成 `build/libsymcpp_c.dll`（MSVC 为 `build/symcpp_c.dll`）。

## 各语言目录

| 语言 | 目录 | 主要接口 | 测试命令（Linux，仓库根目录执行） |
|---|---|---|---|
| Python | [`python`](python) | `Expr`/运算符、解析/打印/求值/展开/假设、`logic`、`ntheory`、`polys`（含 `Poly` ZZ/QQ） | `SYMCPP_LIBRARY="$PWD/build/libsymcpp_c.so" PYTHONPATH="$PWD/bindings/python/src" python3 -m unittest discover -s bindings/python/tests -v` |
| Rust | [`rust`](rust) | RAII `Expr`、算术/解析/打印/求值/展开/逻辑/数论子集 | `SYMCPP_LIB_DIR="$PWD/build" LD_LIBRARY_PATH="$PWD/build" cargo test --manifest-path bindings/rust/Cargo.toml` |
| Go | [`go`](go) | cgo `Expr`、核心算术/解析/展开/假设/逻辑/数论子集 | `cd bindings/go && CGO_ENABLED=1 CGO_LDFLAGS="-L$PWD/../../build" LD_LIBRARY_PATH="$PWD/../../build" go test -v ./...` |
| Fortran | [`fortran`](fortran) | Fortran 2008 模块 `symcpp`，核心构造/算术/打印/求值/展开/假设 | `cmake -S bindings/fortran -B bindings/fortran/build -G Ninja -DSYMCPP_LIB_DIR="$PWD/build" && cmake --build bindings/fortran/build && ctest --test-dir bindings/fortran/build --output-on-failure` |
| Haskell | [`haskell`](haskell) | `SymCpp` 模块，安全 `Expr`、核心/解析/展开/逻辑/数论子集；附 `symcpp.cabal` | 见 [`haskell/README.md`](haskell/README.md) 的 GHC 命令 |
| D | [`d`](d) | 模块 `symcpp`，安全 `Expr` 类（析构/`close`）、核心/解析/展开/假设、`logic`、`ntheory` 常用集合；附原始 `symcpp.cabi` | 见 [`d/README.md`](d/README.md) 的 LDC 命令 |
| C# | [`csharp`](csharp) | 命名空间 `SymCpp`（静态类 `Sym`、`Expr`、`ExpandOptions` 等），核心/解析/展开/假设/逻辑/数论；`net10.0;net472` 多目标（Windows） | `dotnet build bindings/csharp/tests/SymCppTests.csproj -c Release && LD_LIBRARY_PATH="$PWD/build" dotnet bindings/csharp/tests/bin/Release/net10.0/SymCppTests.dll` |
| F# | [`fsharp`](fsharp) | 顶层模块 `SymCpp`（小驼峰函数、`Expr`、记录 `Factor`/`CrtResult` 等），核心/解析/展开/假设/逻辑/数论；`net10.0;net472` 多目标（Windows） | `dotnet build bindings/fsharp/tests/Tests.fsproj -c Release && LD_LIBRARY_PATH="$PWD/build" dotnet bindings/fsharp/tests/bin/Release/net10.0/SymCppTests.dll` |
| VB.NET | [`vbnet`](vbnet) | 命名空间 `SymCpp`（模块 `Sym`、`Expr`、`ExpandOptions` 等），核心/解析/展开/假设/逻辑/数论；`net10.0;net472` 多目标（Windows） | `dotnet build bindings/vbnet/tests/SymCppTests.vbproj -c Release && LD_LIBRARY_PATH="$PWD/build" dotnet bindings/vbnet/tests/bin/Release/net10.0/SymCppTests.dll` |
| Java | [`java`](java) | JNI 绑定（包 `symcpp`：`Sym`、`Expr`、`ExpandOptions` 等），核心/解析/展开/假设/逻辑/数论；附 `Makefile` 与 jar，`--release 8` 字节码 | `JAVA_HOME=/path/to/jdk make -C bindings/java SYMCPP_LIB_DIR="$PWD/build" test example` |
| Swift | [`swift`](swift) | SwiftPM 包 `SymCpp`（`CSymCpp` C 模块 + `SymCpp` Swift 库），`Expr`/`Sym`/`ExpandOptions`/`ParseFlags`/`Factor`/`CrtResult`/`TriState`/`SymError`，核心/解析/展开/假设/逻辑/数论完整 C ABI 切片；附 `Makefile` 与示例；仓库根 `Package.swift` 提供远程 SwiftPM 入口（tag `v0.1.0`） | `make -C bindings/swift SYMCPP_LIB_DIR="$PWD/build" test example`；根 manifest：`swift build --package-path . -Xlinker -L"$PWD/build" -Xlinker -rpath -Xlinker "$PWD/build"` |

Rust、Go、Fortran、Haskell、D、Java、Swift 编译器与工具链只需在运行对应绑定时安装；
C#/F#/VB.NET 需要 .NET SDK（构建 `net472` 另需 Windows 的 .NET Framework 参考程序集）；
Java 需要 JDK 9+（含 JNI 头文件，使用 `--release 8` 生成 Java 8 字节码）与 C 编译器；
Swift 需要 Swift 5.9+ 工具链（已在 Swift 6.0.3 上验证），`Makefile` 支持通过
`SWIFT=/path/to/swift` 指定编译器并用 `SYMCPP_LIB_DIR` 指定共享库目录；
C++ 主库本身仍然只依赖 C++14 编译器、CMake 与 Boost 头文件。三个 .NET 绑定项目在
Windows 上以 `net10.0;net472` 为目标，在非 Windows 平台自动仅构建 `net10.0`。
Fortran 绑定在 Windows 上已使用 Intel `ifx`（IntelLLVM，CMake 自动切换 Intel 编译选项）验证，
经典 `ifort` 未验证且不保证可以使用；Linux 使用 `gfortran` 9+。

## 在 VM（Linux）上的验证结果

以下均在 Linux 云主机、Release 构建上实际执行并通过：

- C++ 共享库：`cmake --build build --target symcpp_c_shared` 成功，产物 `build/libsymcpp_c.so`。
- Python：`python3 -m unittest discover -s bindings/python/tests -v`，30/30 通过。
  - 修复了一个 Python 引用生命周期问题：`sym_*` 接收 `_ptr(_coerce(x))` 时，
    临时 `Expr` 在 C 调用前被 `__del__` 释放导致悬空句柄；现改为先持有局部
    变量，再传入 C ABI。
  - 按实际 C ABI 输出校正了 `srepr` 的 `Add` 项顺序断言与 `factorint(0) == {0: 1}`
    的 SymPy 兼容语义断言。
- Rust：`cargo test --manifest-path bindings/rust/Cargo.toml`，6/6 通过。
  - 修复了 `c_size_t` 导入（改用本地 `usize` 别名并加 `allow(non_camel_case_types)`）、
    重复的私有 `status_message` 辅助函数名，以及测试中 `simplify_logic` 用例
    误用 `~x` 而非 `~y` 的问题；LaTeX 输出断言更新为实际
    `\left(x + 1\right)^{2}`。
- Go：`cd bindings/go && go test -v ./...`，6/6 通过（另通过 `go vet` 与 `go test -race`）。
  - 修复了 cgo 将 C 结构体字段 `func` 重命名为 `_func` 的编译问题。
- Fortran（Windows Intel `ifx` 重新验证）：在 Windows PC 上使用 Intel Fortran 2026.1.1（`ifx` / IntelLLVM，CMake + Ninja，MSVC `link.exe` 与 Windows SDK 10.0.26100.0）配置、构建并通过 `ctest` 1/1；`symcpp_fortran_example` 构建并运行成功（输出 `(x + 1)**2`、展开结果与 LaTeX）。历史 Linux `gfortran` 验证 1/1 通过；经典 `ifort` 未验证且不保证可以使用。
  - 修复了 `gfortran` 不提供 `c_uint`（改用 `c_int` 传递 flags）、可分配
    `character` 模块变量不能带初始化器、公共导出遗漏 `sym_expand_with_options`，
    以及测试字符串中 Fortran 无反斜杠转义和 `^` 需配合 `CONVERT_XOR` 标志的问题；
    示例程序补上 `use, intrinsic :: iso_c_binding` 以引入 `c_int64_t`。
  - 为 Intel `ifx` 增加 CMake `IntelLLVM` 分支（Windows `/warn:all /stand:f08`，其他平台 `-warn all -stand f08`）、Windows `find_file` 同时识别 `symcpp_c.lib` 与 `libsymcpp_c.dll.a`，并用 `ENVIRONMENT_MODIFICATION` 修复 Windows `PATH` 含分号导致的 CTest 环境处理问题。
- Haskell：`bindings/haskell/build/symcpp-test`，全部断言通过（`symcpp Haskell binding tests passed`）；
  `examples/Basic.hs` 编译并运行成功（输出 `(x + 1)**2`、展开结果、LaTeX、`pi(20)` 与 `factorint(360)`）。
  - 修复了 GHC 9.14 中 C 类型名应为 `CLLong`、`newForeignPtr` 需用
    `FunPtr` finalizer（`&sym_expr_free`）、Prelude 隐藏 `exp`/`log`/`pi`，
    以及 VM 上缺少 `libgmp-dev` 导致链接失败（已在 VM 安装 `libgmp-dev`）；
    示例改为显式 do-block 以消除 `pure` 的 `IO (Either e Char)` 类型推断错误。
- D：LDC 1.28.0（DMD v2.098.0）编译 `bindings/d/tests/test_symcpp.d` 并运行，
  全部断言通过（输出 `symcpp D binding tests passed`）；`examples/basic.d` 编译并
  运行成功（输出 `(x + 1)**2`、`srepr`、LaTeX、展开结果、`pi(20)`、假设结果与
  `factorint(360)`）。
  - 修复了 `symcpp.cabi` 中 `sym_ntheory_divisors` 使用 D 关键字 `out` 作形参名
    导致的语法错误（形参改为 `out_values`）；编译时使用 `ldc2 -i` 一并编译被
    导入的 `symcpp`/`symcpp.cabi` 模块。
  - `static assert` 校验 `sym_expand_options_t` 原始布局为 72 字节且 `modulus`
    偏移 64；测试覆盖核心构造/算术/打印/解析/展开（含模数选项）/假设/逻辑/数论、
    异常路径、`crt` 无解与长度不匹配、关闭表达式再次使用及重复 `close()`。
- Java：JNI 桥接 `native/symcpp_java.c` 用 `gcc -O2 -std=c99 -Wall -Wextra -fPIC -shared`
  编译通过（0 警告 0 错误）；Makefile 使用 Temurin JDK 17.0.13（`--release 8`）构建，
  测试全部通过（输出 `symcpp Java binding tests passed (120 checks)`），
  `examples/symcpp/examples/Basic.java` 运行成功；系统 OpenJDK 11.0.33 运行时亦验证
  测试与示例通过；`make all` 生成 `bindings/java/build/libsymcpp_java.so` 与
  `symcpp-java.jar`；`nm -D` 核对 `Native.java` 的 77 个原生方法均有同名 JNI 导出符号。
  - 修复了 JNI 桥接 `call_nary` 中误写 `(env)->ExceptionCheck(env)` 的编译错误
    （改为 `(*env)->ExceptionCheck(env)`）；
  - 修正了测试对 `parseExprEx("2*x^2")` 默认 flags 的预期（默认未启用 `ConvertXor`，
    `^` 解析为 `~(2*x)`；改为用 `2*x**2` 验证默认 flags）；
  - 字符串通过 UTF-8 `byte[]` 往返 JNI，`factorInt`/`divisors`/`crt` 在原生层完成查询与
    数组拷贝，返回的 C 字符串复制后立即 `sym_string_free`。

- Swift：官方 Swift 6.0.3（Ubuntu 22.04）工具链构建 `bindings/swift` 的 SwiftPM 包，
  272 项检查全部通过（输出 `symcpp Swift binding tests passed (272 checks)`），ASan + LeakSanitizer 全部干净；
  `Examples/Basic` 运行成功，输出 `(x + 1)**2`、`x**2 + 2*x + 1`、
  `x^{2} + 2 x + 1`、`pi = 3.1415926535897932385`。
  - `Sources/CSymCpp/include/module.modulemap` 通过 shim 头重导出仓库
    `include/symcpp/symcpp.h`，`link "symcpp_c"` 自动链接共享库；`Makefile` 传递
    `-Xlinker -L... -Xlinker -rpath ...`，运行测试/示例时设置 `LD_LIBRARY_PATH`。
  - 测试覆盖核心构造/算术/解析/打印/`evalf`/全部 `expand_*`/假设、布尔逻辑
    连接词/谓词/NNF/CNF/DNF/ANF/化简/`conjuncts`/`disjuncts`/项编码、数论完整
    C ABI 切片（素数生成、分解、约数、积性函数、同余/CRT、二次剩余、原根、
    `digits`/回文等）、闭合表达式重复释放与释放后使用、空数组恒等、nil 输入、
    `parseExprEx` 标志、模数选项、模数 0 错误、长度不匹配、空 `crt` 返回 `(0, 1)`、
    非法 `termToInteger` 比特串与负位宽等边界。
  - 修复了 SwiftPM 首轮编译的 `Types.swift` 缺少 `import CSymCpp` 以及
    `Expr.expandWithOptions` 调用标签不匹配；测试中的可抛 `&&` 表达式改为显式
    局部变量，避免 Swift 对 rethrows 运算符要求外层 `try`。
  - 边界审计补充了全部此前未覆盖的 11 个数论包装测试（`composite`、`compositePi`、
    `primeFactors`、`divisorCount`、`multiplicity`、`multiplicityInFactorial`、
    `core`、`dra`、`drm`、`solveCongruence`、`nOrder`）以及 `Sym.srepr`/`Sym.latex`
    直接调用；审计发现并修复了 `divisorCount` 默认 `modulus` 错误设为 0 的问题
    （C++ 默认为 1，表示统计全部约数；传 0 才返回 0），并补测 `modulus: 0`、
    `modulus: 3, proper: true`、对称/无解/长度不匹配/空输入 `solveCongruence`。

## .NET 验证结果（Windows 历史 + Linux 本轮）

以下历史结果在 Windows PC 上使用已有工具链执行通过（原生库由 MSYS2 UCRT64 g++ 16.2.0 编译为 `build\windows\symcpp_c.dll`）；本轮并行审计后在 Linux 使用 `.NET SDK 10.0.405` 的 `net10.0` 目标重新构建并运行当前测试（C# 112、F# 105、VB.NET 113 项检查，见上）。

- 环境：.NET SDK `11.0.101`，运行时包含 `Microsoft.NETCore.App 10.0.14/10.0.15/10.0.16`
  与 `11.0.1`；F# 编译器与 VB.NET 编译器随 SDK 提供；.NET Framework 参考程序集
  `v4.7.2` 至 `v4.8.1` 存在（`Framework64\v4.0.30319` 下亦有 `csc.exe` / `vbc.exe`）。
- C#：`bindings/csharp/tests` 在 `net10.0` 与 `net472` 上均通过，输出
  `symcpp C# binding tests passed (112 checks)`（本轮 Linux `.NET SDK 10.0.405` `net10.0`
  通过；此前 Windows `net10.0` 与 `net472` 历史验证通过）；`examples/Basic.csproj` 示例运行成功。
- F#：`bindings/fsharp/tests` 在 `net10.0` 与 `net472` 上均通过，输出
  `symcpp F# binding tests passed (105 checks)`（本轮 Linux `.NET SDK 10.0.405` `net10.0`
  通过；此前 Windows `net10.0` 与 `net472` 历史验证通过）；`examples/Basic.fsproj` 示例运行成功。
  - 修复了 F# `extern` 多参数声明按元组函数编译导致的调用错误（统一改为
    `Native.foo(a, b)` 形式，并把 `naryRaw` 的委托参数改为元组形式）；
  - 修复了模块级 `str null` 未先校验表达式导致 `NullReferenceException` 的问题，
    改为先通过 `handle` 包装后抛 `SymError`；同时用 `new Expr(...)` 消除 FS0760 警告。
- VB.NET：`bindings/vbnet/tests` 在 `net10.0` 与 `net472` 上均通过，输出
  `symcpp VB.NET binding tests passed (113 checks)`（本轮 Linux `.NET SDK 10.0.405` `net10.0`
  通过；此前 Windows `net10.0` 与 `net472` 历史验证通过）；`examples/Basic.vbproj` 示例运行成功。
  - 修复了 `Nary` 参数名 `call` 与 VB 关键字冲突（改为 `invoke`）；`ParamArray`、枚举
    `Or` 组合、`CType` 转换、`ByRef` 输出参数与 `StructureToPtr` 均在两个目标上验证。
- 三个绑定均使用 `Expr` 的 `Close()`/`Dispose()` 显式释放与终结器兜底；测试覆盖
  重复释放、释放后使用抛 `SymError`、空表达式/`Nothing`/`null`、模数展开选项
  （验证 `sym_expand_options_t` 15 个 `int` 字段与偏移 64 的 `long long modulus`
  布局）以及 `crt` 无解与长度不一致等边界。

## 深层绑定审计修复摘要（并行子代理）

- **Python**：修复 `Expr`/`Poly` 拷贝共享裸句柄导致的重复 `sym_expr_free` 段错误（改为共享引用计数所有权）；修复零多项式 `degree()==-1` 被当作错误；修复 `truth_table` 将非布尔值静默塌缩为 `False`；补齐 `sym_ntheory_divisor_sigma(n,k)`/`n_order(a,n)` 两参 FFI 声明（避免 64 位参数被截断成 `c_int`）；补 `simplify_logic` 的 `dontcare` 参数；加固 UTF-8 临时 bytes 保活与 `integer_to_term`/`term_to_integer` 输入校验。
- **C#/F#/VB.NET**：补齐此前缺失的 `solve_congruence` 包装（按真实参数顺序 residues 在前、moduli 在后）；`Neg/Sub/Divide` 临时 `Expr` 改为确定性释放；`factorInt/divisors/crt` 双 `GCHandle` 改为 `try/finally` 防泄漏；`ExpandOptions.WithModulus(null)` 统一为 `SymError(InvalidArgument)`；F# 补 `Int32.MaxValue` 溢出守卫；新增 34–35 条边界/UTF-8/空 n-ary 断言。
- **Java/D/Haskell/Fortran**：Java JNI `expandWithOptions` 非法 flags 改为抛 `IllegalArgumentException`；Java/D `neg/sub/divide` 临时句柄确定性释放；Haskell 用 locale 无关 UTF-8 编解码替换 `withCString/peekCString`（`LC_ALL=C` 下中文/希腊符号正常）；Fortran 修复 `sym_div`/`sym_neg`/`sym_evalf` 句柄泄漏并补错误路径释放，`evalf` 默认 15 位（已在 Windows 上用 Intel `ifx` 2026.1.1 重新编译并通过 CTest/示例；`ifort` 不保证可用）。
- **Go/Rust**：Go 将 `Exp/Log/Factorial/...` 等方法的 `runtime.KeepAlive(e)` 改为 `defer` 防止 C 调用期间被 GC+finalizer 释放，修复空切片 `CRT` panic，补 `-Wl,-rpath`；新增 finalizer 生命周期与边界测试。Rust 补空 n-ary、CRT/边界/错误状态残留、默认选项测试。
- **Swift**：逐项审计 45+34+46+14 个公开入口未发现封装层语义/所有权缺陷；补 98 项断言至 272 项（`Expr` 便捷方法、默认参数、空 n-ary 恒等、关闭后使用 22 个入口、term 编码、错误状态），ASan/LSan 全绿。
- **C ABI/C++ 差分**：对 `ntheory`、`ZZ`/`QQ` 域运算、`Poly`、逻辑、解析、`expand_*` 及非法输入共数百组合做只读差分测试，C ABI 与 C++ 基准 **0 处不一致**；`quadratic_residues(-5)==[]`、`factorint(0)=={0:1}`、`factorint(-1)=={-1:1}`、`divisors(-1)==[1]`、`digits` 负数带符号基标记等均与冻结 SymPy golden/头文件注释一致，保留为既定切片语义。

## 统一接口语义约定

C++/C ABI 语义为唯一权威，本轮已把各语言绑定的默认参数与空输入语义统一如下，并同步测试：

- **空 CRT**：`crt([], [])` 在所有绑定返回成功且 `residue = 0, modulus = 1`（C ABI 的 `(0, 1)`）；不再由单个绑定提前拒绝。C#/F#/VB.NET/Java 的原生/托管封装已补上空数组处理，Go 修复了空切片取 `&mods[0]` 的 panic。
- **`solve_congruence([], [])`**：统一交给 C ABI 返回 domain 错误（`status = 2`，消息 `ntheory: solve_congruence requires at least one congruence`），不再在 Swift 等绑定中改成 `InvalidArgument`。
- **长度不匹配**：`crt` / `solve_congruence` 的模数与余数长度不一致统一为参数错误（Python 为 `ValueError`、Go 为 `error`，其余为 `SymError(InvalidArgument)`，消息统一为 `moduli and residues must have the same length` / `residues and moduli must have the same length`）。
- **默认参数**：`primorial(n)` 的可选 `nth` 默认 `true`（C++ 默认值；F#/Go/Rust/Haskell 要求显式传入，显式语义一致）；`core(n)` 默认 `t = 2`；`divisor_count(n)` 默认 `modulus = 1`；`dra/drm(n)` 默认 `b = 10`；`evalf(expr)` 在支持可选参数的绑定默认 15 位；`is_nnf` 默认 `simplify = true`、`to_nnf` 默认 `simplify = true`、`to_anf` 默认 `deep = true`。
- **验证覆盖**：最终并行审计后重跑 C++ CTest 86/86、Python 30、Rust 6、Go 6（含 vet/race）、Java 120、Swift 272（含 ASan/LSan）、D 全部断言、Haskell 全部断言（`-Wall` 零警告、`LC_ALL=C`）、C# 112、F# 105、VB.NET 113（.NET SDK 10.0.405 Linux `net10.0`）；示例均运行成功。Windows PC 上另重跑 C++ CTest **86/86**（MSYS2 g++ 16.2.0 + CMake Release），以及 C#/F#/VB.NET 的 `net10.0` 与 `net472` 双目标（各 112/105/113 项检查全部通过，.NET SDK 11.0.101）；Fortran 补丁已在 Windows 上用 Intel `ifx` 2026.1.1 重新编译并通过 CTest 1/1 与示例（`ifort` 不保证可用）。GitHub Actions `Build` 运行 53287790783 的 Test、Bindings（含 Swift 6.0.3）与 Pre-Release 任务全部成功，`Build` 预发布已更新至 `f390b7c`。

## 统一错误与线程约定

- 每个绑定的调用在 C ABI 返回 `NULL`/`-1`/`0` 且 `sym_last_status() != SYM_OK`
  时转换为对应语言的错误对象（Python `SymCppError`、Rust `SymError`、Go `*Error`、
  Fortran `sym_status()`/`sym_error_message()`、Haskell `SymError`、D `SymError`、
  C#/F#/VB.NET `SymError`、Java `SymError`、Swift `SymError`）。
- SymC++ 内部缓存与表达式单例不保证线程安全；所有绑定默认要求调用方单线程，
  或在外部加锁。Go 的 cgo 调用、Haskell 的 `foreign import`、D 的 `extern(C)`
  调用、C#/F#/VB.NET 的 P/Invoke 以及 Java 的 JNI 调用不会自动加锁。
  .NET 与 Java 的终结器可能在线程池/GC 线程运行，长期运行或多线程程序应显式
  `Close()`/`Dispose()`/`use` 或 `close()`；Swift 的 `deinit` 与 `close()` 同样
  释放 C ABI 句柄，关闭后再调用任意 API 抛 `SymError(.invalidArgument)`。
- 各绑定当前覆盖的接口范围见各子目录 README；核心表达式接口十一种语言一致，
  Python 绑定额外完整覆盖多项式 `Poly` 与逻辑真值表，Haskell/Go/Rust/D、
  C#/F#/VB.NET、Java 以及 Swift 覆盖核心 + 解析 + 展开 + 假设 + 逻辑 + 数论，
  Fortran 覆盖核心与假设。
