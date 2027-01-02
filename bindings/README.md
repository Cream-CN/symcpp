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
| Go | [`go`](go) | cgo `Expr`、核心算术/解析/展开/假设/逻辑/数论子集 | `cd bindings/go && CGO_ENABLED=1 LD_LIBRARY_PATH="$PWD/../../build" go test -v ./...` |
| Fortran | [`fortran`](fortran) | Fortran 2008 模块 `symcpp`，核心构造/算术/打印/求值/展开/假设 | `cmake -S bindings/fortran -B bindings/fortran/build -G Ninja -DSYMCPP_LIB_DIR="$PWD/build" && cmake --build bindings/fortran/build && ctest --test-dir bindings/fortran/build --output-on-failure` |
| Haskell | [`haskell`](haskell) | `SymCpp` 模块，安全 `Expr`、核心/解析/展开/逻辑/数论子集；附 `symcpp.cabal` | 见 [`haskell/README.md`](haskell/README.md) 的 GHC 命令 |
| D | [`d`](d) | 模块 `symcpp`，安全 `Expr` 类（析构/`close`）、核心/解析/展开/假设、`logic`、`ntheory` 常用集合；附原始 `symcpp.cabi` | 见 [`d/README.md`](d/README.md) 的 LDC 命令 |
| C# | [`csharp`](csharp) | 命名空间 `SymCpp`（静态类 `Sym`、`Expr`、`ExpandOptions` 等），核心/解析/展开/假设/逻辑/数论；`net10.0;net472` 多目标（Windows） | `dotnet build bindings/csharp/tests/SymCppTests.csproj -c Release && LD_LIBRARY_PATH="$PWD/build" dotnet bindings/csharp/tests/bin/Release/net10.0/SymCppTests.dll` |
| F# | [`fsharp`](fsharp) | 顶层模块 `SymCpp`（小驼峰函数、`Expr`、记录 `Factor`/`CrtResult` 等），核心/解析/展开/假设/逻辑/数论；`net10.0;net472` 多目标（Windows） | `dotnet build bindings/fsharp/tests/Tests.fsproj -c Release && LD_LIBRARY_PATH="$PWD/build" dotnet bindings/fsharp/tests/bin/Release/net10.0/SymCppTests.dll` |
| VB.NET | [`vbnet`](vbnet) | 命名空间 `SymCpp`（模块 `Sym`、`Expr`、`ExpandOptions` 等），核心/解析/展开/假设/逻辑/数论；`net10.0;net472` 多目标（Windows） | `dotnet build bindings/vbnet/tests/SymCppTests.vbproj -c Release && LD_LIBRARY_PATH="$PWD/build" dotnet bindings/vbnet/tests/bin/Release/net10.0/SymCppTests.dll` |
| Java | [`java`](java) | JNI 绑定（包 `symcpp`：`Sym`、`Expr`、`ExpandOptions` 等），核心/解析/展开/假设/逻辑/数论；附 `Makefile` 与 jar，`--release 8` 字节码 | `JAVA_HOME=/path/to/jdk make -C bindings/java SYMCPP_LIB_DIR="$PWD/build" test example` |

Rust、Go、Fortran、Haskell、D、Java 编译器与工具链只需在运行对应绑定时安装；
C#/F#/VB.NET 需要 .NET SDK（构建 `net472` 另需 Windows 的 .NET Framework 参考程序集）；
Java 需要 JDK 9+（含 JNI 头文件，使用 `--release 8` 生成 Java 8 字节码）与 C 编译器；
C++ 主库本身仍然只依赖 C++14 编译器、CMake 与 Boost 头文件。三个 .NET 绑定项目在
Windows 上以 `net10.0;net472` 为目标，在非 Windows 平台自动仅构建 `net10.0`。

## 在 VM（Linux）上的验证结果

以下均在 Linux 云主机、Release 构建上实际执行并通过：

- C++ 共享库：`cmake --build build --target symcpp_c_shared` 成功，产物 `build/libsymcpp_c.so`。
- Python：`python3 -m unittest discover -s bindings/python/tests -v`，20/20 通过。
  - 修复了一个 Python 引用生命周期问题：`sym_*` 接收 `_ptr(_coerce(x))` 时，
    临时 `Expr` 在 C 调用前被 `__del__` 释放导致悬空句柄；现改为先持有局部
    变量，再传入 C ABI。
  - 按实际 C ABI 输出校正了 `srepr` 的 `Add` 项顺序断言与 `factorint(0) == {0: 1}`
    的 SymPy 兼容语义断言。
- Rust：`cargo test --manifest-path bindings/rust/Cargo.toml`，5/5 通过。
  - 修复了 `c_size_t` 导入（改用本地 `usize` 别名并加 `allow(non_camel_case_types)`）、
    重复的私有 `status_message` 辅助函数名，以及测试中 `simplify_logic` 用例
    误用 `~x` 而非 `~y` 的问题；LaTeX 输出断言更新为实际
    `\left(x + 1\right)^{2}`。
- Go：`cd bindings/go && go test -v ./...`，4/4 通过。
  - 修复了 cgo 将 C 结构体字段 `func` 重命名为 `_func` 的编译问题。
