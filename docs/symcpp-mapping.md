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
| `sympy/core/numbers.py` | `include/symcpp/core/numbers.hpp` | `src/core/numbers.cpp` | 切片完成（Integer/Rational/ImaginaryUnit/Exp1/Pi/ComplexInfinity） |
| `sympy/core/numbers.py`（Float）及 mpmath `mpf`/`mpc` 基础运算 | `include/symcpp/core/numbers.hpp`（`Float`） | `src/core/float.cpp`、`src/core/mpf.cpp`、`src/core/mpfc.cpp`、`src/core/mpf_internal.hpp` | 切片完成（二进制浮点 Float，精度以位数计；mpf/mpc 用 Boost cpp_int 内部实现） |
| `sympy/core/numval`（数值系数包装，内部） | （无公共头） | `src/core/numval.cpp`、`src/core/numval_internal.hpp` | 切片完成（Rational/Float 混合运算的运算符分派与精度规则） |
| `sympy/core/expr.py` | `include/symcpp/core/expr.hpp` | `src/core/expr.cpp` | 切片完成（排序/有序项/有序因子） |
| `sympy/core/add.py` | `include/symcpp/core/add.hpp` | `src/core/add.cpp` | 切片完成 |
| `sympy/core/mul.py` | `include/symcpp/core/mul.hpp` | `src/core/mul.cpp` | 切片完成（含有理幂合并） |
| `sympy/core/power.py` | `include/symcpp/core/power.hpp` | `src/core/power.cpp` | 切片完成（含 _eval_power / _eval_expand_power_base） |
| `sympy/printing/str.py`、`precedence.py` | `include/symcpp/printing/str.hpp` | `src/printing/str.cpp` | 切片完成 |
| `sympy/printing/repr.py` | `include/symcpp/printing/repr.hpp` | `src/printing/repr.cpp` | 切片完成 |
| `sympy/printing/latex.py`、`precedence.py`（LaTeX 切线）、`conventions.py`（super/subscript） | `include/symcpp/printing/latex.hpp`（`LatexSettings`、`LatexPrinter`、`latex`） | `src/printing/latex.cpp` | 切片完成（当前已实现的数值/符号/Add/Mul/Pow/exp/log/阶乘组合/布尔节点；含 mode、mul_symbol、根号/分数折叠、希腊字母与修饰符、super/subscript、min/max 等设置） |
| `sympy/core/sorting.py` | （内部） | `src/core/expr.cpp`（`detail::sort_key_cmp`） | 切片完成（default_sort_key） |
| C ABI 出口（新增） | `include/symcpp/symcpp.h` | `src/capi/symcpp_c.cpp` | 切片完成 |
| `sympy/core/assumptions.py`、`assumptions_generated.py`、`facts.py`、`logic.py` | `include/symcpp/core/assumptions.hpp` | `src/core/assumptions.cpp`、`assumptions_handlers.cpp`、`assumptions_rules.cpp` | 切片完成（种子 + 规则闭包 + 各节点 `_eval_is_*`；含 Exp1/Pi 种子与 exp/log 假设处理器） |
| `sympy/core/evalf.py` | `include/symcpp/core/evalf.hpp` | `src/core/evalf.cpp` | 切片完成（`evalf`/`N`、`evalf_add`/`evalf_mul`/`evalf_pow`、`evalf_exp`/`evalf_log`、Exp1/Pi 表项、数值 `expand()` 管线、`_eval_evalf` 链） |
| `sympy/functions/elementary/exponential.py`（exp/log 切片） | `include/symcpp/functions/elementary/exponential.hpp` | `src/functions/elementary/exponential.cpp` | 切片完成（`exp`/`log` 类、`eval` 构造规则、eager expansion 的常用分支） |
| `sympy/functions/combinatorial/factorials.py`（factorials 切片） | `include/symcpp/functions/combinatorial/factorials.hpp` | `src/functions/combinatorial/factorials.cpp` | 切片完成（`factorial`/`subfactorial`/`factorial2`/`RisingFactorial(rf)`/`FallingFactorial(ff)`/`binomial`；`ComplexInfinity` 节点与算术吸收） |
| `sympy/logic/boolalg.py`（命题逻辑切片） | `include/symcpp/logic/boolalg.hpp` | `src/logic/boolalg.cpp` | 切片完成（布尔节点、NNF/CNF/DNF/ANF、真值表、Quine-McCluskey SOP/POS、`simplify_logic`、`gateinputcount`；打印器与假设接入见对应实现） |
| `sympy/parsing/sympy_parser.py`、`sympy/core/sympify.py` | `include/symcpp/parsing/sympify.hpp` | `src/parsing/sympy_parser.cpp`、`src/parsing/sympify.cpp`、`src/parsing/sympy_global_names.hpp`（生成表） | 切片完成（Python 风格 tokenizer、12 个 token 变换、`parse_expr`、`sympify` 字符串/数值/ExprPtr 重载、C ABI 解析入口） |
| `sympy/ntheory/{primetest,generate,factor_,modular,residue_ntheory,digits}.py` 与 `sympy/functions/combinatorial/numbers.py` 中 moved functions | `include/symcpp/ntheory/{primetest,generate,factor,modular,residue_ntheory,digits,ntheory}.hpp` | `src/ntheory/{primetest,generate,factor_,modular,residue_ntheory,digits}.cpp`、`src/ntheory/ntheory_internal.hpp` | 切片完成（素数判定/生成、分解、除数与算术函数、同余、二次剩余与原根、数字进制；公共整数 API 为 `long long`） |
| `sympy/polys/domains/{domain,ring,field,simpledomain,characteristiczero,compositedomain,conjugatedomain,domainelement,groundtypes,integerring,rationalfield,pythonrational,pythonintegerring,pythonrationalfield}.py`、`sympy/external/pythonmpq.py`、`sympy/polys/polyerrors.py` | `include/symcpp/polys/domains/{domain,ring,field,simpledomain,characteristiczero,compositedomain,conjugatedomain,domainelement,groundtypes,pythonrational,integerring,rationalfield}.hpp`、`include/symcpp/polys/domains.hpp`、`include/symcpp/polys/polyerrors.hpp` | `src/polys/domains/{domain,pythonrational,integerring,rationalfield}.cpp`、`src/polys/domains/domains_internal.hpp` | 切片完成（Domain 层次与标志、ZZ/QQ、PythonRational、Ring/Field 默认算法及错误类型；元素为 64 位存储） |

