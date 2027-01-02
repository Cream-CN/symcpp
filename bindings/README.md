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

Rust、Haskell、Fortran 编译器与工具链只需在运行对应绑定时安装；C++ 主库本身仍然
只依赖 C++14 编译器、CMake 与 Boost 头文件。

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

## 统一错误与线程约定

- 每个绑定的调用在 C ABI 返回 `NULL`/`-1`/`0` 且 `sym_last_status() != SYM_OK`
  时转换为对应语言的错误对象（Python `SymCppError`、Rust `SymError`、Go `*Error`、
  Fortran `sym_status()`/`sym_error_message()`、Haskell `SymError`）。
- SymC++ 内部缓存与表达式单例不保证线程安全；所有绑定默认要求调用方单线程，
  或在外部加锁。Go 的 cgo 调用和 Haskell 的 `foreign import` 不会自动加锁。
- 各绑定当前覆盖的接口范围见各子目录 README；核心表达式接口五种语言一致，
  Python 绑定额外完整覆盖多项式 `Poly` 与逻辑真值表，Haskell/Fortran/Go/Rust
  覆盖核心 + 逻辑 + 数论常用子集。
