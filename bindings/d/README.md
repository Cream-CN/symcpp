# SymC++ D 语言绑定

基于 `symcpp_c_shared` 共享库导出的 C ABI（[`include/symcpp/symcpp.h`](../../include/symcpp/symcpp.h)），
提供 D 语言安全封装模块 `symcpp`。不依赖 Python 解释器，也不需要安装 DUB 或第三方包。

## 目录结构

- [`src/symcpp/cabi.d`](src/symcpp/cabi.d)：`symcpp.cabi` 模块，`extern(C)` 原始声明，
  与 `symcpp.h` 一一对应，可直接导入用于底层调用。
- [`src/symcpp/package.d`](src/symcpp/package.d)：`symcpp` 模块，安全封装：
  `Expr` 类（析构自动释放、可显式 `close()`）、`SymError` 异常、`ExpandOptions`、
  `Factor`、`CrtResult`、`TriState` 以及各功能函数。
- [`tests/test_symcpp.d`](tests/test_symcpp.d)：核心/解析/展开/假设/逻辑/数论断言测试。
- [`examples/basic.d`](examples/basic.d)：基础用法示例。

## 工具链

已在 VM 的 Ubuntu 22.04 上用 LDC 1.28.0（DMD 前端 2.098.0）验证：

```bash
sudo apt-get install -y --no-install-recommends ldc
ldc2 --version
```

使用其他 D2 编译器（如 GDC、DMD）时只需将下文命令中的 `ldc2` 替换为对应编译器。

## 构建与测试

先在仓库根目录构建共享库（需要 `libsymcpp_c.so`）：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_SHARED=ON
cmake --build build --target symcpp_c_shared
```

编译并运行绑定测试（仓库根目录执行）：

```bash
mkdir -p bindings/d/build
ldc2 -i -O2 -Ibindings/d/src -of=bindings/d/build/symcpp-test \
  bindings/d/tests/test_symcpp.d -L-Lbuild -L-lsymcpp_c
LD_LIBRARY_PATH="$PWD/build" ./bindings/d/build/symcpp-test
```

`-i` 让 LDC 一并编译被导入的 `symcpp` 与 `symcpp.cabi` 模块；若只编译调用方源文件而
不加 `-i`，链接时会缺少 `symcpp` 模块的对象符号。`-L-Lbuild -L-lsymcpp_c` 指定共享库
的链接路径与库名，运行时通过 `LD_LIBRARY_PATH` 找到 `libsymcpp_c.so`。

编译并运行示例：

```bash
ldc2 -i -O2 -Ibindings/d/src -of=bindings/d/build/basic \
  bindings/d/examples/basic.d -L-Lbuild -L-lsymcpp_c
LD_LIBRARY_PATH="$PWD/build" ./bindings/d/build/basic
```

示例实际输出：

```text
expr:      (x + 1)**2
srepr:     Pow(Add(Integer(1), Symbol('x')), Integer(2))
latex:     \left(x + 1\right)^{2}
expanded:  x**2 + 2*x + 1
pi:        3.1415926535897932385
assumptions: 2 positive -> yes
factorint(360): 2^3 * 3^2 * 5^1
```

测试实际输出：`symcpp D binding tests passed`（全部断言通过）。

## 使用示例

```d
import symcpp;
import std.stdio : writeln;