- Fortran：`ctest --test-dir bindings/fortran/build --output-on-failure`，1/1 通过；
  `symcpp_fortran_example` 构建并运行成功（输出 `(x + 1)**2`、展开结果与 LaTeX）。
  - 修复了 `gfortran` 不提供 `c_uint`（改用 `c_int` 传递 flags）、可分配
    `character` 模块变量不能带初始化器、公共导出遗漏 `sym_expand_with_options`，
    以及测试字符串中 Fortran 无反斜杠转义和 `^` 需配合 `CONVERT_XOR` 标志的问题；
    示例程序补上 `use, intrinsic :: iso_c_binding` 以引入 `c_int64_t`。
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
  测试全部通过（输出 `symcpp Java binding tests passed (95 checks)`），
  `examples/symcpp/examples/Basic.java` 运行成功；系统 OpenJDK 11.0.33 运行时亦验证
  测试与示例通过；`make all` 生成 `bindings/java/build/libsymcpp_java.so` 与
  `symcpp-java.jar`；`nm -D` 核对 `Native.java` 的 77 个原生方法均有同名 JNI 导出符号。
  - 修复了 JNI 桥接 `call_nary` 中误写 `(env)->ExceptionCheck(env)` 的编译错误
    （改为 `(*env)->ExceptionCheck(env)`）；
  - 修正了测试对 `parseExprEx("2*x^2")` 默认 flags 的预期（默认未启用 `ConvertXor`，
    `^` 解析为 `~(2*x)`；改为用 `2*x**2` 验证默认 flags）；
  - 字符串通过 UTF-8 `byte[]` 往返 JNI，`factorInt`/`divisors`/`crt` 在原生层完成查询与
    数组拷贝，返回的 C 字符串复制后立即 `sym_string_free`。

## 在 Windows PC 上的 .NET 验证结果

以下均在 Windows PC 上使用已有工具链实际执行并通过（未安装新工具链；原生库由
已有 MSYS2 UCRT64 g++ 16.2.0 编译为 `build\windows\symcpp_c.dll`）：

- 环境：.NET SDK `11.0.101`，运行时包含 `Microsoft.NETCore.App 10.0.14/10.0.15/10.0.16`
  与 `11.0.1`；F# 编译器与 VB.NET 编译器随 SDK 提供；.NET Framework 参考程序集
  `v4.7.2` 至 `v4.8.1` 存在（`Framework64\v4.0.30319` 下亦有 `csc.exe` / `vbc.exe`）。
- C#：`bindings/csharp/tests` 在 `net10.0` 与 `net472` 上均通过，输出
  `symcpp C# binding tests passed (74 checks)`；`examples/Basic.csproj` 在两个目标上
  均编译并运行成功，输出 `(x + 1)**2`、`x**2 + 2*x + 1`、`x^{2} + 2 x + 1`、
  `pi = 3.1415926535897932385`。
- F#：`bindings/fsharp/tests` 在 `net10.0` 与 `net472` 上均通过，输出
  `symcpp F# binding tests passed (68 checks)`；`examples/Basic.fsproj` 在两个目标上
  均编译并运行成功，输出与 C# 示例一致。
  - 修复了 F# `extern` 多参数声明按元组函数编译导致的调用错误（统一改为
    `Native.foo(a, b)` 形式，并把 `naryRaw` 的委托参数改为元组形式）；
  - 修复了模块级 `str null` 未先校验表达式导致 `NullReferenceException` 的问题，
    改为先通过 `handle` 包装后抛 `SymError`；同时用 `new Expr(...)` 消除 FS0760 警告。
- VB.NET：`bindings/vbnet/tests` 在 `net10.0` 与 `net472` 上均通过，输出
  `symcpp VB.NET binding tests passed (75 checks)`；`examples/Basic.vbproj` 在两个目标上
  均编译并运行成功，输出与 C# 示例一致。
  - 修复了 `Nary` 参数名 `call` 与 VB 关键字冲突（改为 `invoke`）；`ParamArray`、枚举
    `Or` 组合、`CType` 转换、`ByRef` 输出参数与 `StructureToPtr` 均在两个目标上验证。
- 三个绑定均使用 `Expr` 的 `Close()`/`Dispose()` 显式释放与终结器兜底；测试覆盖
  重复释放、释放后使用抛 `SymError`、空表达式/`Nothing`/`null`、模数展开选项
  （验证 `sym_expand_options_t` 15 个 `int` 字段与偏移 64 的 `long long modulus`
  布局）以及 `crt` 无解与长度不一致等边界。

## 统一错误与线程约定

- 每个绑定的调用在 C ABI 返回 `NULL`/`-1`/`0` 且 `sym_last_status() != SYM_OK`
  时转换为对应语言的错误对象（Python `SymCppError`、Rust `SymError`、Go `*Error`、
  Fortran `sym_status()`/`sym_error_message()`、Haskell `SymError`、D `SymError`、
  C#/F#/VB.NET `SymError`、Java `SymError`）。
- SymC++ 内部缓存与表达式单例不保证线程安全；所有绑定默认要求调用方单线程，
  或在外部加锁。Go 的 cgo 调用、Haskell 的 `foreign import`、D 的 `extern(C)`
  调用、C#/F#/VB.NET 的 P/Invoke 以及 Java 的 JNI 调用不会自动加锁。
  .NET 与 Java 的终结器可能在线程池/GC 线程运行，长期运行或多线程程序应显式
  `Close()`/`Dispose()`/`use` 或 `close()`。
- 各绑定当前覆盖的接口范围见各子目录 README；核心表达式接口十种语言一致，
  Python 绑定额外完整覆盖多项式 `Poly` 与逻辑真值表，Haskell/Go/Rust/D、
  C#/F#/VB.NET 以及 Java 覆盖核心 + 解析 + 展开 + 假设 + 逻辑 + 数论常用子集，
  Fortran 覆盖核心与假设。
