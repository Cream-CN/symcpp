# SymC++ 模块对应表（SymPy → C++）

上游冻结基准：`Cream-CN/symcpp` master `0e98924aa6e5aee612cbe94dcce0f2af10583a86`
（与上游 `sympy/sympy` 同一提交）。C++ 代码直接照该提交的 Python 源码逐模块改写；
类名、函数名、目录层次、规范化规则与打印规则保持一一对应。

## 约定

- 语言标准：C++14（`-std=c++14 -pedantic`，不使用 C++17 及以上特性）。
- 唯一第三方依赖：Boost（仅头文件；当前用到 `boost::multiprecision::cpp_int`）。
  Boost 类型只出现在 `src/` 内部头文件中，`include/symcpp/` 公共头不出现 Boost。
- 命名空间：`symcpp`（内部实现细节在 `symcpp::detail`，打印器在 `symcpp::printing`）。
- 表达式句柄：`symcpp::ExprPtr = std::shared_ptr<const symcpp::Basic>`，节点不可变。
- 对外 C ABI：`include/symcpp/symcpp.h`，不透明句柄 `sym_expr_t`，错误码 + `sym_last_status()`。
- 验收：`tests/golden/golden.tsv` 由未修改的冻结 SymPy 生成，C++ runner 逐字符比对 `str`/`srepr`。

## 文件对应（第一批切片）

| SymPy 源文件 | C++ 公共头 | C++ 实现 | 状态 |
|---|---|---|---|
| `sympy/core/coreerrors.py` | `include/symcpp/core/coreerrors.hpp` | `src/core/coreerrors.cpp` | 切片完成 |
| `sympy/core/basic.py` | `include/symcpp/core/basic.hpp` | `src/core/basic.cpp` | 切片完成 |
| `sympy/core/singleton.py` | `include/symcpp/core/singleton.hpp` | `src/core/singleton.cpp` | 切片完成 |
| `sympy/core/symbol.py` | `include/symcpp/core/symbol.hpp` | `src/core/symbol.cpp` | 切片完成（无假设关键字） |
| `sympy/core/numbers.py` | `include/symcpp/core/numbers.hpp` | `src/core/numbers.cpp` | 切片完成（Integer/Rational/ImaginaryUnit） |
| `sympy/core/expr.py` | `include/symcpp/core/expr.hpp` | `src/core/expr.cpp` | 切片完成（排序/有序项/有序因子） |
| `sympy/core/add.py` | `include/symcpp/core/add.hpp` | `src/core/add.cpp` | 切片完成 |
| `sympy/core/mul.py` | `include/symcpp/core/mul.hpp` | `src/core/mul.cpp` | 切片完成（含有理幂合并） |
| `sympy/core/power.py` | `include/symcpp/core/power.hpp` | `src/core/power.cpp` | 切片完成（含 _eval_power / _eval_expand_power_base） |
| `sympy/printing/str.py`、`precedence.py` | `include/symcpp/printing/str.hpp` | `src/printing/str.cpp` | 切片完成 |
| `sympy/printing/repr.py` | `include/symcpp/printing/repr.hpp` | `src/printing/repr.cpp` | 切片完成 |
| `sympy/core/sorting.py` | （内部） | `src/core/expr.cpp`（`detail::sort_key_cmp`） | 切片完成（default_sort_key） |
| C ABI 出口（新增） | `include/symcpp/symcpp.h` | `src/capi/symcpp_c.cpp` | 切片完成 |
| `sympy/core/assumptions.py`、`assumptions_generated.py`、`facts.py`、`logic.py` | `include/symcpp/core/assumptions.hpp` | `src/core/assumptions.cpp`、`assumptions_handlers.cpp`、`assumptions_rules.cpp` | 切片完成（种子 + 规则闭包 + 各节点 `_eval_is_*`） |

## 当前切片的已知边界（后续切片补齐）

- `numbers.py` 仅覆盖 Integer / Rational / ImaginaryUnit；Float、Infinity、NaN、
  ComplexInfinity（zoo）未覆盖。
- `symbol.py` 仅覆盖无假设的普通 Symbol；`Dummy`、`Wild`、假设系统未覆盖。
- `power.py`：`0**负数`（`zoo`）按未实现处理并抛出领域错误；Float/Infinity/NaN
  指数未覆盖。已按冻结源码移植 Rational/Integer/NegativeOne/ImaginaryUnit 的
  `_eval_power`、`Mul._eval_power` / `_eval_expand_power_base`，包含负底数分数幂、
  复数 `I` 提取、负指数自动有理化与数值有理幂合并。
- `mul.py` 中的 `Integer._eval_power` 因子分解使用 32768 以内试除；超出范围的
  剩余合因子会作为一个因子保留（当前 golden 与补充随机差分用例均为小整数）。
- `add.py` / `mul.py`：仅可交换表达式；非交换部分、Order 项、求值开关未覆盖。
- 打印器：仅上述节点；`sstr` 为 `StrPrinter` 语义，`srepr` 为 `ReprPrinter` 语义。
- `assumptions.py`：规则表（30 个 fact / 482 条 alpha / 37 条 beta / 480 条 prereq）
  由 `tools/gen_assumptions.py` 从 `assumptions_generated.py` 离线生成，不在运行时
  依赖 Python。`FactKB._tell` 在遇到冲突时保留先写入的值，不抛
  `InconsistentAssumptions`（本移植不建模三值冲突检测）。
- `assumptions.py`：`_ask` 的 prereq 展开顺序按规则表固定遍历，SymPy 用的是集合
  迭代顺序；两者得到的闭包相同，只是枚举次序不同。
- 数值节点（纯 Integer/Rational 构成的 Add/Mul/Pow）的符号由
  `src/core/numeric_sign.cpp` 的 128 位定点有理区间算术给出，而不是 SymPy 的
  `evalf(2)` + `pure_complex`：区间跨零、|指数| > 32、根次 > 16 时返回 Unknown。
- `pow._eval_is_extended_real` / `_eval_is_imaginary` 的 `arg(base)` 只解析本切片能
  精确命名的辐角（实数的 0/π、`±I`、以及它们的有理幂与乘积），其余仍返回 Unknown。
- `exprtools._monotonic_sign`（`is_monotonic` 相关事实）未移植：在无假设符号域内
  SymPy 对这些表达式一律返回 None，与当前行为等价。
- Symbol 仍不支持假设关键字（`Symbol("x", positive=True)`），因此带假设的符号域
  暂不可表达。

## 构建与测试

```sh
cmake -S . -B build -DSYMCPP_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

重新生成 golden（需要完整 checkout 的 sympy 与 mpmath）：

```sh
python tests/golden/gen_golden.py            # 由 cases.txt 重新生成 golden.tsv
python tests/golden/gen_golden.py --random 150  # 追加随机差分用例到 cases.txt
python tests/golden/gen_assumptions.py       # 重新生成 golden_assumptions.tsv
python tests/golden/differential.py          # 随机差分：多组 seed × N 条 recipe
```