void main() {
    auto x = symbol("x");
    auto expr = pow(add([x, integer(1)]), integer(2));

    writeln(expr.str());        // (x + 1)**2
    writeln(expr.srepr());      // Pow(Add(Integer(1), Symbol('x')), Integer(2))
    writeln(expr.latex());      // \left(x + 1\right)^{2}
    writeln(expr.expand().str()); // x**2 + 2*x + 1

    auto parsed = parseExprEx("2x^2", ParseImplicit | ParseConvertXor);
    writeln(parsed.str());      // 2*x**2

    auto modOptions = withModulus(defaultExpandOptions(), 5);
    auto modded = expandWithOptions(parseExpr("(3*x + 1)**2"), modOptions);
    writeln(modded.str());      // 4*x**2 + x + 1

    writeln(pi().evalf(20).str()); // 3.1415926535897932385
    writeln(assumption(integer(2), "positive") == TriState.yes); // true
}
```

## 接口覆盖

- **构造与算术**：`symbol`、`integer`、`rational`、`imaginaryUnit`、`exp1`、`pi`、
  `zoo`、`exp`、`log`、`factorial`、`subfactorial`、`factorial2`、
  `risingFactorial`、`fallingFactorial`、`binomial`、`add`、`mul`、`pow`，
  以及便捷的 `neg`、`sub`、`divide`。
- **打印、解析与求值**：`exprToString`（及别名 `toString`）、`toSRepr`、`toLaTeX`、
  `sympify`、`parseExpr`、`parseExprEx`（`ParseImplicit`、`ParseConvertXor`、
  `ParseRational`）、`evalf`（要求 `digits >= 1`，否则抛 `SymError`）。
- **展开**：`expand`、`expandWithOptions`、`expandMul`、`expandMultinomial`、
  `expandLog`、`expandPowerBase`、`expandPowerExp`、`expandFunc`；
  `ExpandOptions` 的字段与 `sym_expand_options_t` 对应，`defaultExpandOptions()`
  给出默认选项，`withModulus(opts, m)` 设置模数展开。
  `static assert` 校验原始结构体大小为 72 字节、`modulus` 偏移为 64。
- **假设**：`assumption` 返回 `TriState`（`yes`/`no`/`unknown`）或抛 `SymError`。
- **逻辑**：`booleanTrue`、`booleanFalse`、`asBoolean`、`logicalNot`、`logicalAnd`、
  `logicalOr`、`logicalXor`、`logicalNand`、`logicalNor`、`logicalXnor`、
  `logicalExclusive`、`implies`、`equivalent`、`ite`；谓词 `isLiteral`、`isNNF`、
  `isCNF`、`isDNF`、`isANF`；转换 `toNNF`、`toCNF`、`toDNF`、`toANF`、
  `eliminateImplications`、`simplifyLogic`、`gateInputCount`。
- **数论**：`prime`、`primePi`、`nextPrime`、`prevPrime`、`primorial`、`isPrime`、
  `factorInt`、`divisors`、`totient`、`mobius`、`symmetricResidue`、`crt`、
  `legendreSymbol`、`jacobiSymbol`。两段式数组接口（`factorInt`、`divisors`）
  内部先查询数量再填充；`crt` 返回 `CrtResult`（`found == false` 表示无解，
  长度不一致抛 `SymError`；空数组 `crt([], [])` 按 C ABI 约定成功返回
  `(residue=0, modulus=1)`，`null` 切片等价于空数组）。

`Expr` 类还提供方法形式：`str`、`srepr`、`latex`、`evalf`、`expand`、
`expandWithOptions`、`expandMul`、`expandMultinomial`、`expandLog`、
`expandPowerBase`、`expandPowerExp`、`expandFunc`、`assumption`，以及
`override toString()`（供 `writeln` 等格式化使用，内部异常时返回 `"<error>"`）。

## 内存、错误与线程约定

- `Expr` 持有 C ABI 句柄；对象析构时调用 `sym_expr_free`，也可显式调用 `close()`
  立即释放（可重复调用）。已关闭表达式或 `null` 传入包装函数会抛
  `SymError(SymStatus.invalidArgument, ...)`，不会解引用空句柄。
- C ABI 返回非 `SYM_OK` 状态时统一抛 `SymError`（含 `SymStatus` 与状态消息）；
  底层调用仍可通过 `import symcpp.cabi;` 直接使用。
- SymC++ 内部缓存与表达式单例不保证线程安全；本绑定与其它语言绑定一致，
  **默认调用方为单线程，或自行对所有 SymC++ 调用加锁**。D 的 GC finalizer
  可能在任意线程运行，因此多线程程序应在每个线程内显式管理 `Expr` 生命周期
  （例如在退出前调用 `close()`），并避免在 GC 运行期间调用 SymC++。

## VM 验证记录

- `ldc2 --version`：LDC 1.28.0（DMD v2.098.0，LLVM 11.1.0）。
- 绑定测试：`symcpp D binding tests passed`，覆盖构造/算术（含 `neg`/`sub`/
  `divide`）/打印/解析/展开（含模数选项）/假设/逻辑（含空 n-ary 恒等元、
  `isNNF`/`toNNF` 的 `simplify=true` 与 `toANF` 的 `deep=true` 默认值）/数论
  （含 `factorInt(1)`、`divisors(1)`）、异常路径、`crt` 无解/长度不匹配/
  空数组与 `null` 切片、关闭表达式再次使用抛错、重复 `close()` 等。
- 示例：编译并运行成功，输出见上文。