## 当前切片的已知边界（后续切片补齐）

- `numbers.py` 已覆盖 Integer / Rational / ImaginaryUnit / Float / Exp1(E) / Pi(pi) /
  ComplexInfinity(zoo)；Infinity、NaN 仍未覆盖（非有限 Float 输入不支持）。
  `zoo` 的 `Add`/`Mul`/`Pow` 常用规则已接入（有限项吸收、`1/zoo=0`、`zoo**n`），
  但上游结果为 `nan` 的 `zoo + zoo`、`zoo * 0` 在当前切片抛 `BaseCoreError`。
- `symbol.py` 仅覆盖无假设的普通 Symbol；`Dummy`、`Wild`、假设系统未覆盖。
- `power.py`：已按冻结源码移植 Rational/Integer/NegativeOne/ImaginaryUnit 的
  `_eval_power`、`Mul._eval_power` / `_eval_expand_power_base`，包含负底数分数幂、
  复数 `I` 提取、负指数自动有理化与数值有理幂合并；`0**负数`（Rational/Float
  负指数）返回 `zoo`，`zoo**正数` 为 `zoo`、`zoo**负数` 为 `0`、`zoo**0` 为 `1`。
  Float/Infinity/NaN 指数仍未完全覆盖。
- `mul.py` 中的 `Integer._eval_power` 因子分解使用 32768 以内试除；超出范围的
  剩余合因子会作为一个因子保留（当前 golden 与补充随机差分用例均为小整数）。
- `add.py` / `mul.py`：仅可交换表达式；非交换部分、Order 项、求值开关未覆盖。
- 打印器：仅上述节点；`sstr` 为 `StrPrinter` 语义，`srepr` 为 `ReprPrinter` 语义，
  `latex` 为 `LatexPrinter` 语义（当前节点切线见 `printing.latex` 条目）。
- `assumptions.py`：规则表（30 个 fact / 482 条 alpha / 37 条 beta / 480 条 prereq）
  由 `tools/gen_assumptions.py` 从 `assumptions_generated.py` 离线生成，不在运行时
  依赖 Python。`FactKB._tell` 在遇到冲突时保留先写入的值，不抛
  `InconsistentAssumptions`（本移植不建模三值冲突检测）。
- `assumptions.py`：`_ask` 的 prereq 展开顺序按规则表固定遍历，SymPy 用的是集合
  迭代顺序；两者得到的闭包相同，只是枚举次序不同。
- 数值节点（纯 Integer/Rational 构成的 Add/Mul/Pow）的符号由
  `src/core/numeric_sign.cpp` 的 128 位定点有理区间算术给出，而不是 SymPy 的
  `evalf(2)` + `pure_complex`：区间跨零、|指数| > 32、根次 > 16 时返回 Unknown。
  该区间算术现已扩展到 Exp1/Pi/exp/log（使用 mpf 双向舍入生成区间）。
- `pow._eval_is_extended_real` / `_eval_is_imaginary` 的 `arg(base)` 只解析本切片能
  精确命名的辐角（实数的 0/π、`±I`、以及它们的有理幂与乘积），其余仍返回 Unknown。
- `exprtools._monotonic_sign`（`is_monotonic` 相关事实）未移植：在无假设符号域内
  SymPy 对这些表达式一律返回 None，与当前行为等价。
