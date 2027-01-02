# SymC++

SymC++ 是用 C++14 重新实现 [SymPy](https://github.com/sympy/sympy) 的非官方分叉，目标是在不嵌入 Python 解释器的前提下，持续跟进并实现与上游 SymPy 一致的符号计算能力。

实现方式是逐模块对照 SymPy 源码改写：保留原有的类名、函数名、规范化规则和打印规则，用同一批黄金用例在 SymPy 与 C++ 两侧逐字符比对。当前已对齐的上游基准为 `sympy/sympy` 提交 `0e98924aa6e5aee612cbe94dcce0f2af10583a86`（2026-12-26）。

> 项目目前尚未发布正式版本。每个指向 `master` 分支的 PR 以及每次推送到 `master` 的提交都会自动构建、运行全量测试，并发布名为 **Build** 的滚动预发布包。

## 上游同步

- **已对齐基准**：`sympy/sympy` 提交 `0e98924aa6e5aee612cbe94dcce0f2af10583a86`（`Merge pull request #31901 from smichr/frac1`）。
- **持续跟进**：以 `sympy/sympy` 的 `master` 分支为上游，后续更改按模块评估影响并移植到 C++ 实现；每批同步同时更新对应黄金用例、API 测试与 [`docs/symcpp-mapping.md`](docs/symcpp-mapping.md)。
- **最近检查**：2027-01-02，上游 `master` HEAD 为 `59a0426eac5f03860db0bdd5ca8f6cfc265a1269`；已完成自 `0e98924` 起 58 个提交 / 78 个改动文件的影响评估：本批没有影响当前 C++ 已实现切片的确定可移植修复（52 个文件位于未实现模块或接口，17 个仅类型/等价重构/包装/清理（含 6 个未实现打印器），5 个仅文档/CI/元数据，2 个为不存在的 Py2 缺陷，1 个仅内部行为等价重构，1 个仅类型标注），黄金基准保持 `0e98924`，全量 CTest 仍 **86/86** 通过。逐类结论与后续移植要点（含 `bool_map` 重写、`intervals`/`ring_series`、Range、heurisch、eigenvals simplify、separatevars/trigsimp、pretty 等）见 [`docs/symcpp-mapping.md`](docs/symcpp-mapping.md) 第 15 批。
- **上游差异**：参见 [`0e98924...master` 对比](https://github.com/sympy/sympy/compare/0e98924aa6e5aee612cbe94dcce0f2af10583a86...master)。

## 当前状态

- 32 个接口已全部完成（去重后为 32 个接口 / 96 个子模块），覆盖核心表达式、假设、数值求值、解析、打印、组合函数、布尔逻辑、数论、多项式、化简、矩阵、求解器、级数、极限、积分和代码打印。
- 全量 CTest **86/86** 通过：累计 14,893 条黄金对照、24,128 条假设属性对照、2,128 条 API 断言，另含 C ABI 冒烟测试、缓存边界测试与敌意/边界回归测试。
- 已实现 SymPy 风格的通用缓存框架，以及多轮边界加固和 fuzz 修复。
- 完整模块对应关系、能力边界与性能数据见 [`docs/symcpp-mapping.md`](docs/symcpp-mapping.md)。

### 性能

24 项微基准在 Linux Release（`-O3 -DNDEBUG`、Boost 1.74、无 GMP）下与基准版 SymPy 同机运行，24 项输出逐字符一致（`matrix_inv4` 仅保留既有列宽空白差异），几何平均结果：

- 原 C++（加入缓存框架前）比 SymPy fresh 快 **23.2×**，24/24 项更快；
- 启用缓存后的热循环比原 C++ 快 **19.38×**，24/24 项更快；
- 启用缓存后的热循环比 SymPy 缓存快 **128.29×**，比 SymPy fresh 快 **449.44×**，24/24 项更快。

## 构建与测试

依赖：

- 支持 C++14 的编译器（GCC / Clang / MSVC）
- CMake 3.16 及以上
- Boost 1.66 及以上的头文件（仅构建期使用，不进入公共头文件）

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

构建产物：

| 目标 | 产物 | 说明 |
|---|---|---|
| `symcpp` | `libsymcpp.a` | C++14 静态库，公共头在 `include/symcpp/` |
| `symcpp_c` | `libsymcpp_c.a` | 静态 C ABI 库 |
| `symcpp_c_shared` | `libsymcpp_c.so` / `libsymcpp_c.dll`（MinGW；MSVC 为 `symcpp_c.dll`） | 共享 C ABI 库，供各语言绑定加载 |

设置 `-DSYMCPP_BUILD_SHARED=OFF` 可以关闭共享库构建。

## 使用示例

### C++

```cpp
#include <iostream>

#include "symcpp/core/expand.hpp"
#include "symcpp/parsing/sympify.hpp"
#include "symcpp/printing/str.hpp"

int main() {
    symcpp::ExprPtr expr = symcpp::parse_expr("(x + 1)**2");
    symcpp::ExprPtr expanded = symcpp::expand(expr);
    std::cout << symcpp::printing::sstr(expanded) << "\n";
    // x**2 + 2*x + 1
}
```

### C ABI

公共 C ABI 位于 [`include/symcpp/symcpp.h`](include/symcpp/symcpp.h)：使用不透明句柄 `sym_expr_t`、`sym_poly_t`，不暴露 C++ 或 Boost 类型；出错时返回 `NULL`/`-1`/`0`，并通过线程局部的 `sym_last_status()` 查询错误码。

```c
#include <stdio.h>
#include "symcpp/symcpp.h"

int main(void) {
    sym_expr_t *expr = sym_parse_expr("(x + 1)**2");
    sym_expr_t *expanded = sym_expand(expr);
    char *text = sym_str(expanded);
    printf("%s\n", text);
    sym_string_free(text);
    sym_expr_free(expanded);
    sym_expr_free(expr);
    return 0;
}
```

### 语言绑定

`bindings/` 目录提供基于共享 C ABI 的多语言接口，每个子目录包含用法说明、示例和测试：

| 语言 | 目录 | 说明 |
|---|---|---|
| Python | [`bindings/python`](bindings/python) | ctypes 绑定；`Expr` 运算符、解析/打印、求值、展开、假设，以及逻辑、数论、多项式模块 |
| Rust | [`bindings/rust`](bindings/rust) | RAII 安全封装，运算符与解析/打印/求值/展开/逻辑接口 |
| Go | [`bindings/go`](bindings/go) | cgo 封装，`Expr` 句柄自动释放 |
| Fortran | [`bindings/fortran`](bindings/fortran) | Fortran 2008 `iso_c_binding` 模块 |
| Haskell | [`bindings/haskell`](bindings/haskell) | FFI 模块 `SymCpp`（附 `symcpp.cabal`），安全 `Expr` 封装 |
| D | [`bindings/d`](bindings/d) | 模块 `symcpp`（附底层 `symcpp.cabi`），安全 `Expr` 类、解析/展开/逻辑/数论接口 |
| C# | [`bindings/csharp`](bindings/csharp) | 命名空间 `SymCpp`（静态类 `Sym` + `Expr`），`net10.0;net472` 多目标 |
| F# | [`bindings/fsharp`](bindings/fsharp) | 顶层模块 `SymCpp` 函数式封装，`net10.0;net472` 多目标 |
| VB.NET | [`bindings/vbnet`](bindings/vbnet) | 命名空间 `SymCpp`（模块 `Sym` + `Expr`），`net10.0;net472` 多目标 |
| Java | [`bindings/java`](bindings/java) | JNI 绑定（包 `symcpp`，`Sym` + `Expr`），支持构造/算术/解析/展开/假设/逻辑/数论，附 `Makefile` 与 jar |
| Swift | [`bindings/swift`](bindings/swift) | SwiftPM 包 `SymCpp`（`CSymCpp` C 模块 + Swift 封装），`Expr`/`Sym`，支持构造/算术/解析/展开/假设/逻辑/数论，附 `Makefile` 与示例；仓库根 `Package.swift` 支持远程 SwiftPM 依赖（tag `v0.1.0`） |

十一种绑定均已具备编译/测试记录（Python 30 项、Rust 6 项、Go 6 项、Haskell 全部断言、D 全部断言；C# 112 项、F# 105 项、VB.NET 113 项；Java 120 项；Swift 272 项；Fortran 已在 Windows PC 使用 Intel `ifx` 2026.1.1 重新编译并通过 CTest 1/1 与示例，`ifort` 不保证可以使用）。其中 C#/F#/VB.NET 本轮在 Linux `.NET SDK 10.0.405` `net10.0` 上通过，本轮同时在 Windows PC（.NET SDK 11.0.101、.NET 10 运行时与 .NET Framework 4.7.2 参考程序集）上通过 `net10.0` 与 `net472` 各 112/105/113 项检查；Java 在 Linux 云主机使用 OpenJDK 17（`--release 8`）构建并通过测试；Swift 在 Linux 云主机使用官方 Swift 6.0.3（Ubuntu 22.04）构建并通过 272 项检查、ASan/LeakSanitizer 与示例；统一构建、测试命令与覆盖范围见 [`bindings/README.md`](bindings/README.md)。

绑定统一使用 C ABI 的表达式与多项式语义：语言侧对象拥有对应句柄并负责释放，错误经各语言异常或错误返回传递。

## 缓存与线程约定

缓存由进程级 LRU 管理，默认每个缓存容量 1000，可通过环境变量调整：

- `SYMCPP_USE_CACHE=yes|no|debug`（`debug` 会在命中时重新计算并校验一致性）；
- `SYMCPP_CACHE_SIZE=N|None`（`0` 表示禁用，`None` 表示无界）。

缓存和表达式单例不保证线程安全；默认约定调用方为单线程，或者自行加锁。

## 仓库结构

| 路径 | 内容 |
|---|---|
| `include/symcpp/` | 公共 C++ 与 C ABI 头文件 |
| `src/` | C++ 实现与 `src/capi/symcpp_c.cpp` |
| `tests/` | 黄金用例、API 测试、边界与 C ABI 冒烟测试 |
| `bindings/` | Python、Rust、Go、Fortran、Haskell、D、C#、F#、VB.NET、Java、Swift 语言绑定 |
| `docs/symcpp-mapping.md` | SymPy → C++ 模块对应表、边界说明与基准数据 |
| `sympy/` | 当前同步基准的上游 SymPy 参考源码（用于生成与核对基准，随同步更新） |
| `tools/` | 辅助生成脚本 |
| `.github/workflows/symcpp-build.yml` | master PR 与 master push 构建、测试与 `Build` 预发布工作流 |
| `.github/workflows/publish-pypi.yml` | PyPI Trusted Publishing 发布工作流（仅 `v*` 正式 Release；发布 job 受 `pypi` 环境保护，仅仓库所有者可审批） |
| `docs/pypi-release.md` | PyPI 发布配置、权限模型与一次性 GitHub Environment / PyPI Trusted Publisher 设置说明 |

## 已知边界

当前切片不覆盖的上游能力会在 `docs/symcpp-mapping.md` 中逐项记录，例如：非交换表达式、`Order` 节点、`Infinity`/`NaN`、自定义函数节点，以及部分级数、极限、积分、求解和打印边界。调用不支持的能力时会抛出对应错误，不会静默返回错误结果。

## 许可证

本项目沿用 SymPy 的 New BSD License，详见 [`LICENSE`](LICENSE)。SymC++ 与 SymPy 项目及 NumFOCUS 无隶属关系。
