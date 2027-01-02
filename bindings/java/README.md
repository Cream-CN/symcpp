# SymC++ Java 绑定

基于 `libsymcpp_c` 共享库导出的 C ABI（[`include/symcpp/symcpp.h`](../../include/symcpp/symcpp.h)），
通过 JNI 提供 Java 封装（包 `symcpp`，静态入口类 `Sym`）。不依赖 Python
解释器、第三方 Java 库或构建工具，仅依赖 JDK（含 JNI 头文件）与 C 编译器。

## 目录结构

- [`src/symcpp/`](src/symcpp)：Java 公共 API
  - `Sym.java`：静态入口 `Sym`，构造、算术、解析/打印/求值、展开、假设、逻辑与数论封装。
  - `Expr.java`：`Expr` 句柄类，实现 `AutoCloseable`，`close()` 幂等、终结器兜底，
    提供 `str()`/`srepr()`/`latex()`/`evalf()`/`expand*()`/`assumption()` 等便捷方法。
  - `Native.java`：包内 JNI 原生方法声明（77 个），默认加载 `symcpp_java`
    原生库，也可用 `-Dsymcpp.java.library=/绝对路径/libsymcpp_java.so` 指定。
  - `Core.java`：UTF-8 字符串编解码、状态检查、`SymError` 包装与句柄校验。
  - `SymStatus.java`、`TriState.java`、`SymError.java`、`ParseFlags.java`、
    `ExpandOptions.java`、`Factor.java`、`CrtResult.java`：状态、三值假设、异常、
    解析位标志、展开选项、数论结果类型。
- [`native/symcpp_java.c`](native/symcpp_java.c)：JNI 桥接层，逐一调用 C ABI；
  字符串通过 UTF-8 `byte[]` 传递并由 Java 侧编码/解码（避免 modified UTF-8 差异），
  返回的 C 字符串复制到 Java 数组后立即 `sym_string_free`；表达式句柄用 `long`
  传递；`factorInt`/`divisors`/`crt` 在原生层完成查询与数组填充。
- [`tests/symcpp/tests/SymCppTests.java`](tests/symcpp/tests/SymCppTests.java)：
  无第三方测试框架的控制台断言测试，当前 **120 项检查**。
- [`examples/symcpp/examples/Basic.java`](examples/symcpp/examples/Basic.java)：基础示例。
- [`Makefile`](Makefile)：构建 JNI 库、Java 类与 `symcpp-java.jar`，并运行测试与示例。

## 工具链与原生库

- 需要 JDK（含 `javac`、`jar`、`java` 与 JNI 头文件 `include/jni.h`、`include/<platform>/jni_md.h`）。
  Makefile 使用 `--release 8` 生成 Java 8 字节码，因此构建 JDK 需为 9+（本机验证使用
  Temurin JDK `17.0.13`，并额外用系统 OpenJDK `11.0.33` 运行时运行测试与示例通过）。
- 需要 C99 编译器（`gcc`/`cc`）。Linux/macOS 下 Makefile 会为 JNI 库写入指向
  `SYMCPP_LIB_DIR` 的 rpath；Windows MSYS2 MinGW 下产物为 `symcpp_java.dll`
  （未在 Windows 实机验证）。
- 需要先构建原生共享库 `symcpp_c`（Linux 为 `build/libsymcpp_c.so`）：

  ```bash
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYMCPP_BUILD_SHARED=ON
  cmake --build build --target symcpp_c_shared
  ```

## 构建与测试

在仓库根目录执行（`JAVA_HOME` 指向 JDK 根目录）：

```bash
JAVA_HOME=/path/to/jdk make -C bindings/java SYMCPP_LIB_DIR="$PWD/build" test example
```

常用目标：

```bash
JAVA_HOME=/path/to/jdk make -C bindings/java SYMCPP_LIB_DIR="$PWD/build" all     # JNI 库 + jar
JAVA_HOME=/path/to/jdk make -C bindings/java SYMCPP_LIB_DIR="$PWD/build" test    # 运行测试
JAVA_HOME=/path/to/jdk make -C bindings/java SYMCPP_LIB_DIR="$PWD/build" example # 运行示例
JAVA_HOME=/path/to/jdk make -C bindings/java clean
```

产物位于 `bindings/java/build/`：

- `libsymcpp_java.so`（macOS 为 `.dylib`，Windows 为 `symcpp_java.dll`）
- `symcpp-java.jar` 与 `classes/`、`test-classes/`、`example-classes/`