- Symbol 仍不支持假设关键字（`Symbol("x", positive=True)`），因此带假设的符号域
  暂不可表达。
- `evalf.py`：覆盖内置节点（Integer / Rational / Float / ImaginaryUnit / Exp1 / Pi /
  Symbol / Add / Mul / Pow / exp / log）；`subs`、`quad`、`verbose` 未移植，`chop` 仅接受 bool；
  `n == 1 and isinstance(self, Number)` 特例未实现；其余函数类（sin、cos 等）的
  evalf 表项属于后续接口。
- 非有限值（Infinity / NaN 节点缺失处，以及 `zoo+zoo` / `zoo*0` 这类上游结果为
  `nan` 的分支）抛 `BaseCoreError`；`strict=True` 且精度不足时抛
  `PrecisionExhausted`。
- `Mul._eval_evalf` 结尾的 `rv.expand()` 按 `Expr.expand` 移植了数值版管线
  （multinomial → power_base → power_exp → mul 循环），指数超过 10000 时抛
  `BaseCoreError`；`as_real_imag` 的近似按扩展实数判定处理。
- `core.add` / `core.mul` 的展平按 SymPy `flatten` 的 work list（`seq.extend` /
  `seq.append`）队列顺序遍历，保证 Float 系数累加/累乘的舍入顺序一致；`core.power`
  的 `Add._eval_power` 覆盖数值纯复底数 `expt == -1` 的
  `_unevaluated_Mul(r - i*I, 1/(r**2 + i**2))` 分支（`q == 2` 的勾股化简仍留给
  `evalf_pow`）。
- `functions.elementary` 当前仅覆盖 `exp` / `log` / `Exp1` / `Pi` 切片：
  `trigonometric.py`、`hyperbolic.py`、`piecewise.py`、`complexes.py`、
  `miscellaneous.py`、`integers.py`、`_trigonometric_special.py` 与 `Function` /
  `Application` 基础设施尚未移植。`log(0)` 目前仍抛 `BaseCoreError`（尚未切到上游
  返回 `zoo` 的行为）；`exp` 的 Add 合并、Mul 中 `pi*I` 系数与单个 `log` 因子合并
  按上游 `eval` 路径实现，其余分支保持未求值；`log` 的复数代数化仅覆盖
  `r ± r*I`（`log(2+2*I)` 等）的 `atan_table` 特例，其他有理复数的辐角表待后续补齐。
- C ABI 新增 `sym_evalf(expr, n)`（等价于 `Expr.evalf(n)` 的默认参数）。
- C ABI 新增 `sym_exp1`、`sym_pi`、`sym_exp`、`sym_log`，以及既有接口对
  Exp1/Pi/exp/log 的打印、求值与假设支持。
- `functions.combinatorial` 当前是 factorials 切片：`factorial`、`subfactorial`、
  `factorial2`、`RisingFactorial`/`rf`、`FallingFactorial`/`ff`、`binomial`
  的构造规则、打印、C ABI 与假设处理器已接入；`numbers.py` 中的 `bernoulli`、
  `fibonacci`、`harmonic`、`partition` 等 combinatorics 数字函数尚未移植。
  切片边界：
  - `binomial` 在 `k.is_number` 但非整数的 gamma 比值分支保持未求值；
    `binomial(n, k)` 的 `n.is_number` 展开（含 `expand(basic=True)` 数值展开）已实现。
  - 非半整数有理数/浮点参数的 `factorial` evalf（gamma 乘积/递推）未实现；
    `factorial(1/2 + m)` 走 `sqrt(pi)` 精确系数路径。
  - 含 Float 参数的函数自动 evalf（`Function._new_` 的 Float auto-eval）未实现；
    `factorial2` 对非整数/负偶数抛 `BaseCoreError`（上游 ValueError 文案一致）。
  - `RisingFactorial`/`FallingFactorial` 整数阶绝对值超过 10000 抛
    `BaseCoreError("...: integer order is too large in this slice")`。
  - `zoo` 已作为 `ComplexInfinity` 单例接入 Add/Mul/Pow/evalf/假设/打印；
    `zoo+zoo`、`zoo*0` 上游为 `nan`，本切片抛 `BaseCoreError`；无穷/NaN 常量仍未实现。
  - 数值 `factorial`/`RisingFactorial`/`FallingFactorial` 的
    `extended_positive`/`extended_negative` 假设按上游 evalf(2) 语义补齐：
    有理 `factorial` 用 Gamma 区间符号，`rf`/`ff` 用 Gamma 比值符号；复数结果返回 None。
- C ABI 新增 `sym_zoo`、`sym_factorial`、`sym_subfactorial`、`sym_factorial2`、
  `sym_rising_factorial`、`sym_falling_factorial`、`sym_binomial`。
- `printing.latex` 当前是核心节点切线：覆盖已实现的 Integer/Rational/Float、Symbol、
  I/E/pi/zoo、Add/Mul/Pow、exp/log、factorial/subfactorial/factorial2/rf/ff/binomial、
  BooleanTrue/False/And/Or/Not/Xor/Implies/Equivalent/ITE，以及上游 `LatexPrinter`
  影响这些节点的设置（`mode`、`itex`、`fold_short_frac`、`fold_frac_powers`、
  `root_notation`、`ln_notation`、`mul_symbol`、`imaginary_unit`、
  `decimal_separator`、`parenthesize_super`、`full_prec`、`min`/`max`、
  `long_frac_ratio`、`symbol_names`、`disable_split_super_sub`、`order`）。
  切片边界：
  - `symbol_names` 在 C++ 中用 `std::map<std::string, std::string>` 按
    `Symbol.name()` 索引（上游是 `{Symbol: str}` 字典）；命中时直接输出原样 LaTeX。
  - `order="old"` 的 `_compare_pretty` 仅移植了有理数值比较 + `Basic.compare`
    排序，未完整移植上游 wildcard `p1*p2**p3` 规则；默认排序与 `order="none"`
    已逐字节比对通过。
  - `inv_trig_style`、`diff_operator`、`fold_func_brackets` 在设置结构中保留以保持
    参数表一致，但三角/反三角/导数等节点尚未移植，当前节点不触发这些分支。
  - 上游 `fraction(expr, exact=True)` 中 `Mul(..., evaluate=False)` 与
    `Pow(..., evaluate=False)` 的打印形状在打印器内部用 `Mul::from_canonical_args`
    / `Pow::from_canonical_args` 保留；公共表达式构造仍走规范化求值。
  - 通用 `_print_Function` 派发（函数类 `_print_<name>` 查表、三角/双曲/逆三角风格、
    `\operatorname` 函数名表）随三角函数等 Function 切片一起补齐；当前未识别的节点
    走 `_print_Basic` 的 `\operatorname{类名}\left(...\right)` 回退（如 ITE）。
  - C ABI 新增 `sym_latex(expr)`（默认 `LatexSettings`，等价于 `latex(expr)`）；
    其余设置通过 C++ `LatexSettings` 传入。
- `logic.boolalg` 当前是命题逻辑切片：`relational`（关系式/集合）、`evaluate=False`、
  `bool_map`、`simplify_univariate`、`binary_symbols` 尚未纳入；`simplify_logic` 的
  `deep` 参数保留签名但不影响结果（上游只作用于关系式）。`And`/`Or` 保留 `commutative=True`
  假设，`BooleanTrue/False` 等其余布尔节点无种子假设。
- `logic.boolalg` 的打印遵循上游 `StrPrinter`/`ReprPrinter`：`True`/`False`、`~x`、
  `&`/`|`/`^` 的优先级与括号规则、`Implies(x, y)`/`Equivalent(x, y)`/`ITE(x, y, z)`
  函数式打印；`Nand`/`Nor`/`Xnor`/`Exclusive` 无持久节点，构造时求值为 `Not(And/Or/Xor)`。
- `logic.boolalg` 的 C++ 接口中 `conjuncts`/`disjuncts` 以规范参数顺序返回 `vector`
  （上游为 `frozenset`），`to_int_repr` 返回 `vector<set<int>>`；`SOPform/POSform`
  通过 `BoolInput` 同时支持整数下标、位列表与 partial `{变量: 位}`；`truth_table` 返回
  `vector<TruthTableRow>`，保留上游 `xreplace` 的字面量结果类型差异
  （布尔函数为 `BooleanAtom`，整数算术为 `Integer`）。
- `logic.boolalg` 的 C ABI 覆盖布尔常量/节点构造、谓词、NNF/CNF/DNF/ANF 转换、
  `simplify_logic`、`conjuncts`/`disjuncts`、`gateinputcount`、`truth_table`、
  `term_to_integer`/`integer_to_term`、整数下标的 `sym_sop_form`/`sym_pos_form`、
  `sym_anf_form`/`sym_anf_coeffs` 与 `sym_bool_minterm`/`maxterm`/`monomial`；
  `BoolInput` 的位列表/partial 变体只保留 C++ 接口。