运行时默认通过 `-Djava.library.path=bindings/java/build` 查找 `symcpp_java`；
Java 侧也可通过 `-Dsymcpp.java.library=/绝对路径/libsymcpp_java.so` 直接加载。
JNI 库依赖 `libsymcpp_c.so`，Linux 构建时已写入指向 `SYMCPP_LIB_DIR` 的 rpath；
若移动了产物或需重新指定，可同时设置 `LD_LIBRARY_PATH="$PWD/build"`。

手动运行示例：

```bash
java -Djava.library.path=bindings/java/build \
  -cp bindings/java/build/classes:bindings/java/build/example-classes \
  symcpp.examples.Basic
```

示例实际输出：

```text
expr: (x + 1)**2
expanded: x**2 + 2*x + 1
latex: x^{2} + 2 x + 1
pi: 3.1415926535897932385
```

测试实际输出：`symcpp Java binding tests passed (120 checks)`。

## 使用示例

```java
import symcpp.Expr;
import symcpp.ExpandOptions;
import symcpp.ParseFlags;
import symcpp.Sym;

public class Demo {
    public static void main(String[] args) {
        try (Expr x = Sym.symbol("x");
             Expr one = Sym.integer(1);
             Expr two = Sym.integer(2);
             Expr sum = Sym.add(x, one);
             Expr expr = Sym.pow(sum, two);
             Expr expanded = expr.expand()) {
            System.out.println(expr.str());       // (x + 1)**2
            System.out.println(expr.srepr());     // Pow(Add(Integer(1), Symbol('x')), Integer(2))
            System.out.println(expr.latex());     // \left(x + 1\right)^{2}
            System.out.println(expanded.str());   // x**2 + 2*x + 1
            System.out.println(expanded.latex()); // x^{2} + 2 x + 1
        }

        try (Expr parsed = Sym.parseExprEx("2x^2", ParseFlags.IMPLICIT | ParseFlags.CONVERT_XOR)) {
            System.out.println(parsed.str());     // 2*x**2
        }

        ExpandOptions options = Sym.withModulus(Sym.defaultExpandOptions(), 5);
        try (Expr input = Sym.parseExpr("(3*x + 1)**2");
             Expr modded = Sym.expandWithOptions(input, options)) {
            System.out.println(modded.str());     // 4*x**2 + x + 1
        }

        try (Expr pi = Sym.pi();
             Expr value = Sym.evalf(pi, 20)) {
            System.out.println(value.str());      // 3.1415926535897932385
        }
    }
}
```

## 接口覆盖

- **构造与算术**：`Sym.symbol`、`integer`、`rational`、`imaginaryUnit`、`exp1`、`pi`、
  `zoo`、`exp`、`log`、`factorial`、`subfactorial`、`factorial2`、`risingFactorial`、
  `fallingFactorial`、`binomial`、`add`、`mul`、`pow`，以及 `neg`、`sub`、`divide`。
  Java 不支持运算符重载，因此使用 `Sym.add` 等静态方法。
- **打印、解析与求值**：`Expr.str`/`srepr`/`latex` 与 `Sym.str`/`srepr`/`latex`、
  `Expr.toString()`（已关闭时返回 `<error>`）、`Sym.sympify`、`parseExpr`、
  `parseExprEx`（`ParseFlags.NONE`/`IMPLICIT`/`CONVERT_XOR`/`RATIONAL`）、
  `evalf`（默认 15 位；显式传入时要求 `digits >= 1`，否则抛 `SymError`）。
- **展开**：`expand`、`expandWithOptions`、`expandMul`、`expandMultinomial`、
  `expandLog`、`expandPowerBase`、`expandPowerExp`、`expandFunc`；`ExpandOptions`
  对应 `sym_expand_options_t`（15 个布尔标志 + `hasModulus`/`modulus`），
  `Sym.defaultExpandOptions()` 给出默认值，`Sym.withModulus(options, m)` 返回设置了
  `hasModulus`/`modulus` 的副本。JNI 侧用 C 结构体 `sym_expand_options_t` 逐字段
  填充后传给 `sym_expand_with_options`，模数展开测试覆盖偏移与布局。
- **假设**：`Sym.assumption(expr, fact)` / `expr.assumption(fact)` 返回 `TriState`
  （`YES`/`NO`/`UNKNOWN`）；未知谓词或错误时抛 `SymError`。