- `parsing.sympify` 当前切片：
  - 公共入口位于 `symcpp::parsing`，并在 `symcpp` 根命名空间导出
    `using parsing::parse_expr; using parsing::sympify;`。包含
    `ParseError`、`SympifyError`、12 个 `Transformation` 枚举（与上游顺序一致）、
    `standard_transformations()`（5 个）、`implicit_transformations()`（前 6 个，对应
    `transformations="implicit"`）、`all_transformations()`（12 个）、
    `transformation_name()`、`ParseOptions`、`SympifyOptions`，以及
    `parse_expr` / `sympify` 的字符串、`ExprPtr`、`const char*`、`double`、`bool`
    与整数模板重载。
  - 与上游一致的变换管线：字符串去 `\n` 仅发生在 `sympify`；`parse_expr` 默认
    standard 变换，`evaluate` 与 `local_dict` 可配置；`sympify` 支持
    `convert_xor=True`（默认）、`rational=True`、`local_dict`、`evaluate=True`。
    整数（含 `unsigned long long` 最大范围）、十六/八/二进制与下划线字面量、
    Float、`j/J` 虚数后缀、重复小数 `1.2[3]`、阶乘记号、`^` 转换、隐式乘法/函数应用、
    函数指数、等式转换与有理化按冻结源码移植。
  - 全局名表由 `tools/gen_parsing_globals.py` 用 AST 从冻结 `sympy/__init__.py`
    的 `__all__` 提取（924 个名字），并用 Python `unicodedata` 生成 31 个不拆分
    的希腊小写名，写入 `src/parsing/sympy_global_names.hpp`；运行时不依赖 Python。
  - 切片边界：
    - `evaluate=False`、自定义 `global_dict`、关键字参数、元组/列表/字典/属性访问、
      切片、比较与关系式运算符、条件表达式与赋值语句不支持，统一抛
      `ParseError`（字符串 `sympify` 包装为 `SympifyError`）。
    - `Lambda` 变换可改写记号，但 `Lambda` 求值未实现；`ConvertEqualsSigns` 可生成
      `Eq(...)` 调用，但关系式/`Eq` 求值未实现；未定义 `Function`、未移植的 SymPy
      可调用全局（如 `sin`、`max` 等，除非后续切片接入）与未实现的内置调用报
      `ParseError`。裸 `true`/`false` 解析为 `BooleanTrue`/`BooleanFalse`；
      布尔节点参数可传 Python 风格的 `True`/`False`。
    - Python `and`/`or` 采用 eager 求值并返回操作数（与 Python 的短路副作用/错误
      分支不同）；`not` 返回 Python bool 值，只可在布尔调用参数中使用；顶层
      Python bool 结果（如 `parse_expr("not x")`、顶层 `True`/`False`）或顶层字符串
      字面量因没有对应 `Expr` 节点而抛 `ParseError`。
    - `~` 对 Integer 为 Python 位运算 `-p-1`，其他节点为 `Not`；`&`/`|` 两侧均为
      Integer 时做补码位运算（任意宽度 `cpp_int`），否则构造 `And`/`Or`；`^` 仅在
      未启用 `ConvertXor` 时做整数异或或 `Xor`。`//`/`%` 仅支持整数并实现 Python
      的 floor/mod 语义，除零抛 `ParseError`；`/` 走 SymPy 除法。
    - 数字字面量拒绝前导零与非法下划线；有理字符串指数限制在 ±1,000,000 以防
      DoS；任意大整数通过 `cpp_int` 保持。`parse_expr` 不剥离顶层换行，括号内
      换行忽略；`sympify` 按上游剥离全部 `\n`（因此 `"x\ny"` 变为 `Symbol('xy')`）。
    - 字符串字面量支持单双引号、三引号、`r/u/b` 前缀与 Python 转义，`f` 前缀明确
      拒绝；`b` 前缀只产生解码后的字符串 token，不区分 Python `bytes` 类型。
    - `oo`/`nan`/`Infinity`/`NegativeInfinity`/`ComplexInfinity`/`NaN` 节点尚缺失，
      裸用或调用明确报 `ParseError`；`log(0)` 目前仍继承 `functions.elementary` 切片
      抛 `BaseCoreError` 的边界，上游 `log(zoo)`、`exp(Float)`、`log(Float)`、
      `sqrt(complex Float)` 等自动数值求值未接入，解析 golden 随机语料因此只覆盖
      已移植的符号/精确算术与函数构造。`Integer(Float)`、`Rational(Float)` 在本切片
      明确拒绝。
    - `split_symbols` 的 ASCII 数字聚合成 `Number`，Unicode 十进制数字暂不聚合；
      已知全局名/希腊小写名按生成表不拆分（如 `xI` 保持 `Symbol('xI')`）。
    - parser/变换/求值器带线程局部递归深度上限 512，极深括号、一元链与嵌套调用
      抛 `ParseError("parsing: maximum recursion depth exceeded ...")`；与其余切片
      相同，极深 `ExprPtr` 的析构仍受共享指针递归释放限制。
  - C ABI 新增 `sym_sympify(text)`、`sym_parse_expr(text)` 与
    `sym_parse_expr_ex(text, flags)`，flags 位 `SYM_PARSE_IMPLICIT`、
    `SYM_PARSE_CONVERT_XOR`、`SYM_PARSE_RATIONAL` 按此顺序追加对应变换；
    空指针/未知 flag 返回 `SYM_ERR_INVALID_ARGUMENT`，解析失败返回
    `SYM_ERR_DOMAIN`。

- `ntheory` 当前切片（`sympy/ntheory/` 基础模块 + moved combinatorial numbers）：
  - 覆盖入口：`is_square`/`mr`/`isprime`/`is_mersenne_prime`；
    `prime`/`primepi`/`nextprime`/`prevprime`/`primerange`/`primorial`/
    `composite`/`compositepi`；`factorint`/`primefactors`/`divisors`/
    `proper_divisors`/`divisor_count`/`proper_divisor_count`/`divisor_sigma`/
    `multiplicity`/`multiplicity_in_factorial`/`totient`/`reduced_totient`/
    `primenu`/`primeomega`/`mobius`/`core`/`is_perfect`/`is_abundant`/
    `is_deficient`/`is_amicable`/`is_carmichael`/`abundance`/`dra`/`drm`；
    `symmetric_residue`/`crt`/`solve_congruence`；`n_order`/`primitive_root`/
    `is_primitive_root`/`legendre_symbol`/`jacobi_symbol`/`quadratic_residues`/
    `is_quad_residue`/`sqrt_mod`/`sqrt_mod_iter`；`digits`/`count_digits`/
    `is_palindromic`。
  - 所有公共整数接口使用 `long long`，内部大整数仅用 Boost `cpp_int`；公共头不暴露
    Boost。超出 64 位范围时抛 `BaseCoreError`（例如 `primorial`、`factorint` 的
    `LLONG_MIN` 等极端输入、素数表超上限）。`factorint` 返回 `std::map`，键按升序
    规范化（负数含 `-1` 键；`0 -> {0:1}`、`1 -> {}`），与 Python dict 的插入顺序
    语义不同但查询结果等价。
  - `tests/golden/gen_ntheory.py` 与 `tests/golden/ntheory_runner.cpp` 覆盖 golden
    607 条（curated + `--random 20`，默认 `--random 30`、seed `20261227`）；
    `tests/ntheory/ntheory_api_test.cpp` 覆盖 106 条 API/异常检查。
  - 未纳入本切片的高级模块：`ecm`、`qs`/`qs_factor`、`elliptic_curve.py`、
    `continued_fraction`、`partitions_`/`npartitions`、`egyptian_fraction`、
    `bbp_pi`、`multinomial`（`binomial_coefficients` 等）、`is_gaussian_prime`、
    `nthroot_mod`/`is_nthpow_residue`、`discrete_log`、`quadratic_congruence`/
    `polynomial_congruence`、公共 `perfect_power`/`pollard_rho`/`pollard_pm1`、
    `factorrat`/`mersenne_prime_exponent`/`cycle_length`/`randprime`/`Sieve`/
    `sieve`/`factor_cache`、`smoothness`。
  - 已知边界：素数筛缓存上限 `kSieveLimit = 20000000`，`prime`/`primepi` 超过该
    上限抛 `BaseCoreError`；`composite` 顺序扫描上限 5,000,000；`primerange`
    需要显式有限上界；`primorial` 结果必须能装入 `long long`；`isprime` 对
    signed 64 位使用确定性 7 基数 Miller-Rabin；`factorint` 先试除到 1000，再用
    确定性 Pollard Rho（`c=1..1999`、每轮迭代上限 200000），极端困难半素数可能
    在迭代上限内未分解而抛 `BaseCoreError`；`is_perfect` 只按偶数完美数公式判定，
    奇数完美数在切片值域内返回 false。
  - `symmetric_residue` 复刻 Python `%` 与 `a <= m//2` 的 tie 规则（支持负模数）；
    `crt`/`solve_congruence` 支持负模数并按上游探针复刻合并模数符号规则；
    `crt(..., check=false)` 保留参数，但非互素时也走通用合并路径（不保证复刻
    SymPy unchecked `gf_crt` 的未定义行为）；`solve_congruence` 空输入在 C++ 抛
    `BaseCoreError`（SymPy 空迭代器无定义结果）。
  - `sqrt_mod` 保留上游按因子顺序迭代后的选择规则（不保证最小非负根，例如
    `sqrt_mod(4, 12) == 4`）；公开 `sqrt_mod_iter` 返回排序去重后的全部根（上游
    为生成器顺序）；`sqrt_mod`/`primitive_root` 以 bool 返回是否存在（对应 SymPy
    返回 `None`）；`drm` 严格复刻上游 `while n > b` 行为（因此 `drm(10, 10) == 10`）；
    `count_digits` 保留首次出现顺序。
  - C ABI 新增 `sym_ntheory_*` 整数接口（见 `symcpp.h`）：数值接口返回 `long long`，
    失败返回 0/-1 并设置 `sym_last_status()`；布尔接口返回 1/0/-1；可选结果接口
    `sym_ntheory_primitive_root`/`sym_ntheory_sqrt_mod` 返回 1（找到）、0（无解）、
    -1（错误）；数组接口传入 `out`/`capacity`，返回总元素数并填充前
    `min(capacity, count)` 项，`capacity == 0` 可查询数量；`factorint` 使用
    prime/exponent 双数组；C ABI 的 `sym_ntheory_digits` 不暴露带最小位数的重载。