- **逻辑**：`booleanTrue`、`booleanFalse`、`asBoolean`、`logicalNot`、`logicalAnd`、
  `logicalOr`、`logicalXor`、`logicalNand`、`logicalNor`、`logicalXnor`、
  `logicalExclusive`、`implies`、`equivalent`、`ite`；谓词 `isLiteral`、`isNnf`、
  `isCnf`、`isDnf`、`isAnf`；转换 `toNnf`、`toCnf`、`toDnf`、`toAnf`、
  `eliminateImplications`、`simplifyLogic`、`gateInputCount`。
- **数论**：`prime`、`primePi`、`nextPrime`、`prevPrime`、`primorial`、`isPrime`、
  `factorInt`（返回 `Factor[]`）、`divisors`（返回 `long[]`）、`totient`、`mobius`、
  `symmetricResidue`、`crt`（返回 `CrtResult`，`found == false` 表示无解；长度不一致
  或 `null` 数组抛 `SymError`，空数组 `crt([], [])` 按 C ABI 约定成功返回 `(0, 1)`）、
  `legendreSymbol`、`jacobiSymbol`。

## 内存、错误与线程约定

- `Expr` 持有 `sym_expr_t*` 句柄（以 Java `long` 保存），实现 `AutoCloseable`：
  `close()` 立即调用 `sym_expr_free` 且幂等，可配合 `try-with-resources`；对象还有
  终结器兜底（Java 9+ 中 `finalize()` 已废弃，仅作兜底）。已关闭表达式或 `null`
  传给包装函数会抛 `SymError(SymStatus.INVALID_ARGUMENT, ...)`。
- C ABI 返回非 `SYM_OK` 状态时统一抛 `SymError`（`RuntimeException`，带
  `getStatus()` 与状态消息）。输入字符串按标准 UTF-8 编码为 `byte[]` 后传 JNI，
  返回的 C 字符串复制后立即释放；错误状态消息同样按 UTF-8 解码。
- SymC++ 内部缓存与表达式单例不保证线程安全；本绑定与其它语言绑定一致，
  **默认调用方为单线程，或自行对所有 SymC++ 调用加锁**。Java 终结器运行在 GC
  相关线程且时机不确定；长期运行或多线程程序应使用 `try-with-resources` 或显式
  `close()`，避免依赖终结器释放句柄。

## VM（Linux）验证记录

- 环境：Linux 云主机，OpenJDK 17.0.13（Temurin JDK，`--release 8`）用于构建，
  系统 OpenJDK 11.0.33 运行时额外验证测试（120 项）与示例通过；使用仓库已有
  `build/libsymcpp_c.so`（CMake Release）。
- `native/symcpp_java.c` 用 `gcc -O2 -std=c99 -Wall -Wextra -fPIC -shared` 编译通过
  （0 警告 0 错误）；`nm -D` 核对 77 个 `Native.java` 原生方法均有同名
  `Java_symcpp_Native_*` 导出符号，无缺失或多余。
- 修复记录：
  - 初版 JNI 桥接中 `call_nary` 误写 `(env)->ExceptionCheck(env)`，编译报
    `*env is a pointer`，已改为 `(*env)->ExceptionCheck(env)`。
  - 初版测试用 `parseExprEx("2*x^2")` 期望 `2*x**2`，但默认 flags 未启用
    `ConvertXor`，`^` 被解析为 `~(2*x)`；修正为 `parseExprEx("2*x**2")` 验证默认
    flags，并保留 `Implicit | ConvertXor` 的 `2x^2 -> 2*x**2` 用例。
- 测试覆盖：构造/算术/打印/解析/展开（含模数选项及 `ExpandOptions` 默认值/副本）/
  假设/逻辑/数论、额外组合函数与布尔常量/`expandPowerBase`/`expandPowerExp`、
  `crt` 默认参数/无解/长度不匹配/`null` 数组/空数组 `(0,1)`、空 n-ary 恒等元、
  `isNnf`/`toNnf` 的 `simplify=true` 与 `toAnf` 的 `deep=true` 默认值、
  `factorInt(1)`/`divisors(1)`、`assumption` 的 `null`/空谓词、关闭与重复关闭、
  关闭后使用、`null` 表达式与 `null` 参数数组等；输出
  `symcpp Java binding tests passed (120 checks)`。
- 示例输出与上文一致；`make all` 生成 `build/libsymcpp_java.so` 与
  `build/symcpp-java.jar`（约 20 KB）。