- `polys.domains` 当前切片（`sympy.polys.domains` 基础域与错误类型）：
  - 公共类型：`Domain`/`TypedDomain<Er>`/`Ring<Er>`/`Field<Er>`、`DomainElement`、
    `SimpleDomain`/`CharacteristicZero`/`ConjugateDomain`/`CompositeDomain` 标记与
    基础类、`PythonRational`、`IntegerRing`（`ZZ`）、`RationalField`（`QQ`）以及
    `symcpp::polys::polyerrors.hpp` 中的 `BasePolynomialError`/`ExactQuotientFailed`/
    `CoercionFailed`/`NotInvertible`/`NotReversible`/`DomainError`/
    `UnificationFailed` 等异常；根命名空间提供 `symcpp::ZZ`/`symcpp::QQ` 别名。
  - `ZZ` 元素是 signed 64 位 `long long`，`QQ` 元素是归一化 `PythonRational`
    （分子分母均为 signed 64 位、分母 > 0、gcd=1）。与冻结 SymPy 一致：整数除法
    采用 Python 向下取整 `//` 与按除数符号取余 `%`；`gcd`/`lcm` 非负；`gcdex`
    返回 `(s, t, g)` 且满足 `a*s + b*t == g`（复刻 `sympy.external.ntheory.gcdext`
    的零值与符号规则）；`QQ.gcd/lcm/gcdex` 复刻 Field 的清分母算法；`ZZ.sqrt` 为
    floor isqrt，`ZZ.exsqrt`/`QQ.exsqrt` 非完全平方返回 false（对应 SymPy `None`）；
    `canonical_unit` 负数返回 -1、其余返回 1；`ZZ.from_sympy` 接受 Integer、分母为
    1 的 Rational 与可精确表示整数的 Float，`QQ.from_sympy` 接受 Rational（含
    Integer）并由 Float 的 mpf 精确二进制值转有理数。
  - 存储边界：超出 signed 64 位范围（含 `LLONG_MIN` 取负/绝对值、加减乘、`pow`
    溢出、`lcm` 溢出、`factorial(21)`、QQ 运算/幂溢出、分子分母不匹配 64 位）抛
    `BaseCoreError`；非精确整除抛 `ExactQuotientFailed`（文案与上游一致，如
    `"2 does not divide 5 in ZZ"`）；零因子/不可逆元素抛相应多项式异常。与上游
    任意精度不同，本切片不会自动升格到大整数：例如 `ZZ.gcd(LLONG_MIN, 0)` 抛
    `BaseCoreError`；QQ `Float` 值超出 64 位分子分母范围同样抛 `BaseCoreError`。
  - `ZZ.pow` 只接受非负指数（SymPy 对负指数会得到 Python float，不属于域元素），
    负指数抛 `DomainError`；`QQ.sqrt` 未实现（上游同样未实现；请用 `QQ.exsqrt`），
    抛 `DomainError`；`Float` 非有限值未接入（Infinity/NaN 尚未移植），非有限输入
    抛 `CoercionFailed` 或 `BaseCoreError`。
  - 明确列为后续切片的域：有限域 `GF`/`FF`、实数/复数域 `RR`/`CC`、代数数域
    `AlgebraicField`/`CyclotomicField`、高斯域 `ZZ_I`/`QQ_I`、多项式环/分式域
    `PolynomialRing`/`FractionField`、符号域 `EX`/`EXRAW`、`inject`/`poly_ring`/
    `frac_field`/`old_poly_ring` 等复合构造。`Domain` 已预留对应标志位并默认 false，
    `CompositeDomain` 仅提供基础抽象接口，`unify` 当前只支持 ZZ/QQ。
  - `tests/golden/gen_domains.py` 与 `tests/golden/domains_runner.cpp` 覆盖 golden
    488 条；`tests/polys/domains_api_test.cpp` 覆盖 150 条 API/异常检查。云电脑
    普通构建 CTest 24/24、ASan/UBSan 构建同样需通过；构建缓存与 `__pycache__`
    在提交前清理。
  - C ABI 新增 `sym_domain_*`（84 个声明，见 `symcpp.h`）：`sym_domain_t` 为库持有
    的 ZZ/QQ 单例句柄；元数据/标志查询返回 1/0/-1；`sym_domain_zz_*` 与
    `sym_domain_qq_*` 覆盖算术、除法、`gcdex`、平方根、符号谓词与表达式转换；
    QQ 使用 `sym_poly_qq_t{numerator, denominator}` 归一化对；转换接口
    （`*_from_expr`、`*_convert_from_*`）返回 1 成功、0 CoercionFailed、-1 错误；
    数值接口失败返回 0 并设置 `sym_last_status()`；结构体/指针参数为空返回
    `SYM_ERR_INVALID_ARGUMENT`。

- 鲁棒性边界（云电脑攻击型数据加固）：
  - `sstr`/`srepr`/`latex`、假设查询与 `evalf` 都带线程局部递归深度上限 512；
    超过时抛 `BaseCoreError("... maximum recursion depth exceeded")`（C ABI 映射为
    `SYM_ERR_DOMAIN`），避免极端嵌套输入直接栈溢出。极深表达式（如 10 万层）
    在 `std::shared_ptr` 递归析构阶段仍可能耗尽栈，这是当前 `ExprPtr` 表示的已知限制。
  - `latex` 的 `translate()` 改为迭代剥离修饰符并一次拼接前后缀，10 万个 `norm`
    修饰符的符号可从秒级超时/栈溢出降为线性时间；修饰符匹配顺序与输出形状不变。
  - `split_super_sub` 的数字/字母判定改为 UTF-8 解码 + `src/printing/unicode_classes.hpp`
    区间表（`tools/gen_unicode_classes.py` 按 Python `re.UNICODE` 生成：当前 64 个
    `\d` 区间、709 个 `[^\W\d_]` 区间）；非法 UTF-8 字节按非字母非数字处理。
    与冻结 SymPy 在 1627 个对抗符号名上逐字符一致（含阿拉伯-印度数字、全角数字、
    上标数字、emoji、组合字符、修饰符链）。
  - `mpf_pow_int` / `normalize_impl` / `from_str` 的指数运算带溢出检查，超范围抛
    `BaseCoreError("mpf: exponent overflow")` 或 `Float: decimal exponent out of range`；
    `Float("1e-1500")` 等大负指数打印不再在 `to_digits_exp10` 对负指数调用
    `msb()` 抛 Boost 异常。`Float("1e999999999999999999999999999")` 等不再返回错误的
    `1.0` 或触发有符号溢出 UB，而是明确报域错误（`Mpf.exp` 为 64 位，当前切片不
    支持 SymPy 的任意大 Python 整数指数）。
  - C ABI 的 `collect_expr_args` / `collect_and_call` 在 `nargs` 过大导致
    `std::length_error` 或 `std::bad_alloc` 时返回 `NULL` 并设置
    `SYM_ERR_INVALID_ARGUMENT` / `SYM_ERR_OUT_OF_MEMORY`，异常不再越过 `extern "C"`
    边界；`term_to_integer` 超过 `long long` 范围时抛 `BaseCoreError`
    （`sym_term_to_integer` 返回 `-1` + `SYM_ERR_DOMAIN`），不再触发有符号溢出 UB。
  - 安全提醒：`Symbol.name()`、`symbol_names`、自定义 `mul_symbol`/`imaginary_unit`
    等原样进入 LaTeX 输出，与 SymPy 一致，不做 TeX 转义；对不可信输入调用方应在
    编译 LaTeX 前自行转义或过滤（存在 TeX 注入/文件读取/命令执行风险）。
  - 资源复杂度：超大规模 `Add`/`Mul` 以及 `long_frac_ratio` 扫描仍可能呈二次复杂度，
    属于与上游同类的算法级 DoS 面，当前未设全局资源配额。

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
python tests/golden/gen_evalf.py              # 重新生成 golden_evalf.tsv（curated）
python tests/golden/gen_evalf.py --random 300 --seed 20261227  # 追加 300 条随机差分
python tests/golden/gen_boolalg.py --random 300 --seed 20261227  # 生成 golden_boolalg.tsv（curated + 随机差分）
python tests/golden/gen_elementary.py --random 120 --seed 20261227  # 生成 golden_elementary*.tsv（str/srepr、assumptions、evalf）
python tests/golden/gen_combinatorial.py --random 260 --seed 20261227  # 生成 golden_combinatorial*.tsv（str/srepr、assumptions、evalf）
python tests/golden/gen_latex.py --random 260 --bool-random 100 --seed 20261227  # 生成 golden_latex*.tsv（默认设置 + 设置矩阵）
python tests/golden/gen_parsing.py --random 320 --seed 20261227  # 生成 golden_parsing.tsv（curated + 随机差分；默认模式/隐式/全部变换）
python tests/golden/gen_ntheory.py --random 20 --seed 20261227  # 生成 golden_ntheory.tsv（curated + 随机差分）
python tests/golden/gen_domains.py           # 生成 golden_domains.tsv（curated ZZ/QQ/PythonRational 差分）
python tests/golden/differential.py          # 随机差分：多组 seed × N 条 recipe
python tools/gen_parsing_globals.py          # 重新生成 src/parsing/sympy_global_names.hpp（SymPy __all__ + 希腊名表）
python tools/gen_unicode_classes.py          # 重新生成 src/printing/unicode_classes.hpp（Py3 re.UNICODE 表）
```