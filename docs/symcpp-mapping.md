# SymC++ 模块对应表（SymPy → C++）

上游冻结基准：`Cream-CN/symcpp` master `0e98924aa6e5aee612cbe94dcce0f2af10583a86`
（与上游 `sympy/sympy` 同一提交）。C++ 代码直接照该提交的 Python 源码逐模块改写；
类名、函数名、目录层次、规范化规则与打印规则保持一一对应。
最近一次上游同步评估：2027-01-02 检查到 `sympy/sympy` `59a0426eac5f03860db0bdd5ca8f6cfc265a1269`
（自基准起 58 个提交、78 个改动文件），逐类结论见“第 15 批”；黄金用例生成器仍绑定
冻结参考树 `0e98924`，本批未产生需要更新的黄金用例。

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
| `sympy/core/exprtools.py`（`Factors`/`gcd_terms`/`factor_terms` 切片） | `include/symcpp/core/exprtools.hpp`（`gcd_terms`、`factor_terms`）；`Factors` 保持内部头 | `src/core/exprtools.cpp`、`src/core/exprtools_factors.cpp`、`src/core/exprtools_factors.hpp` | 切片完成（`gcd_terms`、`factor_terms` 及内部 `Factors`/`Term`/`decompose_power`/`as_content_primitive`；`Factors` 构造、`from_map`、`as_expr`/`mul`/`div`/`quo`/`rem`/`normal`/`pow`/`gcd`/`lcm`、`as_base_exp`/`as_coeff_Add`/`extract_additively`/`_keep_coeff`） |
| `sympy/core/add.py` | `include/symcpp/core/add.hpp` | `src/core/add.cpp` | 切片完成 |
| `sympy/core/mul.py` | `include/symcpp/core/mul.hpp` | `src/core/mul.cpp` | 切片完成（含有理幂合并、`Exp.as_base_exp()` 参与的 `exp` 因子指数收集） |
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
| `sympy/polys/polytools.py`（首切片）、`sympy/polys/{polyutils,polyoptions,polyclasses,densearith,euclidtools,densetools,sqfreetools}.py`（所需子集） | `include/symcpp/polys/polytools.hpp` | `src/polys/polytools.cpp` | 切片完成（稀疏多变量 `Poly` over ZZ/QQ、`PolyOrExpr`/`poly()`、算术、递归 DMP 除法律、`gcd`/`lcm`/`cofactors`、`content`/`primitive`/`monic`、`diff`/`eval`、`homogenize`、`sqf_part`/`is_sqf`、单变量 `resultant`/`discriminant`；公共头无 Boost） |
| `sympy/utilities/{iterables,memoization,timeutils}.py`（含异构容器） | `include/symcpp/utilities/{iterables,numbering,memoization,timeutils,exceptions,utilities,py_container}.hpp` | `src/utilities/{timeutils,iterables,py_container}.cpp`（其余为 C++14 模板头） | 边界补齐完成（`iterables` 序列/图/整数分区/多重集组合工具、`reshape` 与 `flatten_levels`、`numbered_symbols`、`capture`、`recurrence_memo`/`assoc_recurrence_memo`、`timed`/`timethis`；`PyValue` 自研异构嵌套容器并接入 `flatten`/`unflatten`/`reshape`/`is_palindromic`；无 Boost） |
| `sympy/sets/sets.py` 及 `sympy/sets/handlers/{union,intersection,issubset}.py`（集合首切片） | `include/symcpp/sets/sets.hpp` | `src/sets/sets.cpp` | 切片完成（`FiniteSet`、有限实数端点 `Interval`、`Union`/`Intersection`/`Complement`、`SymmetricDifference`、`EmptySet`/`UniversalSet` 单例；三值成员/子集/真子集/超集/真超集/互斥/为空/有限集查询；`str`/`srepr`/`latex` 打印与解析器构造；无 `Infinity`/`Reals`/`Range`/`ImageSet`/`ProductSet`） |
| `sympy/simplify/{powsimp,radsimp,simplify}.py`（化简切片） | `include/symcpp/simplify/{powsimp,radsimp,simplify}.hpp` | `src/simplify/{powsimp,radsimp,simplify}.cpp` | 当前核心可表示范围完成（`powsimp` 的 `combine='all'/'exp'/'base'`、`deep`、`force` 与有理幂 Mul 底数重组；`powdenest` 默认/`force` 路径、exp-log 去嵌套、嵌套幂与整数完美幂底数去嵌套；`fraction`/`numer`/`denom` 含 `exact`；`fraction_expand`/`numer_expand`/`denom_expand` 与 `expand_*` 别名；`collect`（`exact=False/True/None`、`collect_dict` 与 `func` 回调）与 `rcollect`；`collect_const`（含自动/显式因子目标、`Numbers=False`、`Factors` 因子映射与未求值负号分组）；`clear_coefficients`；`logcombine`/`inversecombine`/`signsimp`；`gcd_terms`/`factor_terms`；`radsimp(expr, symbolic, max_terms)` 主流程；`count_ops` 与 `simplify(expr, options)` 主流程以及组合函数比值约简；`trigsimp`/`ratsimp`/`sqrtdenest`/`posify`/`nsimplify` 通用路径等依赖缺失核心节点的部分见边界） |
| `sympy/matrices/{exceptions,matrixbase,repmatrix,dense,determinant,inverse,utilities,eigen}.py`（显式稠密矩阵 basic + det/inverse + eigen） | `include/symcpp/matrices/{exceptions,matrices}.hpp` | `src/matrices/matrices.cpp`；`src/printing/{str,repr,latex}.cpp` 增加 `Matrix` 打印重载 | 切片完成（`Matrix`/`MutableDenseMatrix` 独立类；构造/形状/负索引/赋值、`row`/`col`/`extract`/`reshape`/`transpose`/`T`、`applyfunc`、`trace`、`multiply_elementwise`、整数幂含负数幂（递归 dotprodsimp 展开及有理分式约简）、`same_shape_and_entries`/`equals`/`is_zero_matrix`、加减矩阵乘标量左右乘除；`det`（0×0..3×3 硬编码公式 + 4×4 以上 Bareiss 分数自由消元，`bareis`/`det_lu` 别名及方法名校验）、`adjugate`/`cofactor_matrix`/`cofactor`/`minor`/`minor_submatrix`、`inv`/`inverse_ADJ`；`charpoly_expr`（精确有理矩阵 Faddeev-LeVerrier、1×1/2×2 符号 trace/det 公式）、`eigenvals`/`eigenvects`（有理根定理 + 至多一个不可约二次因子、有理数域或二次扩域上的精确零空间）、`is_diagonalizable`、`diagonalize(reals_only)`；`sstr` 多行右对齐（Float 元素按嵌套 print level 去尾零）、`srepr` `MutableDenseMatrix(...)`、`latex` 矩阵环境；相关边界见下方说明）
| `sympy/solvers/{solvers,inequalities}.py`、`sympy/solvers/ode/`（首切片） | `include/symcpp/solvers/solvers.hpp` | `src/solvers/solvers.cpp` | 切片完成（单方程 `solve`（线性/符号系数/分式增根剔除/Q 多项式/简单 `sqrt`/`exp`/`log` 反演/自动符号推断）、线性方程组 `solve(eqs, syms)`（高斯消元，唯一解与不相容判定）、单变量有理函数不等式 `solve_univariate_inequality` 与 `reduce_inequalities`（返回核心 sets 集合）、一阶 ODE `dsolve(rhs, x, y)`（RHS 形式，积分/齐次线性/常系数线性仿射）；方程组/不等式/ODE 其余能力见边界）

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
  `seq.append`）队列顺序遍历，保证 Float 系数累加/累乘的舍入顺序一致；`exp`
  因子按上游 `ExpBase.as_base_exp()` 以 `(exp(1), arg)` 进入 `Mul` 的指数收集，
  因而构造时即等价于 SymPy 的 `exp(-x)*exp(x) -> 1`、`exp(x)*exp(x) ->
  exp(2*x)`，而 `exp(x)*exp(y)` 仍保持乘积（不同指数项不合并）；`core.power`
  的 `Add._eval_power` 覆盖数值纯复底数 `expt == -1` 的
  `_unevaluated_Mul(r - i*I, 1/(r**2 + i**2))` 分支（`q == 2` 的勾股化简仍留给
  `evalf_pow`）。
- `functions.elementary` 当前仅覆盖 `exp` / `log` / `Exp1` / `Pi` 切片：
  `trigonometric.py`、`hyperbolic.py`、`piecewise.py`、`complexes.py`、
  `miscellaneous.py`、`integers.py`、`_trigonometric_special.py` 与 `Function` /
  `Application` 基础设施尚未移植。`log(0)` 与 `log(zoo)` 对齐上游返回 `zoo`
  （核心无 `NaN` 节点，`exp(zoo)` 抛 `BaseCoreError`）；`exp` 的 Add 合并、Mul 中 `pi*I` 系数与单个 `log` 因子合并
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
  假设，`BooleanTrue/False` 等其余布尔节点无种子假设。上游 `59a0426` 已把 `bool_map`
  重写为结构匹配 + ANF/连通分量 + `_matrix_match` 算法（新增 `force` 参数，>8 变量非
  `force` 报错，拒绝 Relational），本批评估记录于第 15 批；当前切片仍不包含 `bool_map`，
  后续新增该切片时按新算法实现并配独立回归测试（冻结 `0e98924` 的旧 `bool_map` 行为
  已不适用，不能直接生成新黄金）。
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
  `BoolInput` 的位列表/partial 变体只保留 C++ 接口。边界加固：位列表/展开项长度
  超过 `variables.size()` 时 `convert_to_vars_sop/pos/anf` 抛
  `BaseCoreError("tuple index out of range")`（对齐 Python `IndexError`，杜绝
  `std::vector::operator[]` 越界读）；Quine-McCluskey 的 `check_pair`/`rem_redundancy`
  显式拒绝不同位宽行配对并校验行宽一致；`ANFform` 对 `n_vars >= 63` 直接按上游
  消息格式抛 `BaseCoreError`（避免 `size_t` 移位 `1 << n_vars` 溢出 UB）。
  切片资源预算：真值表/组合枚举变量数上限 16（`all_product_bits`、partial 非指定变量
  展开、`truth_table`、`POSform` 全集枚举、`get_truthtable` 与 `simplify_logic`
  的 `table_vars` 上限均为 16，超限抛 `BaseCoreError`）；显式位列表 `SOPform`
  不走 `2^n` 枚举，`variables.size() > 16` 仍可按位宽正常计算（位宽上限 65,536，
  输入项列表单项上限 4,096 项，`simplified_pairs` 项数上限 16,384 项，支配矩阵
  规模上限 16M 格）；`ANFform` 变量数上限 16；`integer_to_term` 的 `bits` 上限
  1,000,000（负数 `bits` 仍按 `ibin` 上游语义抛错）。注意 `POSform` 在 `minterms`
  为空时返回 `False`，与冻结上游 `if not minterms: return false` 完全一致（保留上游语义）。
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
      DoS。为与 Python 3.12 `sys.get_int_max_str_digits() == 4300` 对齐并防止
      O(d²) 十进制转换 DoS，十进制整数字面量（`parse_int_literal_cpp`、
      `Integer::make_str` 十进制串）与 `Rational` 十进制字符串的十进制数字位数
      上限为 **4,300**（下划线剥离后、前导零计数），超限抛 `ParseError`/`BaseCoreError`；
      非十进制 `0x`/`0b`/`0o` 字面量不受 4,300 位限制，采用分治合并（`parse_cpp_int_base_rec`
      + `pow_base_cpp`）避免 O(N²) 逐位左移。`parse_expr`/`sympify` 输入字符串总长度
      上限 **4,000,000** 字节（超限抛 `ParseError`）。`Float` 十进制构造的尾数位数切片上限
      1,000,000 位（内部用分治十进制转大整数 + 位长估计 `msb+log10(2)` 精确校正位数，
      不再将大整数 `convert_to<std::string>()` 做 O(dps²) 十进制展开），`Float` `dps`
      限 `1..1,000,000`、`precision`（二进制精度）限 `1..10,000,000`、十进制指数
      `exp10` 绝对值限 `1,000,000`。`parse_expr` 不剥离顶层换行，括号内
      换行忽略；`sympify` 按上游剥离全部 `\n`（因此 `"x\ny"` 变为 `Symbol('xy')`）。
    - 字符串字面量支持单双引号、三引号、`r/u/b` 前缀与 Python 转义，`f` 前缀明确
      拒绝；`b` 前缀只产生解码后的字符串 token，不区分 Python `bytes` 类型。
    - `oo`/`nan`/`Infinity`/`NegativeInfinity`/`ComplexInfinity`/`NaN` 节点尚缺失，
      裸用或调用明确报 `ParseError`；`log(0)` 与 `log(zoo)` 直接求值为 `zoo()`（在
      `limit` 中因无 `Infinity/-oo` 节点、发散极限仍由 `limits` 切片抛 `LimitError`），
      `exp(zoo)` 抛 `BaseCoreError`；上游 `exp(Float)`、`log(Float)`、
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
    上限抛 `BaseCoreError`；`composite` 顺序扫描上限 5,000,000；`nextprime` 的
    `ith` 扫描上限为 100,000（`ith <= 0` 仍按上游语义抛 `BaseCoreError`，超出
    扫描上限亦抛 `BaseCoreError`）；`primerange`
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

- `polys.polytools` 当前切片（`sympy.polys.polytools` 首切片，稀疏多变量多项式）：
  - 公共类型：`Poly`（值语义，内部 `std::shared_ptr<PolyData>` 共享不可变数据，
    `PolyData`/`PolyAccess` 仅在实现中定义，公共头不暴露 Boost）、`PolyOrExpr`
    （`eval` 的 Poly/Expr 双重返回，对应上游 `Poly.count_roots` 之外的
    `Poly.eval` 行为）、`poly()` 包装函数；异常复用
    `sympy/polys/polyerrors.py` 的 `ExactQuotientFailed`/`DomainError`/
    `OperationNotSupported`/`MultivariatePolynomialError`/`GeneratorsNeeded`/
    `GeneratorsError`/`OptionError`/`CoercionFailed`/`PolynomialError`。
  - 存储与域：支持 `ZZ`/`QQ`（字符串别名 `Z`/`Q`，空串自动按系数是否为整数
    选择）；系数内部统一为 64 位 `PythonRational`，公开 Expr 出入口用
    `Integer`/`Rational`；按 `gens` 顺序的指数向量存储稀疏项，项序为 lex
    降序（即上游 DMP 默认字典表示）。`from_expr` 接受
    `Integer/Rational/Symbol/Add/Mul/Pow` 组成的表达式，其中幂必须是非负整数
    指数；解析阶段直接在项图上做分配乘法和幂展开，不先构造展开后的 Expr。
    空 `gens` 时按上游 `_parse_expr` 的符号排序自动收集：`x,y,z` 优先，随后
    `p..w`，再 `a..o`；显式重复/空生成元、缺失生成元、非生成元符号、负幂、
    符号幂、无效域字符串分别抛出对应异常。`from_dict` 要求非空 `gens`、指数
    向量长度匹配且非负，重复键覆盖合并；`from_expr`/`from_dict` 的显式 `ZZ`
    遇分数系数抛 `CoercionFailed`（消息 `expected an integer, got 1/2`）。
  - `Poly` 打印复刻 `StrPrinter._print_Poly`：系数在前（`1/2*x + 1`）而非
    核心 `sstr` 的 `x/2 + 1`，单项式按生成元顺序拼接（如 `Poly(x*y+y,y,x)`
    输出 `Poly(y*x + y, y, x, domain='ZZ')`），零多项式输出
    `Poly(0, x, domain='ZZ')`。`eq`/`operator==`/`!=` 比较 `gens`、`domain`
    与项表；`eq(Expr)` 尝试按当前 gens/domain 重新构造再比较；`hash()` 对
    domain/gens/项表做确定性混合。
  - 项视图精确复刻上游零多项式特例：`terms()`/`coeffs()`/`monoms()`/`all_*`
    在零多项式上返回单项零项 `[((0,..), 0)]`/`[0]`/`[(0,..)]`，但
    `as_dict()` 为空、`length() == 0`；`degree()` 返回 -1（对应 `-oo`），
    `total_degree() == 0`，`degree_list()` 为全 -1，`LC()/TC() == 0`，
    `LM()` 为零向量，`homogeneous_order()` 以 `bool + out` 返回并区分
    `None`（非齐次）与 `-oo`（零多项式，out == -1）；`is_monic/is_primitive`
    对零为 false，`is_ground/is_linear/is_quadratic/is_monomial/is_homogeneous/
    is_sqf` 对零为 true。`is_linear` 判 `total_degree <= 1`、`is_quadratic`
    判 `total_degree <= 2`；`TC()` 是零单项式 `(0,...,0)` 的系数（缺失为 0）。
  - 算术与域提升：`add/sub/mul/neg/abs/sqr/pow`、`add_ground/sub_ground/
    mul_ground`；两侧 `gens` 不同时按自动生成元顺序取并集并嵌入；`ZZ` 与 `QQ`
    混合提升为 `QQ`，ground 运算遇分数系数提升为 `QQ`；`pow(n<0)` 抛
    `DomainError`（上游负幂会落入有理函数，本切片不支持）。
  - 除法：`div/rem/quo/exquo` 走与上游 `dmp_rr_div`/`dmp_ff_div` 同构的递归
    主变量除法（每层首项系数作为剩余变量的多项式做递归除法，余式非零时停止），
    因此多元结果与普通稀疏单项除法不同：例如
    `(x**2*y + x*y**2 + y) / (x*y + 1)` 得 `q=x`、`r=x*y**2 - x + y`（而非
    `q=x+y`）。`auto=true` 且域为 `ZZ` 时按上游 `Poly.div/rem/quo/exquo`
    的回退规则：`div` 仅当商和余式都能退回 `ZZ` 才返回 `ZZ` 对，否则两者都退
    回 `QQ`；`rem` 只看余式能否退回 `ZZ`；`quo`/`exquo` 只看商。零除抛
    `DomainError("polynomial division")`；`exquo` 非整除抛
    `ExactQuotientFailed`，消息为 `"<g> does not divide <f>"`。
  - `gcd/lcm/cofactors`：当前切片只支持单变量（多元非零输入抛
    `OperationNotSupported`；零多项式参与时 `gcd` 在多元场景也可返回规范化后的
    另一个操作数，`lcm` 有零即零）。非零 `ZZ`：`gcd` 为内容 gcd 乘本原部分并
    取正首项，`lcm` 取正首项；`QQ`：结果均 monic。零输入细节：`ZZ` 的 `0` 与
    `g` 的 gcd 保留 `g` 的内容并在首项为负时取反（`gcd(0, 2*x-2)=2*x-2`），
    `QQ` 的零与 `g` 的 gcd 为 `g.monic()`；`cofactors` 返回 `(cff, cfg)`，零
    情形按 `h = gcd(f,g)`、`cff = f/h`、`cfg = g/h` 计算（如
    `cofactors(0, 2*x-2)` 在 `QQ` 下为 `(0, 2)`）。
  - 规范化：`content` 对 `ZZ` 取系数绝对值的 gcd，对 `QQ` 取分子绝对值 gcd
    除以分母 lcm；`primitive` 返回 `(content, f/content)`，保留原始首项符号，
    零多项式返回 `(0, 0)`；`monic(auto=true)` 在 `ZZ` 先升到 `QQ` 再除 LC，
    `monic(auto=false)` 在 `ZZ` 下要求 LC 整除全部系数，否则抛
    `ExactQuotientFailed`；零多项式 `monic(true)` 在 `ZZ` 返回 `QQ` 零、
    `monic(false)` 保持 `QQ` 零；`primitive` 后 `is_primitive` 与上游一致按
    内容是否为 1 判定。
  - 微积分/代入/齐次化/平方自由/结式：`diff()` 默认对第 0 生成元求一阶导，
    `diff(gen, times)` 支持生成元索引或名称；上游 Python 的
    `f.diff(x, 2)` 会把 `2` 当作第二个生成元，本 C++ 接口显式用
    `times` 参数，golden 生成器用 `diff((x, 2))` 对齐语义。`eval(gen, value,
    auto)` 部分代入返回 `Poly`（去掉该生成元），全部代入返回 `Expr`；`ZZ` 遇
    分数代值在 `auto=true` 时提升为 `QQ`，`auto=false` 抛
    `DomainError("Cannot evaluate at 1/2 in ZZ")`。`homogenize(s)` 在 `s` 不在
    gens 时追加生成元并按总次数补幂；`s` 已在 gens 时直接改该生成元指数并
    **按字典键覆盖**（复刻上游 `DOM.homogenize` 的 dict 碰撞行为，例如
    `Poly(x**2+1,x).homogenize(x) == Poly(x**2,x)`）。`sqf_part` 对非零单变量
    按 `gcd(f, f')` 取平方自由部分（`ZZ` 取本原部分，`QQ` 取 monic），常量
    得 1，零得零；`is_sqf` 对零/常量/单项式直接 true（包括多元单项式），其余
    非零多元抛 `OperationNotSupported`。`resultant` 单变量 Sylvester 行列式，
    任一为零得 0、两常量得 1；`discriminant` 单变量公式
    `(-1)^(n(n-1)/2) * Res(f,f')/LC(f)`，零/常量得 0、线性得 1；多元分别抛
    `MultivariatePolynomialError`。
  - 明确未纳入本切片的 `polytools` 能力：复合多项式环域（如 `ZZ[y]`）及任意
    `gens` 之外符号作系数、`Float`/`RR`/`CC`/有限域/模数/代数扩张域、`factor`/
    `factor_list`/`cancel`/`apart`/`GroebnerBasis`/根隔离与区间/`nroots`/
    `intervals`/`sturm`、多元 `gcd/lcm/cofactors/sqf_part/is_sqf`（非平凡）与
    多元结式/判别式、顶层表达式返回重载（`gcd(expr, expr)`、`factor(expr)`
    等；当前提供 `Poly` 方法、`poly()` 与 C ABI）、非交换/假设参数选项。
  - `tests/golden/gen_polytools.py` 与 `tests/golden/polytools_runner.cpp` 覆盖
    golden 689 条；`tests/polys/polytools_api_test.cpp` 覆盖 169 条 API/异常
    检查；`tests/capi/smoke.c` 追加 `sym_poly_*` C ABI 烟测。云电脑普通构建
    CTest 与 ASan/UBSan 构建均需通过；构建缓存与冻结 SymPy 的 `__pycache__`
    在提交前清理。
  - C ABI 新增 `sym_poly_*`（见 `symcpp.h`）：`sym_poly_t` 为不透明多项式句柄
    （`sym_poly_free` 释放）；`sym_poly_from_expr`/`sym_poly_from_dict`/
    `sym_poly_zero`/`sym_poly_one` 构造，`sym_poly_str`/`as_expr`/`domain_name`/
    `lc`/`tc`/`content` 查询，数值/布尔谓词返回 `long long`/`1,0,-1` 并设置
    `sym_last_status()`；`sym_poly_div`/`cofactors`/`primitive`/`eval` 用输出
    参数返回多结果（`eval` 恰好一个输出句柄非空）；其余算术、除法族、`gcd`/
    `lcm`、`monic`/`diff`/`homogenize`/`sqf_part`/`resultant`/`discriminant`
    返回新句柄或 `NULL`；空指针参数统一映射为 `SYM_ERR_INVALID_ARGUMENT`。

- `core.expand` 当前切片（`sympy/core/expr.py::Expr.expand`、`sympy/core/function.py`
  包装器、`Mul._eval_expand_mul`、`Pow._eval_expand_*`、`exp`/`log` 的展开钩子、
  `binomial._eval_expand_func`、`radsimp.fraction`）：
  - 公开头 `include/symcpp/core/expand.hpp`：`ExpandOptions` 对应
    `deep/power_base/power_exp/mul/log/multinomial/basic/func/force/factor/exact/frac/numer/denom/modulus`；
    `expand(expr, options)`、`expand(expr)` 及 `expand_mul/expand_multinomial/
    expand_log/expand_power_base/expand_power_exp/expand_func`。`modulus <= 0`
    或空表达式抛 `BaseCoreError`；`modulus` 对 `Float` 系数抛明确域错误（当前切片
    不移除 Float 系数取模）。`complex`/`trig`/`subproduct` hints 因对应函数类未
    移植未暴露；`basic` 为签名兼容空操作。
  - 主循环复刻 `Expr.expand`：先按排序后的 hint 执行一次（`mul` 排在 `multinomial`
    后），再做 `multinomial -> mul -> log` 直到不动点；`frac`/`numer`/`denom`
    预处理走 `fraction(expr, exact)`；`modulus` 后处理对所有项（含独立常数项）
    的数值系数按 `coeff % modulus` 归约并丢弃零项。
  - `expand_mul`：整数/有理/符号 Mul 展开、`frac` 分子分母拆解、幂与加法乘积
    分发；`expand_multinomial`：纯有理复数 `(a+bi)**n` 快速路径与一般多项式/加法
    二项式展开（用阶乘/二项式系数实现 multinomial）；`expand_power_base` 按
    `Pow._eval_expand_power_base` 处理 `force` 与正性假设；`expand_power_exp`
    对 `Power(Add)` 的 `Exp`/数字底/一般底拆分；`expand_log` 支持
    `force/factor` 及整数 perfect_power/factorint 展开；`expand_func` 支持
    `binomial(x, k)` 展开为下降阶乘/分母。
  - 修复 `src/core/mul.cpp` 以对齐上游 `Mul.flatten`：数值底非有理指数走
    `num_exp`（同指数合并如 `2**x*3**x -> 6**x`，不同指数保持 `2**x*2**y` 乘积），
    符号幂按 `_gather_if_needed` / `_gather` 按“指数系数 × 指数项”分组，不再把
    同底任意指数无条件相加（如 `x**y*x**z` 保持分离）。该修复是
    `expand(2**(x+y)) -> 2**x*2**y` 与 `expand_power_exp` 等价的前提，既有 26 项
    CTest 回归与新增 2 项 expand 测试全部通过。
  - 明确未纳入本切片的边界：`expand_log(factor=False)` 对“整系数 log 的乘除比值”
    的上游 `_handleMul` 特殊替换未实现（普通 `factor=False` 保持不分解，`factor=True`
    可分解）；`modulus` 的 Float 系数、超出 64 位范围的 `factorint`（`factor=True`
    时仅有 perfect_power 根搜索兜底）未覆盖；`complex`/`trig`/`subproduct` hints
    未暴露。
  - `tests/golden/gen_expand.py` 与 `tests/golden/expand_runner.cpp` 覆盖 golden
    442 条（默认展开、选项矩阵、包装器、modulus/frac/numer/denom、随机差分）；
    `tests/core/expand_api_test.cpp` 覆盖 43 条 API/异常检查；C ABI 新增
    `sym_expand`/`sym_expand_with_options`/六个 `sym_expand_*` 包装器与
    `sym_expand_options_t`，`tests/capi/smoke.c` 追加烟测。云电脑普通 CTest 与
    ASan/UBSan 构建需通过；构建缓存与冻结 SymPy `__pycache__` 提交前清理。

- `utilities` 当前切片（`sympy/utilities/{iterables,memoization,timeutils}.py`，边界补齐后）：
  - `include/symcpp/utilities/iterables.hpp` + `src/utilities/iterables.cpp`：
    - 基础序列：`is_palindromic`（含负切片索引）、`flatten`（同构嵌套
      `std::vector` 无限层级，递归深度上限 512）、`flatten_levels<Levels>`（编译期
      层级推导，`Levels=0` 返回原序列，负数 `static_assert`）、`unflatten`、
      `reshape(seq, ReshapeTemplate)`（`ReshapeTemplate` 支持 `COUNT/LIST/TUPLE/SET`
      节点与嵌套模板；`ReshapedValue<T>` 保留 `LIST/TUPLE/SET/LEAF` 类型；错误文案与
      上游一致，零计数/负计数/不整除/根为 COUNT/递归深度超限抛 `UtilitiesError`）、
      `group`/`group_counts`、`variations`、`subsets`、`cartes`、`prefixes`/
      `postfixes`、`common_prefix`/`common_suffix`、`take`、`uniq`、`has_dups`/
      `has_variety`、`rotate_left`/`rotate_right`、`least_rotation`、`minlex`、
      `runs`、`rotations`、`sift`/`sift_binary`、`dict_merge`、`topological_sort`；
      组合递归函数（`combinations_rec`、`combinations_with_replacement_rec`、
      `permutations_rec`、`product_rec`、`cartesian_rec`）统一带递归深度守卫
      （上限 512），对抗性深递归抛 `UtilitiesError("maximum recursion depth exceeded")`。
    - 图与多重集：迭代式 Tarjan `strongly_connected_components(vertices, edges)` 与
      `connected_components(vertices, edges)`（保持上游分量顺序；未知边端点抛
      `UtilitiesError("edge endpoint not in vertex set")`，长链图不依赖 C++ 调用栈）；
      `multiset(seq)`（首次出现顺序）、`roundrobin(seqs)`、`sequence_partitions(l,n)`
      与 `sequence_partitions_empty(l,n)`（非空分区在 `n > len(l)` 时提前剪枝，避免
      不可行分支的指数回溯；递归深度上限 512）。
    - 整数分区与多重集排列：`PartitionInfo{count, parts}`、`partitions(n[,m[,k]])`、
      `partitions_with_size(...)`（map 按 key 升序，非法参数返回单个空 map/count 0）、
      `ordered_partitions(n,m=-1,sort=true)`、`binary_partitions(n)`（每个结果独立
      拷贝，溢出防护）；`multiset_combinations(m,n)`、`multiset_permutations(m[,size])`、
      `permute_signs(t)`（符号按上游 `pop()` 顺序，首非零元素变化最快）、
      `signed_permutations(t)`；负数 n 抛 `UtilitiesError("n cannot be negative")`。
    - 输出捕获：`capture(func)` 用 `std::cout.rdbuf` 捕获写入 `std::cout` 的文本，
      返回 `std::string`；`func` 抛异常时恢复原缓冲区并原样重抛。仅捕获 C++
      `std::cout`（不重定向 C stdio/文件描述符；全局流缓冲非线程安全）。
    - 语义记录：上游 `binary_partitions` 与 `ordered_partitions` 的 m 分支会 yield
      同一个可变 list 引用（直接 `list(...)` 收集得到引用别名，全部指向最终状态）；
      C++ 返回独立值，与上游逐项快照 `[p[:] for p in ...]` 一致；golden 生成器按
      快照记录。`sequence_partitions` 增加了对不可行 `n > len(l)` 的前置剪枝（输出
      集合与上游一致，但避免上游同款的组合爆炸）。
  - `include/symcpp/utilities/py_container.hpp` + `src/utilities/py_container.cpp`：
    - 自研 `PyValue`（别名 `PyContainer`），模拟 Python 异构嵌套值：
      `NONE/BOOL/INT(64 位)/FLOAT/STRING/LIST/TUPLE/SET`；隐式标量构造与
      `none()/boolean()/integer()/real()/string()/list()/tuple()/set()` 工厂；
      `kind()`、`is_*`、检查式 `as_bool/as_int/as_float/as_string`（类型不符或
      越界抛 `UtilitiesError`）、容器 `size/empty/items/at/operator[]/front/back`。
    - 值语义与写时复制：复制共享不可变序列快照；`append/extend/add/clear` 仅对
      list/set 开放，写入时替换新快照而不影响旧副本；`set(...)` 按首次出现顺序做
      结构化去重（不要求元素可哈希，因此允许嵌套 list/set 的集合，这是对 Python
      `set` 可哈希限制的模型扩展）；空 set 的 `repr()` 为 `set()`。
    - `str()`/`repr()` 输出 Python 风格文本：None/True/False、整数、17 位精度
      浮点（整数值补 `.0`，nan/inf/-inf）、字符串按 Python 规则选择单/双引号并
      转义反斜杠、所选引号与 `\n`/`\r`/`\t`、list 的 `[]`、tuple 的 `()` 与单元素尾逗号、
      set 的 `{}`；比较为**严格 kind-sensitive 结构比较**（容器按元素字典序），
      不做 Python 的 bool/int/float 跨类型数值提升，NaN 视为等于 NaN 以保持有序
      容器/算法确定性；比较与 `repr`/`str` 递归深度上限 512，超限抛
      `UtilitiesError("maximum recursion depth exceeded")`。
    - 与上游序列函数的异构接入：`flatten(PyValue)` / `flatten(PyValue, levels)`
      （levels=0 原样返回，levels>0 逐层展开，负数报错）、`unflatten(PyValue, n)`、
      `reshape(PyValue, PyValue)`（保留最外层 list/tuple/set 类型以及模板内嵌套
      LIST/TUPLE/SET 类型；模板计数把 bool 当作 int（True=1、False=0），与 Python
      `isinstance(bool, int)` 一致；`ReshapeTemplate` 可桥接到 PyValue 重载）、
      `is_palindromic(PyValue, i, j)`；顶层字符串按 Python 可迭代对象逐字符处理
      （`flatten("ab") -> ['a','b']`，嵌套字符串仍为标量）；`reshape` 对顶层
      字符串复刻 Python `str(list)` 的结果（返回字符串值而非容器）。非 ASCII 的
      字符串字符遍历按 UTF-8 字节进行（Python 按 Unicode 码点），属已记录边界。
  - `include/symcpp/utilities/numbering.hpp`：`NumberedSymbols(prefix, start, exclude)`
    与 `numbered_symbols(...)`；`next()`、`take(n)`、`prefix()`、`next_index()`、
    `overflowed()`；使用 `Symbol::make` 与结构相等 `eq` 跳过 `exclude`，`start` 可为
    负数，`long long` 索引递增到 `LLONG_MAX` 后下一次调用抛
    `UtilitiesError("numbered_symbols index overflow")`（排除最大索引时同样抛错）。
  - `include/symcpp/utilities/memoization.hpp`：`recurrence_memo(initial, f)` 与
    `assoc_recurrence_memo(base, f)` 对应上游装饰器；提供 `cache_length()`、
    `fetch_item()`、`fetch_range()`（递归缓存）及 `fetch_row()`（关联缓存），
    越界抛 `std::out_of_range`，下标为非负 `std::size_t`。
  - `include/symcpp/utilities/timeutils.hpp` + `src/utilities/timeutils.cpp`：
    `time_scale_for(time)` 复刻单位阶数公式（含 <=0 取 ns 与 >1000s 的 Python
    负索引行为）；`timed`/`timed_with_clock` 使用上游 repeat=3、自适应 number
    （最多 9 轮增长，`limit < 0` 表示 None）；`timethis(name, func)` 作为
    `@timethis(name)` 的 C++ 类比：按逗号切分并 trim `SYMPY_TIMINGS`，未启用时直接
    调用 `func`，启用时用线程局部 `TimingScope` 构造嵌套计时树，最外层结束时按
    `- 0.00 name` / 子级 `-- 0.00 name` 格式打印到 `std::cout` 并恢复流格式；支持
    void 与返回值两种可调用对象，异常由 RAII 恢复计时栈并原样传播。与上游差异：
    环境变量在每次调用时读取（上游在 import 时快照）、不记录参数元组、无 Python
    `func.func_name` 的旧式属性缺陷。
  - 剩余边界：`flatten(..., cls=...)` 对 `Basic` 子类与 `NDimArray.args` 的
    扁平化不支持；`PyValue` 未模拟 Python 的 dict/bytes/range/frozenset/生成器等
    值类型，且比较不做 bool/int/float 跨类型数值提升、非 ASCII 字符串按 UTF-8
    字节遍历、浮点 `repr` 使用 C++ 17 位格式化而非 Python 最短表示算法；
    `iterables.py` 其余函数未纳入：`iproduct`/`ibin`、`filter_symbols`、
    `multiset_partitions`、`kbins`、`generate_bell`/`generate_involutions`/
    `generate_derangements`/`multiset_derangements`/`random_derangement`、
    `necklaces`/`bracelets`/`generate_oriented_forest`、`iterable`/`is_sequence`/
    `postorder_traversal`/`interactive_traversal`/`default_sort_key`/`ordered`；
    `numbered_symbols` 仅支持普通 Symbol（无 `cls` 和 assumptions 参数）；
    `timethis` 无参数元组；utility 模板接口暂未扩展 C ABI（C ABI 继续只服务
    表达式接口）。
  - `tests/golden/gen_utilities.py` 与 `tests/golden/utilities_runner.cpp` 覆盖
    golden 994 条（在首切片 752 条及此前 939 条基础上新增 `flatten_py`/
    `reshape_py`/`unflatten_py`/`is_palindromic_py` 异构容器用例：嵌套
    list/tuple/set、None/bool/int/float/string、`levels=0/1/2/3`、顶层字符串
    迭代与切片、`reshape` 嵌套零计数/外层类型保留/bool 计数/字符串 seq，共 55 条）；
    runner 的 `Val`/解析器扩展了 `None`、单双引号字符串及转义、浮点与 `set()`
    字面量，并以 `PyValue::repr()` 作为期望输出。
    `tests/utilities/utilities_api_test.cpp` 覆盖 263 条 API/异常/边界/时钟注入/
    `timethis` 捕获检查（含 PyValue 构造/访问/异常、写时复制、set 去重、
    repr 引号与转义、kind-sensitive 比较、深度上限、异构 flatten/unflatten/
    reshape/is_palindromic、顶层字符串、与通用 `std::vector<PyValue>` 算法配合，
    以及此前的 `capture` 异常恢复缓冲、`numbered_symbols` 溢出、非法图端点、长链
    迭代 Tarjan、递归深度上限、组合不可行剪枝、`reshape` 错误路径、`timethis`
    嵌套与异常路径）。普通 Debug CTest 30/30 通过，utilities golden 994/994、
    API 263/263 通过；ASan/UBSan 构建下 utilities golden 994/994、API 263/263
    均通过。

- `sets` 当前切片（`sympy/sets/sets.py` 与 `handlers/{union,intersection,issubset}.py`）：
  - `include/symcpp/sets/sets.hpp` + `src/sets/sets.cpp`：
    - 节点：`EmptySet`、`UniversalSet`（单例）、`FiniteSet`、`Interval`（有限实数
      数值端点与开闭标志）、`Union`、`Intersection`、`Complement`；`SymmetricDifference`
      与上游一致直接求值，不保留独立节点。
    - 构造与简化：`FiniteSet` 去重并按 `Set._infimum_key` 的语义排序（平局再按
      `_nodes` 节点数与 `default_sort_key`）；`Interval` 处理反向/相等端点与开闭归一；
      `Union` 处理区间合并、有限元素与任意非有限分量（如 `Complement`）对开区间
      端点的闭合规则；`Intersection` 先执行 `_handle_finite_sets` 风格的有限集
      逐元素 sift/迭代消去/冗余 other 检测，再做 Union 分配与 Complement 提取；
      `Complement` 覆盖 Union 分配、Complement 嵌套、FiniteSet/FiniteSet 符号拆分、
      FiniteSet 与区间等非有限集的 sift 拆分、区间差；按上游 `SymmetricDifference.reduce`
      保持 `B._symmetric_difference(A)` 的方向性（`EmptySet`/`UniversalSet` 作为第二
      参数时直接返回第一参数）。
    - 查询与关系：`set_contains`、`set_is_subset`、`set_is_proper_subset`、
      `set_is_superset`、`set_is_proper_superset`、`set_is_disjoint`、`set_is_empty`、
      `set_is_finite_set`、`set_is_number_like`；成员/子集判定使用 `Tri` 三值，
      符号成员在无法判定时返回 `Tri_Unknown`。
    - 打印与解析：`str`（`_print_FiniteSet`/`_print_LatticeOp` 的显示排序、区间开闭
      记法与集合记法）、`srepr`（内部 `_infimum_key` 参数顺序）、LaTeX（`\emptyset`、
      `\mathbb{U}`、`\{...\}`、`[...]`、`\cup`/`\cap`/`\setminus`）；解析器支持
      `EmptySet`、`UniversalSet`、`FiniteSet`、`Interval`（2–4 参数）、`Union`、
      `Intersection`、`Complement`、`SymmetricDifference` 构造。
  - 已知边界（本切片不做，留待后续）：无 `Infinity`/`NaN` 节点，`Interval` 仅接受
    有限实数数值端点；无 `Reals`/`Complexes`/`Range`/`ImageSet`/`ProductSet`/
    `ConditionSet`/`PowerSet`/`Ordinal`/`ComplexRegion`；无 `Relational`/`Eq`/`Gt`
    等关系节点，符号成员无法判定时为三值 `Tri_Unknown` 而不是关系式；解析器暂不
    支持 `Interval.open`/`Lopen`/`Ropen` 点语法及 `-` 作为集合差运算符；`SymmetricDifference`
    无独立节点；`Complement(UniversalSet, ...)` 保持 `Complement` 节点。
  - 测试与验证：
    - `tests/golden/gen_sets.py` 生成 `tests/golden/golden_sets.tsv`（116 条输入/
      `str`/`srepr`，包含 8 条从随机差分中筛出的符号边界回归）与
      `tests/golden/golden_sets_relations.tsv`（88 条关系/属性查询）；
      `tests/golden/sets_runner.cpp` 覆盖 golden；`tests/sets/sets_api_test.cpp`
      覆盖 110 条直接 API/异常/边界/解析器接入检查。
    - 普通 Debug CTest 32/32 通过，sets golden 116/116、relations 88/88、
      API 110/110 通过；ASan/UBSan 构建下完整 CTest 32/32 通过。
    - 随机差分（seed 12345，230 表达式 + 193 关系，已修复并复核）：230/230、
      193/193 通过。修复的典型问题包括：Union 开区间端点被非有限分量闭合；
      Intersection 有限集与符号成员的部分已知处理；FiniteSet 差集在符号成员下的
      sift 拆分；错误增加 `Intersection - B` 分配导致的递归循环（上游并不做此
      分配）；`SymmetricDifference` 方向性；`_infimum_key` 对 `Intersection`/`Complement`
      应为 `+oo` 以及并列时 `_nodes` 节点数优先于 `default_sort_key`。

- `simplify` 首切片（`sympy/simplify/powsimp.py` 与 `sympy/simplify/radsimp.py`
  的 `fraction`/`numer`/`denom` 段）：
  - `include/symcpp/simplify/powsimp.hpp` + `src/simplify/powsimp.cpp`：
    - `powsimp(expr)`、`powsimp(expr, PowsimpOptions)`、字符串关键字重载
      `powsimp(expr, "all"|"exp"|"base", deep, force)`（非法关键字抛
      `BaseCoreError`，对应上游 `ValueError`）。
    - 按上游流程实现 `combine='all'/'exp'/'base'`：exp 通道合并公共底数指数、
      将 exp 按 `(E, arg)` 参与底数合并、把数值有理系数并入指数（如 `2**x/4 ->
      2**(x - 2)`）、正向/极性底数的倒数底数配对，以及 `powsimp.py` L222–373 的
      有理幂 Mul 底数重组（`x**2*y*sqrt(x*sqrt(y)) -> (x*sqrt(y))**(5/2)`，而
      `x*y*sqrt(x*sqrt(y))` 因假设不足保持不变）；base 通道从指数提取有理系数
      并在同指数底数间按假设/`force` 合并。
    - `_denest_pow` 的整数底数完美幂分解已接入 exp 通道与 `powdenest`：
      如 `4**x -> 2**(2*x)`、`8**a -> 2**(3*a)`，`12**a` 等非完美幂保持。
    - `powdenest(expr, force=False)` 先跑默认 `powsimp`，再以后序遍历
      （`xreplace(Transform(_denest_pow))` 风格）处理嵌套幂、exp-log 因子
      （`exp(3*x*log(2)) -> 2**(3*x)`、`exp(y*(log(a)+log(b))) -> (a*b)**y`、
      `exp(log(x)/2) -> sqrt(x)` 等由核心/本转换协作完成）。
    - `powdenest(expr, true)` 模拟上游 `force` + `posify` 路径：先展开外层
      底数为 Pow/exp 的嵌套幂与有理/整数指数的 Mul 底数，再强制 `powsimp`，
      显式补做正假设下 SymPy 自动拆开有理幂 Mul 底数的行为
      （`sqrt(x*y) -> sqrt(x)*sqrt(y)`，`sqrt(x**2*y**2) -> x*y`），最后再展开
      一次嵌套幂并跑 `_denest_pow`；因此 `x**(-y)` 可往返回原式、
      `sqrt(x)*sqrt(y)` 不被合并、`(x**2*y**2)**z -> (x*y)**(2*z)`、
      `(x**2*y**2)**(1/3) -> x**(2/3)*y**(2/3)`、
      `x**2*y*sqrt(x*sqrt(y)) -> x**(5/2)*y**(5/4)`。
    - 边界：当前核心没有带假设的 `Symbol(..., positive=True)`，依赖用户假设的
      分支只由现有三值 `ask()` 能判定的部分触发；`force=True` 用显式重写模拟
      正假设；`powdenest` 的 `polar` 关键字与 polar 节点未实现；Mul 底数的
      符号指数公因子提取（如 `(x**(2*i)*y**(4*i))**j`）尚未实现（目前会保持
      原式）；`powsimp` 的 `measure=count_ops` 参数未暴露（内部排序用节点数
      近似 `count_ops`）；`powsimp` exp 通道内的 `_denest_pow` 只接入整数完美幂
      部分，未接入完整 logcombine/gcd 轨迹。
  - `include/symcpp/simplify/radsimp.hpp` + `src/simplify/radsimp.cpp`：
    - `fraction(expr, exact=False)` 返回 `(numer, denom)`，`numer`/`denom` 为
      对应包装；对 Mul 逐因子拆分：精确有理数拆分子分母（含负号到分子），
      Pow/exp 按指数正负拆分，未知符号的 Mul 指数按负首系数拆分
      （`x**(-y) -> (1, x**y)`、`x**(-2*y) -> (1, x**(2*y))`、
      `2*x**(-y) -> (2, x**y)`、`exp(-x) -> (1, exp(x))`）；Add 不做通分；
      `exact=True` 保留符号负指数和 `exp(-x)` 在分子，但负的数值有理指数仍
      拆到分母（`x**(-3/2) -> (1, x**(3/2))`）。
    - 边界：核心没有 `evaluate=False` 构造路径，`exact=True` 的未求值 Mul
      无法原样保留，会返回规范化 Mul。
    - 第二切片 `collect_sqrt` / `split_surds` / `rad_rationalize`：
      - `collect_sqrt(expr)` 先按 `Expr.as_content_primitive()` 提取正有理内容
        （Add 各精确有理系数分子 gcd / 分母 lcm，单项同理），再收集含数值平方根
        （指数为分母 2 的 Rational）或 `I` 的项：`a*sqrt(2) + b*sqrt(2) ->
        sqrt(2)*(a + b)`、`I*x + I*y -> I*(x + y)`、
        `sqrt(2)*x + sqrt(2)*y/2 -> sqrt(2)*(2*x + y)/2`、
        `2*sqrt(2)*x + 4*sqrt(2)*y -> 2*sqrt(2)*(x + 2*y)`；收集变量按
        SymPy `ordered` 的 `_nodes`（节点数）再 `default_sort_key` 排序，
        收集到唯一项后停止继续收集；`sqrt(x)` 等非数值根式不收集。
      - `collect_sqrt_unevaluated(expr)` 对应上游 `collect_sqrt(expr,
        evaluate=False)` 的 `(args, nrad)` 结果：返回按 `_nodes` +
        `default_sort_key` 排序的项列表并把内容乘入每项；`nrad` 按上游
        `evaluate=False` 规则统计含分母 2 有理指数 Pow 或 `I` 的项（包含
        `sqrt(x)` 这类非数值根式），无收集也无根式时把和包成单项。
      - `split_surds(expr)` 按上游排序项、`as_coeff_Mul`、对 `Pow` 的
        `s**2` 求 `_split_gcd`，并在 `b2` 为空且 `b1` 长度 >=2 时做第二次
        gcd 分解（`sqrt(6)+sqrt(10)+sqrt(14) -> (6, 1 + sqrt(15)/3 +
        sqrt(21)/3, 0)`）；`rad_rationalize(num, den)` 迭代执行
        `a = a*sqrt(g); num=(a-b)*num; den=a**2-b**2` 并 `expand_multinomial`
        + `expand_mul`（`_mexpand` 单轮），非 Add 分母原样返回。
      - 边界：`collect_sqrt` 的 `as_content_primitive` 只覆盖精确有理系数核心
        （Float 系数按无有理内容处理）；`CollectSqrtResult` 是 C++ 对 Python
        异构元组返回值的结构化替代；`split_surds` 只接受 Add 且根式项须为有理
        系数乘正整数的平方根（与 `rad_rationalize` 上游文档域一致），非 Add、
        无根式项或符号根式（如 `sqrt(x)`）抛 `BaseCoreError`；`rad_rationalize`
        对上游会无限递归的非法符号分母（如 `x + sqrt(2)`）在 64 轮或符号根式
        检查处抛 `BaseCoreError`；第二切片当时未移植 `radsimp`、
        `collect_const`、`collect_abs`、`gcd_terms`、`Factors`、
        `sqrtdenest`（其中 `collect_const` 与 `Factors` 所需子集在第六切片、`gcd_terms` 在核心 exprtools 切片补齐）。
    - 第三切片 `fraction_expand` / `numer_expand` / `denom_expand`（含
      `expand_fraction`/`expand_numer`/`expand_denom` 模块别名）：
      - 实现位于 `radsimp.hpp` / `radsimp.cpp`，是核心 `expand()` 的薄封装：
        `fraction_expand(expr, hints)` 复制 `ExpandOptions` 并强制 `frac=true`；
        `numer_expand(expr, hints)` 先用 `fraction(expr, hints.exact)` 拆分，
        再强制 `numer=true` 展开分子后 `div` 回分母；`denom_expand(expr, hints)`
        同理强制 `denom=true` 展开分母再 `div`。`hints` 采用核心 `ExpandOptions`
        暴露上游 `**hints` 关键字（`deep`/`power_base`/`power_exp`/`mul`/`log`/
        `multinomial`/`basic`/`force`/`factor`/`exact` 等）。
      - 核内 `expand_impl` 的 `frac`/`numer`/`denom` 预处理已在 core.expand
        切片中按上游顺序实现；本切片同时修复 `Mul::make` 对 `exp` 因子的
        `as_base_exp` 指数收集，使 `fraction_expand((exp(x)+1)/exp(x), exact=True)`
        展开出的 `exp(-x)*exp(x)` 能自动化简为 `1`，与 SymPy 一致
        （`exp(-x) + 1`）。
      - 边界：`ExpandOptions` 是结构化关键字集合，不支持 Python 重复关键字
        错误（例如同时显式传入 `frac=False` 与包裹器的强制 `frac=True` 时
        由包裹器覆盖为 `True`）；上游 `radsimp(...)` 主函数仍因依赖未移植的
        `collect`/`Factors` 等保持未移植。解析器未登记这些调用名，当前经 C++
        API 调用。
    - 第四切片 `collect` / `rcollect`（`sympy/simplify/radsimp.py`）：
      - `collect(expr, sym, options)` 与 `collect(expr, syms, options)` 实现
        上游 `collect()` 的主流程：按 `ExpandOptions` 风格的
        `CollectOptions`（`exact` 三态枚举 `CollectExactFalse` /
        `CollectExactTrue` / `CollectExactNone`、`func` 回调、
        `distribute_order_term` 兼容字段）收集幂、乘积、`exp`/`log` 及一般
        子表达式模式；`exact=False` 允许指数近似匹配，`exact=True` 要求精确
        整数/有理指数，`exact=None` 额外从项中发现复合生成元并按需回退到
        `exact=False`。`collect_dict()` 提供 `evaluate=False` 的字典视图，
        返回按 `default_sort_key` 排序的 `(key, value)` 向量（与上游 Python
        dict 的键值语义一致，顺序固定）。
      - 非 `Symbol`/`-Symbol` 模式按上游 `Dummy` 替换语义实现：以内部唯一
        占位符号同时替换所有复合模式（`x*y`、`x*log(x)`、`x**y`、`exp(x)`、
        `a*x + b*x` 等），递归调用收集后再 `xreplace` 还原；指数替换复刻
        `Pow._eval_subs` 的整数幂比例拆分（`x**(y+1).subs(x**y, D) ->
        D*x`、`x**(2*y) -> D**2`、`exp(2*x) -> D**2`），乘法模式按因子集合
        替换并把独立因子留在剩余系数中。`func` 按上游递归位置的规则应用到
        每个结果桶（包括未匹配桶）。
      - `rcollect(expr, sym/syms)` 按上游递归：若表达式不含目标模式直接返回；
        重建 Add/Mul/Pow/exp/log 与 factorial/subfactorial/factorial2/rf/ff/
        binomial 子节点后，在 Add 节点调用默认 `collect`。
      - 边界：当前核心没有 `Wild`、`Derivative`、`Order`、`Dummy` 节点；
        因此通配符匹配、导数阶数与 `distribute_order_term`/`getO/removeO` 的
        Order 项处理未启用（`distribute_order_term` 仅保留签名语义，Order 项
        不进入表达式核心）；`Pow._eval_subs` 的分数幂合并分支需要
        `positive`/`real` 假设，仅在整数比例时替换，带假设底数的分数幂
        边界留待假设切片；乘法模式的替换按当前规范因子做集合匹配，不支持
        上游 `Mul._eval_subs` 对非整数幂的 `breakup` 分解；`rcollect` 对
        集合/布尔等非算术节点保持原样不遍历参数。解析器尚未登记
        `collect`/`rcollect` 调用语法，当前经 C++ API 调用。
      - 测试：`tests/golden/gen_simplify_collect.py` 生成
        `tests/golden/golden_simplify_collect.tsv`（52 个表达式 ×
        `collect`/`collect_exact`/`collect_none` 共 156 条，加上 9 条
        `rcollect`，总计 165 条 `str`/`srepr`）；
        `tests/golden/simplify_collect_runner.cpp` 回放，
        `tests/simplify/simplify_collect_api_test.cpp` 覆盖 24 条
        API/字典渲染/回调/纯净性检查。VM（Ubuntu 22.04，GCC 11.4，Ninja
        Debug）下 golden 165/165、API 24/24 通过；额外随机差分（seed
        20270105，规范化输入 796 条 `collect`/`rcollect` 对照）796/796
        通过；完整 CTest 44/44 通过。
    - 第五切片 `clear_coefficients`（`sympy/simplify/simplify.py`，并含
      `core/expr.py`/`core/add.py`/`core/mul.py`/`core/power.py`/
      `core/numbers.py` 的默认 `as_content_primitive(radical=False,
      clear=True)` 与 `Add.primitive()` 核心逻辑）：
      - `clear_coefficients(expr)` / `clear_coefficients(expr, rhs)` 返回
        `(primitive_expr, new_rhs)`：按上游循环反复提取有理内容
        `as_content_primitive()`，把系数作用到 `rhs`（除法），再用
        `as_coeff_Add(rational=True)` 剥去常数项并从 `rhs` 减去；有理数输入
        直接返回 `(0, rhs - expr)`；结束后做 `signsimp` 符号规范化并按
        `could_extract_minus_sign()` 翻转 `expr`/`rhs`。
      - 内部实现默认 `as_content_primitive`：Rational 返回绝对值为内容
        （负号进 primitive）、Float 保持 `(1, self)`；Add 对每项递归后取
        `Add.primitive()`（分子 gcd / 分母 lcm 的精确有理系数提取）；Mul
        递归相乘各因子内容并重建 primitive；Pow 实现整数/有理指数下的底数
        内容提取与有理底数指数的整数幂拆分（如
        `4**((1+y)/2) -> 2*4**(y/2)`、`3**((5+y)/2) -> 9*3**((y+1)/2)`），
        并用 `_keep_coeff` 语义保留 `1/2*(y+1)` 这类未求值规范 Mul
        结构，以匹配上游 `srepr` 中的 `Mul(Rational(1,2), Add(...))` 形态。
      - `signsimp_node` 的 Mul 分支在无符号翻转且无因子变化时返回原节点，
        从而在最终符号规范化阶段不把上述未求值 Mul 重新求值；该调整也保持
        既有 signsimp 测试通过。
      - 边界：只实现 `as_content_primitive` 默认 `radical=False,
        clear=True` 路径，未暴露 `radical=True` 与 `clear=False` 选项；
        无自由符号分支返回的 `factor_terms()` 结果在符号常量表达式中可能做
        更多符号公因子分解，本切片统一使用有理内容/primitive 提取
        （已覆盖有理数、根式常数、pi/E、exp 常数等测试；不保证完整
        `factor_terms`/`gcd_terms` 的符号常量因式分解）；不含符号的 Pow
        指数/底数非常规结构或 Float 内容提取按上述规则处理。
      - 测试：`tests/golden/gen_simplify_clear_coefficients.py` 生成
        `tests/golden/golden_simplify_clear_coefficients.tsv`（60 个表达式
        默认 rhs=0 的 60 条 + 6 条显式 rhs 用例，共 66 条，比较
        expr/rhs 的 `str` 与 `srepr`）；
        `tests/golden/simplify_clear_coefficients_runner.cpp` 回放，
        `tests/simplify/simplify_clear_coefficients_api_test.cpp` 覆盖 13 条
        API/rhs/符号/纯净性检查。VM 下 golden 66/66、API 13/13 通过；
        随机差分（seed 20270106，324 条规范化表达式的默认/显式 rhs 对照）
        324/324 通过；完整 CTest 46/46 通过。
    - 第六切片 `collect_const`（`sympy/simplify/radsimp.py::collect_const`，
      及 `sympy/core/exprtools.py::Factors` 的所需子集）：
      - `collect_const(expr)`、`collect_const(expr, var, numbers=true)` 与
        `collect_const(expr, vars, numbers=true)` 返回非 Add 输入原样；按
        上游流程在 Add 项上逐个目标因子做 `Factors.div()` 检查余因子为 1，
        并在去掉目标后检查不会把原有整数指数改成非整数，再按
        `ordered(terms)` 重建项；收集结果仍为多个项形成 Add 时按
        `_keep_coeff(..., sign=true)` 保留未求值
        `Mul(c, Add(...))`（`2*(x+y)` 不分配），所有项收集合并后不再为
        Add 时提前结束；无目标列表时从各乘性因子的 `is_number` 自动发现
        目标，并在递归命中产生新 Add 时继续追加目标；`numbers=false` 过滤
        `is_Number` 目标；`vars` 自动去重并按 node_count +
        `default_sort_key` 排序。
      - 新增内部 `src/core/exprtools_factors.hpp/.cpp`：`Factors` 的
        `__init__`（Number/Rational p,q 拆分、Float/Integer、I 计数、负号
        拆分、Mul/Pow/exp 的 `as_powers_dict` 等价）、`as_expr()`、`mul()`、
        `div()`（数值指数比较、`extract_additively` 与 `as_coeff_Add` 符号
        指数分支）、`is_one/is_zero`；以及 `as_base_exp`（Pow 与 ExpBase ->
         E^arg）、`extract_additively`（数字/线性加法项/单系数项分支）与
        `_keep_coeff`。
      - 跨模块修正（均为使等价输入输出一致）：
        1. `src/core/basic.cpp` 的 `class_rank`：SymPy
           `ordering_of_classes` 中没有小写 `exp`/`log`（表里是首字母大写的
           `Exp`/`Log`），因此 `exp`/`log` 应归入未知类桶按类名排序，
           使 `factorial`/`binomial` 排在 `exp < log` 之前；此前误排为
           `exp < log < factorial` 导致混合乘积的 `srepr` 因子顺序不同。
        2. `src/core/add.cpp` 的 `Add::make`：重建 `c*s` 且 `s.is_Add`
           时按上游 `Mul(c, s, evaluate=False)` 保留原始 Mul，避免后续
           `collect_const` 轮次把已收集的 `2*(x + y)` 重新分配。
        3. `src/printing/str.cpp` 的 `print_mul`：负系数提取正号视图时不再
           调用求值版 `mul`，改为原始因子重组，修正
           `-2*(y + z)` 被打印成 `-(2*y + 2*z)` / `-2*y - 2*z` 的问题。
      - 边界：核心无 `Abs`、非交换节点、`Derivative`、`Order`；因此
        `collect_abs` 与其它依赖节点未在本切片；`Factors` 当前只覆盖
        `collect_const` 所需子集，未提供完整 `Factors` 的 `normal`/`gcd`/
        `lcm`/`pow` 字典接口与完整非交换处理；`extract_additively` 覆盖
        数字、线性 Add 与乘法系数项，未覆盖上游所有复杂 `corem` 扩展；
        对符号 `var=0` 的异常映射为 `BaseCoreError`（上游为
        `ZeroDivisionError`）；解析器尚未登记 `collect_const` 调用语法。
      - 测试：`tests/golden/gen_simplify_collect_const.py` 生成
        `tests/golden/golden_simplify_collect_const.tsv`（73 条，覆盖自动/
        显式目标、`Numbers=False`、负号、根式/`pi`/`E`/`I`/`exp`/`log`/
        `factorial`、符号指数与 Float 系数，逐条比较 `str`/`srepr`）；
        `tests/golden/simplify_collect_const_runner.cpp` 回放，
        `tests/simplify/simplify_collect_const_api_test.cpp` 覆盖 24 条
        API/选项/纯净性检查。VM（Ubuntu 22.04，GCC 11.4，Ninja Debug）下
        golden 73/73、API 24/24 通过；两轮随机差分（seed 20270107/20270108，
        260 + 360 条）620/620 通过；完整 CTest 48/48 通过。
  - `include/symcpp/core/exprtools.hpp` + `src/core/exprtools.cpp`
    （`gcd_terms` 切片，并扩展 `src/core/exprtools_factors.cpp/.hpp`）：
    - 新增 `gcd_terms(terms, isprimitive=false, clear=true, fraction=true)`，
      实现上游 `Add` 分支：通过 `Factors`/`Term` 分解每个加性项
      `coeff*(numer/denom)`，折半求项 gcd，按 `fraction` 求分母 lcm 并通分，
      对分子执行 `Add.primitive()` 提取有理内容（非 `isprimitive`），最后
      `_keep_coeff` 按 `clear` 决定是否保留 `Mul(Number, Add)` 结构。
    - 实现 `Term` 内部结构（`as_expr`/`mul`/`inv`/`quo`/`pow`/`gcd`/`lcm`）
      与 `decompose_power`（含 `Rational` 指数拆分、
      `exp(2*x/3) -> (exp(x/3), 2)`、符号指数有理系数拆分和
      `_keep_coeff` 尾因子处理）；`Mul` 分支递归处理因子，`Pow`/`exp`/`log`
      与阶乘/二项式族按 `handle` 递归重建。
    - 扩展内部 `Factors`：`from_map()` 字典构造（-1/1/I 指数整理）、
      `normal()`、`quo()`/`rem()`、`pow()`、`gcd()`、`lcm()`，并完善
      `_keep_coeff(clear=false)` 维持未求值系数分组。
    - 区分 SymPy 的 `as_coeff_mul()`（小写，只提取 `Rational` 系数，负
      `Float` 拆成 `-1` 与正 Float 因子）和 `as_coeff_Mul()`（大写，提取任意
      `Number` 系数）；`Term` 构造使用前者，`gcd_terms` 的 `Add` 汇总使用后者；
      `Float` 系数的 `Number.gcd/lcm` 按上游 RR 行为返回 `1.0` 与乘积。
    - 边界：核心无 `Tuple`/`Dict`/非交换乘积，因此 `gcd_terms` 仅接受
      `ExprPtr`（不支持 Python 序列入参及非交换 mask 的 Dummy 分支）；
      递归重建覆盖 Add/Mul/Pow/exp/log 与阶乘/二项式族，其余非算术节点原样
      返回；`decompose_power` 的 `long long` 指数对超出范围的整数幂抛
      `BaseCoreError`；`Float` 系数 gcd/lcm 只按当前核心数值行为处理；
      `factor_terms`、`factor_nc` 等仍未移植。
    - 测试：`tests/golden/gen_gcd_terms.py` 生成
      `tests/golden/golden_gcd_terms.tsv`（72 个表达式 × 5 种
      `isprimitive`/`clear`/`fraction` 组合，共 360 条 `str`/`srepr`）；
      `tests/golden/gcd_terms_runner.cpp` 回放，
      `tests/core/exprtools_gcd_terms_api_test.cpp` 覆盖 27 条
      API/选项/纯净性检查。VM（Ubuntu 22.04，GCC 11.4，Ninja Debug）下
      golden 360/360、API 27/27 通过；两轮随机差分（seed 20270109/20270110，
      240 + 260 条）500/500 通过；完整 CTest 50/50 通过。
  - `include/symcpp/core/exprtools.hpp` + `src/core/exprtools.cpp`
    （`factor_terms` 切片）：
    - 在公共头新增 `factor_terms(expr, radical=false, clear=false,
      fraction=false, sign=true)`；实现上游 `factor_terms` 的递归 `do()`
      流程：Atom 直接返回；`Pow`/函数等按参数递归并保持外层结构；
      `Add`/`Mul` 先调用完整 `as_content_primitive(radical, clear)`，对得到的
      `Add` 逐项递归、检测所有项系数为负时提取公共负号并翻转系数，再用
      内部 `gcd_terms(..., isprimitive=true, clear, fraction)` 处理，最后
      通过 `_keep_coeff(..., clear, sign)` 保留未求值结构。
    - 补齐 `as_content_primitive` 的完整路径（放在 exprtools.cpp 内部）：
      - Number：零返回 `(1, 0)`，正数返回 `(self, 1)`，负数返回
        `(-self, -1)`；Float 的符号使用内部 `numval_sign_expr`，避免依赖
        通用假设查询。
      - Add：逐项递归并用 `_keep_coeff` 重建后调用 `Add.primitive()`，再
        处理 `clear=false` 时“若分母可分配到某个整数系数项则保持分配”的
        分支；`radical=true` 时按指数分母 `q` 统计每项整数底幂的因子并取
        `igcd` 提公因子。
      - Mul：逐项递归提取内容并合并系数，利用 `Mul::make` 合并相同 primitive
        因子；Pow：按 `Pow.as_content_primitive` 实现有理底数指数拆分的
        `ceh = ce*h`、整除商与余数回填、`_keep_coeff` 重组指数，以及
        `e` 为有理数且 `b` 为 Mul 时的二次内容提取路径。
    - `_keep_coeff` 补全：`clear=false` 且系数为非整数 Rational、primitive
      为 Add 时，逐项乘入系数，仅当出现整数系数项才改走未求值 Mul；同时
      在“数字 * Pow”路径重建指数时，将 SymPy 在 Mul 构造中会展开的原始
      `Mul(Rational, Add)` 指数按 `Mul::make` 规范化为 Add 指数（并在
      `acp_mul` 与 `rebuild_gcd_node` 的 Mul 重建处同步），以匹配上游在
      复合表达式中的 `3**((y+5)/2) -> 9*3**(y/2 + 1/2)` 形态，同时保持
      单独 `Pow` 路径的原始指数形态不变。
    - 边界：核心没有 `Sum`/`Integral`，因此 `_factor_sum_int` 分支未移植；
      核心无 `Tuple`/`Dict`/非交换乘积，不支持序列入参、Dict 递归与
      `args_cnc` 非交换 mask；`factor_nc` 未移植；`radical=true` 的公共根式
      提取只处理指数分子为非负整数的整数底幂（与当前测试域一致，负分子
      分支未启用）；`clear=false` 的分布检查与 Float 内容提取按当前核心
      数值行为实现；特殊 exp 原始指数使用的 Dummy 占位保护在核心中无
      Dummy，改为通过上述原始指数规范化对齐已覆盖用例。
    - 测试：`tests/golden/gen_factor_terms.py` 生成
      `tests/golden/golden_factor_terms.tsv`（98 个表达式 × 7 种
      `radical`/`clear`/`fraction`/`sign` 组合，共 686 条 `str`/`srepr`）；
      `tests/golden/factor_terms_runner.cpp` 回放，
      `tests/core/exprtools_factor_terms_api_test.cpp` 覆盖 29 条
      API/选项/纯净性检查。VM（Ubuntu 22.04，GCC 11.4，Ninja Debug）下
      golden 686/686、API 29/29 通过；两轮随机差分（seed 20270111/20270112，
      300 + 260 条）560/560 通过；完整 CTest 52/52 通过。
  - `include/symcpp/simplify/simplify.hpp` + `src/simplify/simplify.cpp`
    （`logcombine` / `inversecombine` / `signsimp` 切片）：
    - `logcombine(expr, force=False)` 实现上游 `_bottom_up(expr, f)` 流程：
      `gooda`/`goodlog` 沿用三值 `ask()` 判断（`force=True` 对未知假设放行，
      对已判定 `False` 不放行），对 Add 项与 Mul 项分类（纯 log、多 log 乘积、
      带系数 log）；单独未知 log（`other` 仅一项）并入空 key；多 log 项按
      `ordered`（`_nodes` 节点数再 `default_sort_key`）排序后依次折叠为
      `log(l_i.args[0]**e)`；同系数 key 通过
      `log(logcombine(Mul(arg**co)))` 递归合并乘积；反号 key 先比较
      `count_ops` 选择分子/分母再求商并放回系数
      （`-log(x)+log(y) -> log(y/x)`、`log(x)-log(2) -> log(x/2)`）。
      覆盖 `2*log(2) -> log(4)`、`log(2)/2 + log(3)/2 -> log(sqrt(6))`、
      `log(2)*log(3) -> log(3**log(2))`、`a*log(x)+log(y)-log(z)` 在
      `force=True` 下为 `log(x**a*y/z)`、嵌套
      `log(log(2)+log(3))+log(4) -> log(log(1296))`、
      `exp(log(2)+log(3)) -> 6` 等。
    - `inversecombine(expr)` 实现当前核心可表示的逆运算对：
      `log(exp(x)) -> x`、`log(E**x) -> x`、`exp(log(x)) -> x`、
      `E**log(x) -> x`，并递归处理 Pow/Mul 内部
      （`2*log(exp(3*x)) -> 6*x`、`log(exp(x))**2 -> x**2`）。
    - 边界：`logcombine` 开头针对未求值 `Mul(Rational, Add(...))` 的
      `_unevaluated_Mul` 前导有理系数分发分支，在核心始终求值的规范 Mul 上
      不可达，未单独移植；上游收集器内部 `log(..., evaluate=False)` 以已求值
      `log::make` 代替（差异仅限 log 自身 eager 规则会改写参数的情形，黄金
      与随机差分未出现）；`_bottom_up` 只重建 Add/Mul/Pow/exp/log，其它函数
      节点原样保留（不遍历其参数）；当前核心无三角/双曲函数，
      `inversecombine` 的其余逆函数对不在本切片；解析器尚未登记
      `logcombine`/`inversecombine` 调用语法，当前经 C++ API 调用。
  - `signsimp(expr)` 切片（仍在 `include/symcpp/simplify/simplify.hpp` +
    `src/simplify/simplify.cpp`）：
    - 实现默认 `evaluate=True` 语义：内部 `could_extract_minus_sign` 按上游
      `_could_extract_minus_sign` 处理 Add（负项/正项计数、两项且仅一项为
      number 时取另一项、平局比较 `sort_key()` 与 `-expr` 的 `sort_key()`），
      Mul 首位 `Number` 的 `extended_negative`，以及 Number 的
      `extended_negative`；其余节点默认 False。
    - Mul 中可提取负号的 Add 因子改写为其相反数并翻转整体符号（两个负 Add
      因子则符号抵消）；Pow 的 Add 底数在整数/有理指数下通过未求值
      `Mul(-1, -base)` 标记走核心 `pow` 分发，例如：
      `x*(y - x) -> -x*(x - y)`、`exp(x)*(y - x) -> -(x - y)*exp(x)`、
      `(1 - x)*(y - x) -> (x - 1)*(x - y)`、
      `(y - x)**2 -> (x - y)**2`、`(y - x)**3 -> -(x - y)**3`、
      `(y - x)**(-1) -> -1/(x - y)`、`(y - x)**z` / `(y - x)**(1/2)` /
      `(y - x)**I` 保持；递归重建 Add/Mul/Pow/exp/log 以及 factorial /
      subfactorial / factorial2 / RisingFactorial / FallingFactorial /
      binomial 参数（如 `log((1-x)*(1-y)) -> log((x-1)*(y-1))`、
      `factorial(x*(y-x)) -> factorial(-x*(x-y))`）；顶层 Add 仍返回原
      规范形式（`signsimp(y-x) == y-x`）。
    - 边界：上游 `evaluate=False` 需要保留未求值
      `Mul(-1, Add(..., evaluate=False))` 空心形式；核心尚无通用
      `evaluate=False` 构造，未暴露该关键字（`signsimp(expr)` 仅默认路径）。
      三角/关系/集合等非核心节点不在本切片遍历范围。
    - 测试：`tests/golden/gen_signsimp.py` 生成
      `tests/golden/golden_signsimp.tsv`（110 条 `str`/`srepr`），
      `tests/golden/simplify_signsimp_runner.cpp` 回放，
      `tests/simplify/simplify_signsimp_api_test.cpp` 覆盖 45 条
      API/符号/嵌套/纯净性检查。VM GCC 11.4 Ninja Debug 下 golden
      110/110、API 45/45 通过；额外随机差分（seed 20270103，298 条）
      292/298 一致，6 条差异均来自既有核心与上游在 `Pow(Mul, rational)`
      分配、`exp(I)**(1/3)`、嵌套 `Pow(I)` 等解析/求值规则上的已知差异，
      不涉及 signsimp 变换本身。
  - `include/symcpp/simplify/simplify.hpp` + `src/simplify/simplify.cpp`
    （`count_ops` / `simplify` 主流程切片）：
    - 新增公共 `count_ops(expr)`（`visual=False`，覆盖当前核心的
      Rational/Add/Mul/Pow/exp/log/阶乘族节点，按上游 Add 负项与
      `_coeff_isneg`、`fraction(exact=True)` 计数规则实现）和
      `SimplifyOptions`（`ratio=1.7`、`rational=False/True/None`、
      `inverse=False`、`doit=true` 接受但当前核心无延迟节点、可选
      `measure` 回调）及 `simplify(expr)` / `simplify(expr, options)`。
    - 主流程按上游顺序实现：零值短路、`signsimp`、`inversecombine`
      （`inverse=true`）、对非 `Add/Mul/Pow/exp` 节点递归 `simplify` 参数
      并重建（log/阶乘族）、`rational` 的 Float->Rational 转换、
      有理分式 `normal` 与底层重建、`powsimp`、内部 `cancel`（单变量
      `Poly.gcd` 约分、多项式展开；多变量分母为常量时展开否则回退）、
      `_mexpand` 后再 `cancel`、`together`（递归 `gcd_terms`）、
      `shorter` 依 measure 选择候选并受 `ratio` 保护、
      `factor_terms(sign=False)`、`expand_log` 与 `logcombine` 竞争、
      组合函数比值约简、`powsimp(combine='exp', deep=True)` / `cancel` /
      `factor_terms` / `expand_power_exp(expand_mul)` 这一组 `shorter`
      选择、空心 `Mul(Number, Add)` 清理、分母为 Add 时调用
      `radsimp(1/den, symbolic=False, max_terms=1)`、末尾
      `could_extract_minus_sign` 符号规范化和 measure/ratio 回退；
      `rational=None` 时通过 `nfloat` 近似恢复 Float。
    - Float->Rational 基础路径：读取当前核心 Float 的十进制打印串（含
      指数）构造精确分数，用连分数收敛子在 1e-15 容差下取最简有理数
      （支持 `0.5 -> 1/2`、`1.5 -> 3/2`、`0.333333333333333 -> 1/3`），
      并递归替换 Add/Mul/Pow/函数节点；`rational=None` 的恢复阶段把
      Rational/Integer 递归转回 Float，Pow 指数保持不变（`exponent=False`）。
    - 组合函数简化（内部 `comb_simplify_impl`）：对 Mul 中的
      factorial/factorial2 幂按整数参数差进行约分并展开成多项式因子
      （`factorial(n)/factorial(n-1) -> n`、
      `factorial(n+2)/factorial(n) -> (n + 1)*(n + 2)`、
      `factorial2(n+2)/factorial2(n) -> n + 2`）；在包含 binomial 的 Mul
      中按定义重写为 factorial 比值并约分，候选按 `count_ops` 更短才采用
      （`binomial(n+1,k+1)/binomial(n,k) -> (n + 1)/(k + 1)`、
      `binomial(n,k)*factorial(k)*factorial(n-k)/factorial(n) -> 1`）；
      整数阶 Rising/FallingFactorial 展开为乘积。没有引入 gamma 节点，
      因此上游会改写成 gamma 的表达式（如 `factorial(n+m)/(factorial(n)*factorial(m))`、
      `factorial(x+x)`）保留原阶乘/二项式形态，这是当前核心的表示边界。
    - 边界：没有 Abs 节点，`collect_abs` 视为恒等；核心无三角/双曲、
      Piecewise、Sum/Product、Integral、hypergeometric、Bessel、
      KroneckerDelta、非交换乘积与矩阵节点，对应 `trigsimp`、
      `sum_simplify`/`product_simplify`、`bessel/kronecker/hyperexpand`、
      `nc_simplify`、`dotprodsimp` 分支不在当前主流程；无 gamma，所以
      完整 `combsimp`/`gammasimp` 的 gamma 规范化未移植；`sqrtdenest`
      未移植使 `radsimp` 的嵌套根式去嵌套分支只保留恒等检查；`normal`
      在除数为 Number 时使用与 `_unevaluated_Mul` 对齐的 raw Mul，最后
      由空心 Mul 清理恢复求值形态；`rational=None` 的 `nfloat` 仅覆盖当前
      核心递归规则，未模拟 mpmath 高精度 eval；解析器尚未登记
      `simplify` / `count_ops` / `radsimp` 调用语法。
  - `include/symcpp/simplify/radsimp.hpp` + `src/simplify/radsimp.cpp`
    （`radsimp` 主函数切片）：
    - 新增 `radsimp(expr, symbolic=True, max_terms=4)`：实现上游
      `_num` 的 1–4 项根式共轭乘子、`ispow2` 判断（含分数指数分母 2、
      2 的幂指数判断与 `symbolic` 分支）、递归 `handle()`：按
      `fraction` 拆分分子分母、分子递归、指数为整数或底数正时拆分
      `Pow`、Add 分母经 `_mexpand` 后按根式/`I` 分组收集、超
      `max_terms` 回退、超过 4 组且全为整数被开方数时走
      `rad_rationalize`、否则 `_num` 有理化并 `powdenest(mexpand(...))`；
      外层按上游执行 `fraction` 比较、`signsimp`、`Factors` 重组、
      `expand_mul`、`gcd_terms` 比较系数并构造 `_unevaluated_Mul` 对齐的
      raw Mul（合并数字系数、展平嵌套 Mul、排序因子），最终输出覆盖
      `(2 - sqrt(2))/2` 等未求值有理系数结构。
    - 边界：未移植 `sqrtdenest`，`ispow2` 分支只做恒等检查；未移植
      `nsimplify` 的数值识别路径；核心对 `1/(1+I)` 在解析/求值阶段已
      自动有理化，因此该输入无法经过 `radsimp` 保持 SymPy 的未求值
      结构；其余符号/多根式/`symbolic=False`/`max_terms` 路径按上游。
  - 尚未移植或受核心节点阻塞的 simplify 其余部分：`separatevars`
    （依赖尚未移植的一般多项式 `factor`）、`posify`（依赖带假设 Symbol/
    Dummy）、`hypersimp`/`hypersimilar`（依赖 gamma/subs）、`nthroot`
    （依赖 nsimplify、sqrtdenest、solve 与最小多项式）、`nsimplify` 通用
    PSLQ/超越常数识别（当前仅实现 Float 的 base10 有理化基础路径）、
    `trigsimp`/`exptrigsimp`（三角与双曲节点缺失）、`ratsimp`（依赖
    cancel/reduced 全路径）、`sqrtdenest`、`posify`、`nc_simplify`
    （非交换缺失）、`collect_abs`（Abs 缺失）、完整 `combsimp`/`gammasimp`
    （gamma 缺失）、`kroneckersimp`/`besselsimp`/`dotprodsimp`/
    `sum_simplify`/`product_simplify`（对应节点缺失）、`cse_main`、`fu`；
    解析器尚未登记
    `powsimp`/`powdenest`/`fraction`/`numer`/`denom`/`fraction_expand`/
    `numer_expand`/`denom_expand`/`expand_fraction`/`expand_numer`/
    `expand_denom`/`collect`/`rcollect`/`collect_sqrt`/`split_surds`/
    `rad_rationalize`/`logcombine`/`inversecombine`/`signsimp` 函数调用语法，
    当前经 C++ API 调用。
  - 测试与验证：
    - `tests/golden/gen_simplify.py` 生成 `tests/golden/golden_simplify.tsv`
      （98 个表达式 × 15 种标量操作，共 1470 条 `str`/`srepr`）与
      `tests/golden/golden_simplify_fraction.tsv`（98 × 2，共 196 条分子/分母
      的 `str`/`srepr`）；`tests/golden/simplify_runner.cpp` 回放两份黄金；
      `tests/simplify/simplify_api_test.cpp` 覆盖 42 条 API/选项/异常/纯净性
      检查。
    - `tests/golden/gen_simplify_radsimp.py` 生成四份 radsimp 第二切片黄金：
      `golden_simplify_collect_sqrt.tsv`（53 条）、
      `golden_simplify_collect_sqrt_terms.tsv`（53 条 `args`/`nrad`）、
      `golden_simplify_split_surds.tsv`（21 条三元组）、
      `golden_simplify_rad_rationalize.tsv`（26 对分子/分母），共 153 条；
      `tests/golden/simplify_radsimp_runner.cpp` 回放，
      `tests/simplify/simplify_radsimp_api_test.cpp` 覆盖 31 条 API/异常检查。
    - `tests/golden/gen_simplify_logcombine.py` 生成
      `tests/golden/golden_simplify_logcombine.tsv`（118 个表达式 ×
      `logcombine` / `logcombine_force` 共 236 条 `str`/`srepr`）与
      `tests/golden/golden_simplify_inversecombine.tsv`（28 条 `str`/`srepr`）；
      `tests/golden/simplify_logcombine_runner.cpp` 回放，
      `tests/simplify/simplify_logcombine_api_test.cpp` 覆盖 53 条
      API/`force`/嵌套/纯净性检查。
    - `tests/golden/gen_simplify_fraction_expand.py` 生成
      `tests/golden/golden_simplify_fraction_expand.tsv`（49 个表达式 ×
      `fraction_expand`/`fraction_expand_exact`/`numer_expand`/
      `numer_expand_exact`/`denom_expand`/`denom_expand_exact` 共 294 条
      `str`/`srepr`）；`tests/golden/simplify_fraction_expand_runner.cpp`
      回放，`tests/simplify/simplify_fraction_expand_api_test.cpp` 覆盖
      23 条 API/hints/别名/纯净性检查。VM（Ubuntu 22.04，GCC 11.4，Ninja
      Debug）下该切片 golden 294/294、API 23/23 通过；完整 CTest 42/42
      通过（含既有 simplify/radsimp/logcombine/signsimp/expand golden 与
      核心回归）。
    - `tests/golden/gen_simplify_collect.py` 生成
      `tests/golden/golden_simplify_collect.tsv`（165 条 `collect`/
      `collect_exact`/`collect_none`/`rcollect` 的 `str`/`srepr`）；
      `tests/golden/simplify_collect_runner.cpp` 回放，
      `tests/simplify/simplify_collect_api_test.cpp` 覆盖 24 条
      API/字典/回调/纯净性检查；VM 随机差分（seed 20270105，796 条）全部
      通过，完整 CTest 44/44 通过。
    - 本地 Windows MinGW Debug（历史回归）：simplify golden 1470/1470 +
      196/196、simplify_api 42/42、simplify_radsimp golden 153/153、
      simplify_radsimp_api 31/31 通过；同构建下选定回归测试 7/7 通过（核心
      golden、sets golden/API、simplify 两组）。本地全量 CTest 仍受既有
      `tests/utilities/utilities_api_test.cpp` 在 MinGW 缺少 POSIX
      `setenv`/`unsetenv` 影响，未修改该文件。
    - `tests/golden/gen_simplify_main.py` 生成
      `tests/golden/golden_simplify_main.tsv`（247 条：`simplify` 183、
      `simplify_ratio` 4、`simplify_inverse` 5、
      `simplify_rational_true` 9、`simplify_rational_none` 9、
      `radsimp` 37 的 `str`/`srepr`）；`tests/golden/simplify_main_runner.cpp`
      回放，`tests/simplify/simplify_main_api_test.cpp` 覆盖 39 条
      `count_ops`/主流程/选项/组合函数/`radsimp`/纯净性检查。VM
      （Ubuntu 22.04，GCC 11.4，Ninja Debug）下 golden 247/247、API
      39/39 通过，完整 CTest 54/54 通过。
    - VM（Ubuntu 22.04，GCC 11.4，Ninja Debug）logcombine 切片：
      simplify_logcombine golden 236/236 + inversecombine 28/28、
      simplify_logcombine_api 53/53 通过；额外随机差分（seed 20270101，
      330 个表达式 × 2 种 force，共 660 条）660/660 通过；既有 simplify
      golden 1470/1470 + 196/196、simplify_api 42/42、simplify_radsimp golden
      153/153、simplify_radsimp_api 31/31 回归通过。

- `matrices` 切片边界（显式稠密矩阵 basic + det/inverse + eigen）：
  - 已覆盖 `Matrix`（别名 `MutableDenseMatrix`）构造：`Matrix()`/`Matrix([])` 为
    0×0，一维列表构造列矩阵，`(rows, cols, flat)`，二维行列表，`zeros`/`ones`/
    `eye`/`diag`；行/列尺寸不匹配与长度错误文案对齐上游；`Matrix.zeros(0,3)`
    保留 0×3 形状，`srepr` 为 `MutableDenseMatrix(0, 3, [])`。
  - 已覆盖形状与索引：`rows`/`cols`/`shape`/`size`/`empty`/`is_square`/`flat`/
    `tolist`，二维与扁平的 Python 负索引、越界抛 `std::out_of_range`（`Index out
    of range` 文案），单元素 `set`，`copy`（元素句柄不可变，修改副本不污染原矩阵）。
  - 已覆盖 `row`/`col`/`extract`（支持任意行列顺序与负索引）/`reshape`（失败为
    `Invalid reshape parameters r c`）/`transpose`/`T`、`applyfunc`、`trace`（非方阵
    抛 `NonSquareMatrixError()`）、`multiply_elementwise`（形状错文案对齐）、
    `pow(long long)` 与 `pow(ExprPtr)`（整数幂；0 次单位阵，1 次原矩阵，正次幂按
    上游 `_eval_pow_by_recursion_dotprodsimp` 路径递归乘积后逐元素执行 `dotprodsimp`
    的 `expand(deep=True, mul=True, multinomial=True)` 展开，带负幂 Pow 且
    `count_ops >= 6` 时追加 `simplify` 与多项式分母精确约分；负次幂先 `inv()` 再走
    正次幂递归；`operator*` 仍保持原始乘法不展开），`same_shape_and_entries`、
    `equals`（结构不等时用 `simplify` 差值判零）、`is_zero_matrix`、`+`/`-`/一元负/
    矩阵乘/矩阵与标量左右乘/标量除/`==`/`!=`；`ShapeError`/`MatrixError` 与上游错误
    文案对齐。
  - 已覆盖行列式与逆（`sympy/matrices/determinant.py`、`inverse.py`）：
    `det(method="bareiss")` 对 0×0 返回 1、1×1 返回元素、2×2/3×3 使用上游硬编码
    公式（结果经 `dotprodsimp`），4×4 以上使用 Bareiss 分数自由消元（首列选主元，
    按 `expand_mul(x)==0` 判零，行交换累计符号，新元素
    `(pivot*tmp[i,j+1] - mat[pivot,j+1]*tmp[i,0]) / cumm` 后逐元素 `dotprodsimp`，
    行列式为 0 时返回 0）；方法名大小写归一化，`bareis -> bareiss`、
    `det_lu -> lu`，非法方法抛 `std::invalid_argument("Determinant method '<m>'
    unrecognized")`，非方阵抛空消息 `NonSquareMatrixError()`。`minor_submatrix(i,j)`
    支持负索引并复现上游越界 `ValueError` 文案；`minor`/`cofactor`/
    `cofactor_matrix`/`adjugate(method="berkowitz")` 按上游顺序定义，非方阵或
    `cofactor` 的 0×0 矩阵抛空消息 `NonSquareMatrixError()`。`inverse_ADJ()` 先判
    非方阵（`"A Matrix must be square to invert."`）、计算 `det()` 并用假设系统判零
    （`"Matrix det == 0; not invertible."`），返回 `adjugate()/det()`；`inv()` 默认
    委托 `inverse_ADJ()`，在精确/符号矩阵上与上游默认 DomainMatrix 路径输出一致。
  - 已覆盖特征值（`sympy/matrices/eigen.py` 与 `determinant.py::_charpoly`）：
    `charpoly_expr(symbol_name="lambda")` 返回 `det(lambda*I - M)` 的展开表达式；
    精确有理/整数矩阵用 Faddeev-LeVerrier 求系数（主元公式
    `c_k = -trace(M*B_{k-1})/k`、`B_k = M*B_{k-1}+c_k*I`，使用 PythonRational 精确
    有理算术），1×1/2×2 符号矩阵使用 trace/det 闭式（行列式先 `expand_mul`，
    符号名与矩阵内符号冲突时自动加前缀 `_`）。`eigenvals(error_when_incomplete=True)`
    对特征多项式先用有理根定理（清分母后枚举常数项/首项正因数）逐个合成除法提取
    全部有理线性因子；剩余一次/二次多项式按求根公式生成根（二次不可约时用
    `sqrt(discriminant)`，负判别式为复数形式 `±I*sqrt(...)`，保存常数部分 `p`
    与根式部分 `s` 供特征向量扩域计算）；不可约次数 ≥3（或含多个不可约二次因子）
    在 `error_when_incomplete=True` 时抛上游 `eigenvals_error_message`，为 False
    时忽略未分解因子并返回已提取的有理根。结果按 `default_sort_key`（核心
    `detail::sort_key_cmp`）排序为 `std::vector<std::pair<ExprPtr,int>>`，同根
    合并重数。`eigenvects()` 对每个特征值在数域中做 Gauss-Jordan 零空间：有理根
    使用有理数域 `Q`，不可约二次根使用二次扩域 `Q[lambda]/(lambda^2+B*lambda+C)`
    的二元组 `a+b*lambda` 精确运算（含共轭范数求逆），自由变量列取 1 得到基向量，
    再按根的 `p+s` 表示转回表达式；特征向量顺序、`default_sort_key` 排序和零空间
    基顺序与上游一致。`is_diagonalizable(reals_only)` 检查每个特征值代数重数等于
    几何重数（`reals_only` 额外要求所有特征值实，二次根按判别式正负判断）；
    `diagonalize(reals_only)` 在可对角化时按特征向量基顺序拼接 `P` 并构造对角阵
    `D`，并把全为有理数的特征向量按有理 gcd 做 primitive 归一化（与上游
    `eigenvects(simplify=True)` 的 `denom_clean` 一致）；不可对角化抛
    `MatrixError("Matrix is not diagonalizable")`，非方阵抛空消息
    `NonSquareMatrixError()`。`eigenvals` 非方阵抛
    `"<str(Matrix)> must be a square matrix."`，`eigenvects` 非方阵复现上游
    `DMNonSquareMatrixError('not square')` 的 `"not square"` 文案。
  - 打印：`sstr(Matrix)` 按 `MatrixBase._format_str`/`table` 多行右对齐（一行矩阵
    压缩为单行 `Matrix([[..]])`，零维矩阵 `Matrix(r, c, [])`）；矩阵元素按嵌套
    print level 打印，使 Float 的 `full_prec="auto"` 规则与上游一致（矩阵单元格去
    尾零，例如 `1.0` 而非 `1.00000000000000`）；`srepr` 为
    `MutableDenseMatrix(...)`（0×0 为 `[]`，仅一维为 0 的空矩阵带 `(rows, cols, [])`）；
    `latex` 为 `\left[\begin{matrix}...\end{matrix}\right]`（inline 用 `smallmatrix`，
    超过 10 列用 `array`，按 `LatexSettings.mode` 包装）。
  - 边界：当前核心无 `NaN` 节点，`0/0 -> nan` 及会产生 `nan` 的矩阵运算
    （如非零矩阵某些元素除以 0）不支持；零元素除以 0 会抛 `Mul: NaN result is not
    supported in this slice`；`det` 只实现 Bareiss 计算路径（其他上游识别的方法名
    通过校验后走同一路径，符号矩阵在极端情况下可能有等价但结构不同的形式）；未
    实现 `inverse_GE`/`inverse_LU`/`inverse_CH`/`inverse_LDL`/`inverse_QR` 与 DomainMatrix
    路径，Float 矩阵默认 `inv()` 因上游 DM 有精度舍入（如 `-1.9999999999999996`）
    而本实现的 `inverse_ADJ()` 结果与上游 `inv(method="ADJ")` 精确逐位一致；
    4×4 以上矩阵的行列式主元未实现上游 Float 数值最大绝对值选主元分支；
    `charpoly` 上游返回的 `PurePoly`（以及复合域 `ZZ[x]` 的 Poly）未移植，本切片
    以 `charpoly_expr` 返回展开表达式；符号矩阵的 `charpoly_expr` 仅支持 0×0..2×2
    闭式；`eigenvals`/`eigenvects` 当前只支持精确有理/整数矩阵（Float 与符号矩阵
    抛边界异常），且特征多项式必须分解为有理线性因子和至多一个不可约二次因子，
    不可约三次及以上（即使上游可用 Cardano/CRootOf 或高阶根式）抛上游
    `eigenvals_error_message` 或返回已提取部分；有理根搜索使用 64 位整数清分母与
    因数枚举（系数绝对值超过 1e12 或中间溢出抛边界异常），不支持上游
    `eigenvals` 的 `simplify` 自定义函数、`rational=True`、`multiple=True` 与
    `eigenvects(chop=...)`/`simplify=` 回调；`diagonalize` 未暴露上游
    `sort`/`normalize` 参数；`jordan_form`/`left_eigenvects`/`singular_values`/
    `charpoly` 的 Berkowitz 全矩阵方法、正定/半正定判定、双对角化与 QR 等未实现；
    未实现 `ImmutableDenseMatrix`、`MatrixExpr`/`MatrixSymbol`、切片语法、解析器
    `Matrix([...])` 构造、稀疏矩阵与线性方程组。
  - 测试与验证：`tests/golden/gen_matrices_basic.py` 生成
    `tests/golden/golden_matrices_basic.tsv` 101 条（op/a/b/param/sstr/srepr/latex），
    覆盖构造、`zeros/ones/eye/diag`、加减负、Hadamard、矩阵乘、标量乘除、非负整数
    幂、transpose/trace、row/col/extract/reshape、`applyfunc`、符号/有理/根式/复数
    矩阵；`tests/golden/matrices_basic_runner.cpp` 回放，101/101 通过（含 0×3 空矩阵
    形状编码通过专用 `empty_matrix` 用例覆盖）；`tests/matrices/matrices_basic_api_test.cpp`
    覆盖 69 条 API/异常/打印/纯性检查，69/69 通过。`tests/golden/gen_matrices_det.py`
    生成 `tests/golden/golden_matrices_det.tsv` 132 条，覆盖 0×0..5×5 行列式、
    Bareiss/零主元/奇异/有理/根式/复数/符号/Float 矩阵、方法名与别名、余子式/
    伴随/代数余子式/子式、0×0..3×3 逆与 `inverse_ADJ`、负整数幂；
    `tests/golden/matrices_det_runner.cpp` 回放，132/132 通过；
    `tests/matrices/matrices_det_api_test.cpp` 覆盖 66 条 API/异常/边界/Float 矩阵
    打印检查，66/66 通过。`tests/golden/gen_matrices_eigen.py` 生成
    `tests/golden/golden_matrices_eigen.tsv` 173 条，覆盖 0×0..5×5 精确有理矩阵与
    1×1/2×2 符号矩阵的 `charpoly_expr`、排序后的特征值与重数（有理、根式、复数、
    重根）、`eigenvects` 特征向量与基、`is_diagonalizable`、`diagonalize` 的 P/D
    以及符号名冲突重命名；`tests/golden/matrices_eigen_runner.cpp` 回放，
    173/173 通过；`tests/matrices/matrices_eigen_api_test.cpp` 覆盖 49 条 API/异常/
    边界检查，49/49 通过。VM（Ubuntu 22.04，GCC 11.4，Ninja Debug）完整 CTest 60/60
    通过。
- `solvers` 切片边界（接口完成，覆盖 equations / inequalities / ode 三个子模块的首切片）：
  - **equations**：
    - `solve(equation, symbol)`：把 `equation == 0` 作为目标，支持线性方程（含符号
      系数 `a*x+b`、其他符号常数 `x+y`、有理系数与分式）、分式方程通分与增根剔除
      （`(x**2-1)/(x-1)` 返回 `[-1]`，`1/x-2` 返回 `[1/2]`）、Q 上一元多项式
      （有理根定理 + 合成除法提取有理线性因子，剩余二次因子用求根公式，负判别式
      经 `sqrt` 产生 `±I*sqrt` 分支，重根去重），以及 `sqrt`/`log`/`exp(x)` 简单
      反演与回代验证；解集按 `default_sort_key` 排序（与上游 `ordered()` 顺序一致）。
      `solve(equation)` 自动从表达式中收集唯一自由 Symbol。
    - 线性方程组 `solve(equations, symbols)`：展开后逐项分解为各符号的一次系数与
      常数项，构造增广矩阵做高斯-约当消元（快速零判定 + `simplify`），返回
      `std::vector<SolutionMap>`（`SolutionMap = std::map<std::string, ExprPtr>`）；
      唯一解返回单元素列表，不相容返回空列表；欠定系统与含变量分母/非线性系统抛
      `SolverNotImplementedError` 边界。符号系数方程组如 `a*x+y=1, x-b*y=0` 返回
      `x=b/(a*b+1), y=1/(a*b+1)`；上游 `solve([...])` 返回字典/列表的约定在 C++
      中以上述类型承载。
    - 边界：上游 `solveset`/`linsolve`/`nonlinsolve`/`solve_linear_system`（矩阵增广
      接口）/`polysys`/`diophantine`/`rsolve`/`pde`/`simplex` 等未移植；核心无
      `Eq`/关系式节点，调用方传入 `lhs - rhs`；上游 `solve` 的 `dict`/`set`/
      `exclude`/`check`/`simplify`/`rational`/`manual`/`particular`/`quick`/
      `cubics`/`quartics`/`quintics` 等 flags 未暴露；Q 上不可约三次及以上多项式
      （`x**3-2`、`x**4+1` 等）、多个不可约二次因子、符号系数二次方程抛
      `SolverNotImplementedError("No algorithms are implemented to solve equation
      <expr>")`；`exp(k*x)`（`k != 1`）周期分支未实现并抛边界异常；一般分数幂与
      非 `sqrt`/`exp`/`log` 函数节点不支持；有理根搜索使用 64 位整数清分母与因数
      枚举（系数超过 1e12 或溢出抛边界异常）；内部候选替换验证仅覆盖 Add/Mul/Pow/
      exp/log 节点。
    - 测试：`tests/golden/gen_solvers_equations.py` 生成 `golden_solvers_equations.tsv`
      72 条（线性/符号系数/有理方程/多项式/根式/exp/log/自动符号推断），
      `solvers_equations_runner.cpp` 回放 72/72 通过；
      `tests/solvers/solvers_equations_api_test.cpp` 71 条检查 71/71 通过。
      `tests/golden/gen_solvers_systems.py` 生成 `golden_solvers_systems.tsv` 9 条
      线性方程组（含符号系数、不相容、3×3），`solvers_extras_runner.cpp` 回放
      9/9 通过；`tests/solvers/solvers_extras_api_test.cpp` 覆盖系统边界检查。
  - **inequalities**：
    - `solve_univariate_inequality(expr, symbol, RelationalOp)`：支持 Q 上一元有理
      函数不等式（分子/分母多项式均需有有理线性根分解；重根允许；二次剩余因子
      无实根允许，存在无理实根抛边界），按所有临界点分割实轴、取区间中点与临界点
      精确有理求值构造符号表，返回核心 sets 集合：有界区间（`Interval`/`Interval.open`/
      `Lopen`/`Ropen`）、有限点集（`FiniteSet`）、`EmptySet`、`UniversalSet`；
      定义域外分母零点自动排除；`==` 返回分子根有限集；`!=` 返回
      `Complement(UniversalSet, FiniteSet(...))`；解集为两个无界射线时返回
      `Complement(UniversalSet, 有界补集)` 作为核心 sets 可表达的等价表示（打印与
      SymPy 的 `Union(Interval.open(-oo,...))` 不同，见边界）。
    - `reduce_inequalities(pairs, symbol)`：把多个不等式合并为统一符号表求交（可把
      两个无界半直线合并为有界 `Interval` 等），空列表返回 `UniversalSet`。
    - 边界：核心 sets 无 `Infinity`/`-oo`，`Interval` 端点仅支持有限实数
      （Integer/Rational/Float），因此单个无界半直线解集（如 `x <= 1`、
      `x**3-x <= 0`）抛 `SolverNotImplementedError`；无理端点（如 `x**2-2 < 0` 的
      `±sqrt(2)`）不可表示抛边界；核心无 `Relational`/`Abs`/`Piecewise` 节点，
      调用方以 `lhs - rhs` 加 `RelationalOp` 枚举传参，未移植 `reduce_abs_inequality`/
      `solve_poly_inequality(Poly, rel)` 的 Poly 接口与 relational 布尔输出；高次
      不可约多项式（不能全部分解为有理线性因子）抛边界。
    - 测试：`tests/golden/gen_solvers_inequalities.py` 生成
      `golden_solvers_inequalities.tsv` 18 条（有界区间/开闭端点/重复根/空集/
      分式极点/等式有限集），`solvers_extras_runner.cpp` 回放 18/18 通过；
      `tests/solvers/solvers_extras_api_test.cpp` 含补集表示、半直线/无理根边界与
      `reduce_inequalities` 检查。
  - **ode**：
    - 核心没有 `Function`/`Derivative`/`Eq` 节点，ODE 子模块以右端形式暴露
      `dsolve(rhs, x, y [, constant])`（表示 `dy/dx = rhs(x, y)`，返回以显式积分
      常数 `C1` 或自定义 Symbol 为参数的 y 的表达式向量），内部实现基础原函数
      `integrate_basic`（常数、多项式幂、`x**-1 -> log(x)`、`a*x+b` 的指数函数、
      `x*log(x)-x` 以及线性组合/常数倍）。
    - 支持的 RHS：独立于 y 的表达式（积分得 `C1 + ∫f dx`，包括多项式、常数、
      `a`、`exp(x)`、`exp(a*x)`）；齐次线性 `p(x)*y`（`y = C1*exp(∫p dx)`，包括
      `y`、`a*y`、`x*y`、`x**2*y`）；常系数线性仿射 `a*y+b`（`a,b` 与 x,y 无关，
      解 `C1*exp(a*x) - b/a`，包括 `y+1`、`2*y+4`、`y-1`、`a*y+1`）；`y` 常数项
      缺失时退化为齐次分支；`exp(k*x)` 的积分支持常系数 k。
    - 边界：未移植上游 `dsolve` 对 `Eq/Derivative/Function` 表达式节点的输入输出、
      `classify_ode`/`checkodesol`/`ode_order`/`homogeneous_order`、高阶 ODE、
      非线性/可分离方程、非齐次变系数一阶线性 ODE（如 `y'=x*y+1`）、积分因子法、
      ODE 分类与隐式解；不支持核心未移植函数（三角/双曲/Abs/gamma 等）与 `x` 为
      因变量以外的未知函数；RHS 定义域/singular 分支未做检查。
    - 测试：`tests/golden/gen_solvers_ode.py` 生成 `golden_solvers_ode.tsv` 16 条
      （从 SymPy `dsolve(Eq(Derivative(y(x), x), rhs), y(x))` 提取显式 RHS），
      `solvers_extras_runner.cpp` 回放 16/16 通过；
      `tests/solvers/solvers_extras_api_test.cpp` 含自定义常数、非线性/变系数边界
      与参数检查。
  - 完整验证：VM（Ubuntu 22.04，GCC 11.4，Ninja Debug）完整 CTest **66/66**
    通过；solvers 相关测试为 equations golden 72/72 + systems 9/9 +
    inequalities 18/18 + ode 16/16，equations API 71/71，extras API 59/59。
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

## 最后四个接口（series / limits / integrals / codegen）

- `series`（`include/symcpp/series/series.hpp`、`src/series/series.cpp`）：
  核心没有 Order 节点，`Series` 显式保存表达式、符号与截断阶数，提供
  `removeO()`、`sstr()`、`truncate`、`add/sub/neg/mul/div/pow_int/derivative/integral`
  与运算符重载；`series(expr, symbol, n=6)` 在 0 处展开，支持常数、Add/Mul、
  有理系数多项式、整数幂（含负幂求逆）、非整数有理幂
  `exp(r*log(1+u))`、`exp(g)`（常数项 0，由 `y'=g'y` 递推）与 `log(1+u)`
  （积分 `u'/(1+u)`）；`series_around` 只支持展开点 0。边界：`exp` 常数项非 0、
  `log` 常数项非 1、幂底常数项非 1、负幂/零常数项求逆、非有理指数、
  非零展开点均抛 `SeriesError`；`Series::sstr()` 保持核心多项式降序打印再附
  `+ O(...)`，与 SymPy series 对象的升序打印顺序不同，golden 比较 `removeO()`
  的 sstr/srepr/latex。边界加固：`Series` 显式构造函数也会按阶数截断并拒绝不可展开式；
  `Series` 四则运算检查左右符号一致；整数/有理指数的 p/q 超出 `long long`
  时抛 `SeriesError` 而非 `std::out_of_range`。测试：golden 25/25、API 41/41。
- `limits`（`include/symcpp/series/limits.hpp`、`src/series/limits.cpp`）：
  `limit(expr, symbol, point, direction=Both)` 及 `limit_left`/`limit_right`，
  支持有限有理点；把表达式拆成分子/分母后做最多 12 步 L'Hôpital 消去 0/0，
  可求多项式、有理函数、exp/log 在有限点的有限极限。边界：核心无
  Infinity/-oo，发散到 ±oo 的极限、非有理端点与 `oo` 展开点抛 `LimitError`；
  方向参数在当前连续函数切片不区分左右（保留接口）。边界加固：代入产生
  ComplexInfinity（如 `exp(1/x)`、`exp(-1/x**2)` 在 0 点）、`log(0)`、
  幂中出现无限/不定式（`(1+x)**(1/x)`）、`0**0`（`x**x`）以及未约化零底幂
  （`x**y`）统一抛 `LimitError`，不再泄露 `exp(zoo)` 或底层 `std::exception`。
  测试：golden 20/20、API 21/21。
- `integrals`（`include/symcpp/integrals/integrals.hpp`、`src/integrals/integrals.cpp`）：
  `integrate(expr, symbol)`、`integrate_rational`、`integrate_definite`；
  支持多项式单项式、线性分母有理式 `1/(a*x+b)`、线性换元 exp/log、
  `x*exp(a*x+b)` 分部积分，以及有限有理端点定积分（代入上下限相减）。
  边界：核心无 Function/Integral 节点，不返回未求值积分对象；高次分母部分分式、
  一般有理函数积分、三角/双曲/特殊函数、符号端点、无穷区间与分部积分高阶
  模式抛 `IntegralError`；积分常数取与 SymPy 对应的规范原函数。边界加固：
  `integrate_definite` 检查原函数中的 log 参数必须两端点为正、负幂分母必须
  两端点同号且非零，从而拒绝跨极点或端点奇异（如 1/x 在 [-1,1]/[0,1]、
  1/x**2 在 [-1,1]、1/(x-1) 在 [0,2]、log(x) 在 [0,1]）并抛 `IntegralError`，
  不再静默给出错误的有限值或泄露底层异常；积分内部整数指数溢出也转为
  `IntegralError`。测试：golden 18/18、API 27/27。
- `codegen`（`include/symcpp/codegen/codegen.hpp`、`src/codegen/codegen.cpp`，
  `include/symcpp/printing/codegen.hpp` 为兼容页面的转发头）：
  `codegen::ccode(expr)` 与 `codegen::pycode(expr)` 按 SymPy ccode/pycode
  格式输出整数、有理数、Float、符号、加减乘除、pow/sqrt、exp/log、I/E/pi；
  边界：三角函数、双曲、gamma、导数、积分、矩阵、关系/布尔、未映射函数节点
  抛 `CodegenError`。边界加固：Python 打印为有理底、负数底、嵌套幂、Add/Mul
  指数与负半次幂补齐括号并改写 `1/math.sqrt(...)`；C 打印产物分母不再误加
  `.0`（`1/(x*y)`），并支持 SymPy 的立方根 `cbrt(...)` 特例。测试：
  golden 45/45、API 41/41。

四个接口完成后完整验证：VM（Ubuntu 22.04，GCC 11.4）完整 CTest **74/74** 通过。

全量测试计数口径（按 74 个 CTest 目标的实际输出汇总，可直接复现，替代早期
未写明范围的历史局部累加值 `4713`/`794`）：
- 输出对照 golden（各 golden runner 打印的全部 `X/Y passed` 行求和，含
  `str`/`srepr`/LaTeX/设置矩阵与 `evalf` 数值对照，不含 `assumptions`）：
  **14,893 / 14,893** 通过（38 个目标）；
- 假设属性 golden（`golden`/`elementary`/`combinatorial` 三个 `assumptions` 测试
  的 `X/Y passed` 合计）：**24,128 / 24,128** 通过；
- 直接 API 断言（31 个 `*_api` 测试二进制，按每个目标只取一种输出格式计一次：
  优先 `X/Y passed`，否则 `passed X/Y`，否则 `N checks passed`；含
  `ntheory_api` 106、`domains_api` 150、`polytools_api` 169 这类只打印
  `N checks passed` 的目标）：**2,128 / 2,128** 条全部通过；
- `capi_smoke`（输出 `capi smoke: ok`）与 `robustness`（输出 `robustness: ok`，
  内含敌意/边界根源回归断言集）为独立专项测试目标，通过但不在上述 `N/M` 求和内。

## 深度加固与资源预算汇总（第 3–9 批根源修复）

本节汇总在边界攻击/敌意 fuzz 与通读源码过程中定位并根源修复的问题，以及为
防止无 Swap 小内存机器出现 OOM-kill（SIGKILL 无法被 `try/catch` 捕获）和长任务
挂死而设定的显式切片预算。所有超预算路径均抛受控异常（C ABI 映射为非 `SYM_OK`
的 `sym_last_status()`），不做外层 try/catch 吞错糊弄。

| 范围 | 根因修复与对齐上游的行为 | 资源预算 / 边界 |
|---|---|---|
| 大整数开方 `isqrt_int` | 原直接调 Boost `eval_integer_sqrt` 逐位非恢复开方（O(N²)），高精度 `Float('1e100000')**(1/10**23)` 反复调用时单次 25s+；改为 mpmath `isqrt_fast` 结构的 Newton 倒数开方（`bitlen > 1024` 精度倍增 Newton，小整数保留精确 `sqrt`），末步用纯增量 `s²` 比较加减精确校正到 `floor(sqrt(x))` | 20,000 随机大整数与 Boost 结果一致；该 `Float` 幂在 Release 约 4s 完成（上游纯 Python mpmath 约 6.4s，字符串逐位一致） |
| 整数幂与精确开方 | `pow_int` 位长预算与平方累乘、`exact_nth_root` Newton 化 | `pow_int` 20M-bit 预算 |
| `mpf` 工作精度与指数 | `mpf_log_hypot` 原 `prec + extra - min_exp` 裸加减溢出，改 checked 指数运算并夹紧工作精度；`ln2/pi/ln10/e` 常数表内部预留 guard bits 不被护栏误拒；`agm_fixed`/`exp_series` 的迭代次数与 `v*v` 平方耗时经纯 Python mpmath（无 gmpy2）实测对照确认与上游一致且 SymC++ 快 1.5–2.2 倍（非移植 bug，保持上游公式不改） | `kMaxMpfWorkPrec = 2,000,000` bit 工作精度上限（覆盖 `mpf_sqrt/pow_int/ln/exp/atan/atan2/pow/log_hypot/cos_sin/constant_mpf`；不影响 `Float('1e100000')` 的 332,199 bit 与 `evalf` 10 万 dps）；`mpf_to_str` 小数位 `1..1,000,000`；`evalf` `n <= 100,000`、`maxn <= 1,000,000` |
| 哈希与十进制位数热路径 | `num_digits_int` 原对大整数 `convert_to<std::string>()` 求十进制位数（O(dps²)，`1e100000`/`2e5`/`4e5` 实测 81ms/367ms/1282ms），改 `msb+1` 估位数 + `pow_int(10, est)` 精确校正一次；`decimal_to_rational` 尾数改分治解析；`Rational::hash`/`Float::hash` 原每次把大整数转十进制字符串再逐字符 mix，改基于 limb 的 `std::hash<cpp_int>`（与 `==` 一致）；`parse_decimal` 指数先剥前导零再判位数 | 见解析器/Float 4,300 位与 100 万位上限；`Float('1e1000000')` 构造瞬时完成且 `_prec == 3,321,935` 与上游一致 |
| 字符串往返与 64 位截断 | `Matrices`/`integrals`/`integerring`/`rationalfield` 中 `std::stoll(r.p_str())`、`p_str()=="0"` 等字符串中转全部改为直接读 `Rational` 内部 `p/q`（`cpp_int`）做范围比较后 `convert_to<long long>()`；超 signed 64 位仍抛原有异常类型与原文案（`MatrixError`/`BaseCoreError`），彻底避开 Boost 超范围 `convert_to` 静默按模 \(2^{64}\) 截断与 `stoll` 异常类型漂移 | `ZZ`/`QQ` 域 64 位存储、`Matrix` 有理特征多项式系数 64 位、`Matrix` 整数幂指数 64 位（同既有契约） |
| `PyValue` 深链析构栈溢出 | 原 `SequenceData` 默认析构按 `shared_ptr` 嵌套深度递归释放，构造 10 万/50 万层深链离开作用域即 `stack-overflow`（`repr`/`compare` 的 512 深度护栏挡不住析构）；改为自定义 `~SequenceData()` 在堆上用 `pending` 栈迭代拆链：仅当子链 `use_count()==1` 时接管并先 `reset` 子引用再释放节点，共享子树安全降引用，公开头布局不变 | `repr`/`str`/`compare` 深度上限 512（超限抛 `UtilitiesError`）；任意深度深链析构无栈溢出、无泄漏（ASan+LSan `detect_leaks=1` 验证 30 万层交替链与 10 万层共享子树深链） |
| 布尔代数 `boolalg` 越界与移位 UB | `convert_to_vars_sop/pos/anf` 按位列表长度循环直接 `variables[n]`，上游 Python 此处抛 `IndexError` 而 C++ 越界读；实测 `SOPform({}, {0})`、`bool_minterm({1,0,1}, {x})` 等 4 入口在 Release 下 3 个 SIGSEGV、1 个野指针 SIGABRT。已根源修复为超 `variables.size()` 抛 `BaseCoreError("tuple index out of range")`；`check_pair`/`rem_redundancy` 补行宽相等判断；`ANFform` 与 `simplify_logic` 的 `1 << n` 移位在移位前判上限杜绝 `size_t` 移位 UB | 真值表/组合枚举 16 变量上限、显式位列表 `SOPform` 位宽 65,536、输入项列表 4,096、Quine-McCluskey 项数 16,384、支配矩阵 16M 格、`ANFform` 16 变量、`integer_to_term` `bits <= 1,000,000` |
| 求和分组比较器 `Add::make` | 原用 `std::map<ExprPtr, NumVal, SortKeyLess>` 做同类项分组，`SortKeyLess` 走无缓存的 `default_sort_key` 全键比较：每次 map 查找/插入都重建 KeyInfo，内部还对 Add 调 `as_ordered_terms`（再建多个 `SortKeyLess` map 并排序）、对数字调 `number_str` 转十进制串；expand 构造千项 Add 时放大成千万次比较。上游 SymPy `Add.flatten` 只用哈希 dict 分组、最后按 `Basic.compare` 排序；C++ 的 `Basic::compare` 已是覆盖全部 35 个 `NodeKind` 的结构全序（无平局）。改为 `std::map<ExprPtr, NumVal, BasicCompareLess>` 分组后最终排序比较器不变，语义一致 | 敌意 `limit(e, x, 2)` 复现中 `sort_key_cmp` 调用 10,870,558 → 3,481 次；`simplify(sub)` 1029 → 298 ms，`limit` 2063 → 397 ms（Release），ASan+UBSan 实测 6.95 s（fuzz 驱动器 AST 模式 run alarm 相应上调至 15 s） |
| 数论 `nextprime` 扫描预算 | 原 `nextprime(n, ith)` 对 `ith` 无上限，`ith=10^12` 会执行万亿次素性测试挂死（`ith <= 0` 与 64 位溢出原已拦截）；补 `ith` 扫描预算。另实测 `n < 2` 时 `ith=1..6` 矩阵与冻结 SymPy `[2,3,5,7,11,13]` 完全一致 | `nextprime` `1 <= ith <= 100,000`（`composite` 上限 5,000,000、`kSieveLimit = 20,000,000` 维持不变） |

### 第 6 批：整数底完全幂检测的根因修复

| 范围 | 根因与修复 | 验证与边界 |
|---|---|---|
| `powsimp` 完全幂分解 `perfect_power_decomposition`（`src/simplify/powsimp.cpp`） | 原用 `for (p = 2; p <= tmp/p; ++p)` 试除分解整数底的最大完全幂指数：对接近 \(2^{63}\) 的素数底（如 9223372036854775783）需约 \(3\times10^9\) 次取模，`powdenest(9223372036854775783**x)` 在 Debug 下耗 28.5 s 且结果不变（算法级 DoS 面）。改为遍历小素数指数表 `{2,3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61}`，对每个指数反复调用 `detail::exact_nth_root` 提取（`p > msb(n)` 提前终止），未提取到的剩余底保持原样 | 同一调用 28.5 s → 0.8 ms；与冻结 SymPy 对照 11 个定点 + 65 个随机完全幂（含 64**x → 2**(6*x)、36**x → 6**(2*x)、72**x 不变、2**x\*4**x → 2**(3*x)、64\*\*(1/3) → 4）65/65 一致；`tests/core/robustness_test.cpp` 第 6 批回归断言锁定 |
| `expand` 大整数完全幂检测 `perfect_power_integer`（`src/core/expand.cpp`，`n > LLONG_MAX` 分支） | 原对 `e = bitlen-1 … 2` 的每个指数（合数也算）各做一次 `exact_nth_root` Newton 开方；先改为素数指数反复提取仍有每素数一次大整数牛顿的开销（65536 位耗 205 s）。最终移植冻结 SymPy `_perfect_power`：① 用筛出的小素数试除到 `tf_max = bitlen/27 + 24`，得到各素因子重数并取 `gcd`，`gcd == 1` 立即否定，`gcd > 1` 时只试 `g` 的素因子；② 无小因子（`g == 0`）时底数 \(\ge tf\_max\)，指数上界为 `bitlen / log2(tf_max)`；`p <= bitlen/40` 走 `exact_nth_root`，更大的 `p` 由 `2^(log2(n)/p)` 的 double 取整给出唯一候选底（容差 0.05，比上游 0.01 更宽，仅增加验证次数不会漏判）再做 `pow_int` 精确验证；含上游 `rem < tf_max^(p+2)` 提前退出 | `expand_log(log(2**b+1))` Debug：2048 位 2.3 ms、4096 位 11.1 ms、8192 位 60.3 ms、16384 位 327.5 ms、32768 位 1757 ms、65536 位 9.6 s（本轮起点为 496 ms / 597 ms / 4.1 s，65536 位原需数分钟；冻结 SymPy 同规模 1.7 / 2.5 / 8.7 / 58.7 / 218 / 1141 ms，差距来自 Debug 构建与 `cpp_int` 乘法常数）；40 例随机/完全幂 + 60 例对抗样例（小因子重数 gcd、大素数底、大素数指数 41/101/997、`b^64`、非完全幂边界、随机 512–2048 位）与冻结 SymPy 逐字符 100/100 一致 |
| 精确开方 `exact_nth_root` 初值与收敛（`src/core/numbers.cpp`） | 原初值 `2**(msb(v)/n + 1)` 最多可达真根 ~4 倍；n 次根 Newton 步在远点以 `(n-1)/n` 线性收敛，需 \(\sim n\ln(x_0/r)\) 步，超过 200 步上限后返回 `false`（假阴性）且每次白算 200 次大整数 `pow_int`：实测 `(nextprime(2**65))**997`（64805 位底幂）被 `expand_log` 与有理幂求值漏判。改为用顶 64 位求 `log2(v)/n`，取 2^-28 相对余量构造严格上界初值，Newton 二次收敛（约 log2(bitlen) 步），去掉 `diff<2` 提前退出改为 `next >= x` 的整数不动点终止 | 该 997 次幂用例与冻结 SymPy 一致（`997*log(36893488147419103363)`），`**(1/997)` 精确求根得到 65 位素数底；全量 CTest 74/74 通过（本地 Windows Debug，9.97 s）；`tests/core/robustness_test.cpp` 第 6 批断言锁定 `powdenest`、`expand_log` 与有理幂求值三处 |

### 第 7 批：`factorint` 与多项式积分性能根因修复

| 范围 | 根因与修复 | 验证与边界 |
|---|---|---|
| `factorint` 63 位分解（`src/ntheory/factor_.cpp`、`primetest.cpp`、`ntheory_internal.hpp`） | 基准 `1000000007*1000000009` 原耗时 29.3 ms（SymPy 单次 0.24 ms）：① `is_prime_i64` 走 `cpp_int` 的 Miller-Rabin；② `pollard_rho` 每步用 `cpp_int` 做 `x*x+c mod n` 并每步 `gcd_big`（Floyd 双步）；③ 缺少 SymPy 在 rho 之前的 Fermat 平方差试探。修复：在 `ntheory_internal.hpp` 增加 `mul_mod_u64`/`add_mod_u64`（`unsigned __int128`，MSVC 等无 128 位编译器回退 `cpp_int`）、`pow_mod_u64`、`gcd_u64` 与 `isqrt_u64`；`is_prime_u64` 改用 7 个确定性基的 64 位 Miller-Rabin；`pollard_rho` 改为原生 64 位 Brent rho（128 步批量 gcd + `g == n` 时从 `ys` 逐步回放）；`factor_rec` 在平方检测后先做 3 步 Fermat 平方差分解（对应 SymPy `factorint` 的 Fermat 试探） | 基准 `factorint_semiprime` 29 345.5 → 4.46 µs（约 6 580×）；远离因子半素数走 Brent rho 路径 267–389 µs（原实现约 29 ms 量级）；与冻结 SymPy 交叉验证 217 个输入（边界、近/远素数乘积、平方/立方/素数幂、随机 63 位）全一致；`isprime` 873 个随机/构造值全一致；`nextprime(10**12, 100)` 2 367 → 295 µs（顺带收益）；`tests/core/robustness_test.cpp` 第 7 批断言锁定 |
| `integrate` 多项式反导数（`src/integrals/integrals.cpp`） | `integrate()` 对所有结果无条件调用完整 `simplify()`：多项式反导数 `x**3/3 + x**2 + x` 上 1 279 µs 中 1 209 µs 耗在 `simplify`（`cancel`/`together`/`factor_terms`），且被 `factor_terms` 提公因式成 `x*(x**2/3 + x + 1)`，与 SymPy `integrate` 的展开形式不一致。新增 `is_expanded_polynomial_in()`：当 `integrate_inner` 的结果已是关于积分变量的规范展开多项式（Add 各单项或单项式均能通过 `monomial_degree` 判定）时直接返回，不再跑完整 `simplify()`；非多项式分支（对数、指数、乘积等）保持原路径 | 基准 `integrate_poly` 1 292.1 → 29.2 µs（约 44×），输出从 `x*(x**2/3 + x + 1)` 变为与 SymPy 一致的 `x**3/3 + x**2 + x`；`integrate_definite` 311.8 → 13.6 µs（约 23×，同样复用该路径）；全量 CTest 74/74 通过；`tests/core/robustness_test.cpp` 第 7 批断言锁定 |

### 第 8 批：SymPy 风格缓存框架（`sympy/core/cache.py` 的 C++ 等价实现）

| 范围 | 设计与实现 | 验证与边界 |
|---|---|---|
| 通用缓存框架（`include/symcpp/core/cache.hpp`、`src/core/cache.cpp`、`src/core/cache_internal.hpp`） | 移植 `@cacheit` 的语义：`detail::MemoCache<Key, Value, Hash, Eq>` 提供有界 LRU（`std::list` + `std::unordered_map`）与 `CacheInfo(hits, misses, maxsize, currsize)`；进程级注册表登记每个缓存，公开 `cache_enabled()`、`cache_debug()`、`clear_cache()`、`print_cache(ostream)`、`print_cache()`、`format_cache()`、`cache_info(name)`、`cache_names()`。配置从环境变量读取一次：`SYMCPP_USE_CACHE=yes|no|debug`（默认 `yes`，非法值抛 `runtime_error`）、`SYMCPP_CACHE_SIZE=N|None`（默认 1000，`None` 无界，`0` 禁用；非法值抛 `runtime_error`）；`debug` 模式每次命中都重新计算并比较结果，不一致抛 `runtime_error("Returned values are not the same")`。异常不写入缓存（计算抛异常时保持原调用栈传播）。按用户决定**不提供线程安全**：缓存为进程级全局、无锁，调用方须单线程或自行加锁（与 `Basic::assumption_cache_` 的既有约定一致） | 7 个 CTest 变体（`cache_api` 默认、`nocache`、`size_zero`、`small` LRU 容量 3 淘汰、`debug` 校验及故意返回不一致探针必须抛异常、`bad_size`/`bad_use` 非法配置必须非零退出）；全部通过。`tests/core/cache_api_test.cpp` 还覆盖未知缓存名抛 `std::out_of_range`、`clear_cache()` 清零统计并强制重新计算、`print_cache` 输出格式 |
| 结构哈希缓存（`include/symcpp/core/basic.hpp`、`src/core/basic.cpp` 及各原子 override） | `Basic` 增加 `mutable bool hash_cached_` 与 `mutable std::size_t hash_cache_`；`hash()` 改为非虚入口，首次计算后缓存，原各节点哈希实现改名为 `compute_hash()` override（`Symbol`/`Rational`/`Float`/`ImaginaryUnit`/`Exp1`/`Pi`/`ComplexInfinity`/布尔常量），组合节点仍递归组合子节点哈希 | 结构相等且指针不同的表达式哈希一致、重复 `hash()` 稳定；全量 CTest 81/81 通过。测试版按用户要求不保留 ABI 兼容（`Basic` 对象布局变更，所有 TU 重编） |
| 构造器缓存（`Symbol`、`Integer`、`Rational`、`Pow`、`exp`、`log`、`Add`、`Mul`、`factorial`/`subfactorial`/`factorial2`/`RisingFactorial`/`FallingFactorial`/`binomial`） | 对应 SymPy `Symbol.__xnew_cached_`、`Integer/Rational/Pow/AssocOp.__new__`、`DefinedFunction.__new__` 与阶乘族构造器的 `@cacheit`。键为输入指针/值并**在键中持有 `ExprPtr` 强引用**（防止输入节点销毁后地址复用导致错误命中）；`Add::make`/`Mul::make` 以 `std::vector<ExprPtr>` 指针序列为键，`Integer`/`Rational` 以 `cpp_int`/`(p,q)` 值对为键，`Symbol` 以名称为键。命中时返回同一节点（提升 `eq()` 指针快路径命中率与构造共享） | `Symbol` 重名返回同指针；`Integer/Rational/Pow/exp/log/Add/Mul/factorial/...` 重复调用返回同指针；`clear_cache()` 后重置为重新分配；`Rational(2,4)` 与 `Rational(1,2)` 键不同但结构相等且打印 `1/2`；`log::make(null)` 抛 `BaseCoreError` 且不污染缓存；`cache_api_small` 验证 LRU 淘汰顺序 |
| 顶层纯函数缓存（`expand`、`simplify`、`logcombine`、`inversecombine`、`signsimp`、`powsimp`、`powdenest`、`radsimp`、`factor_terms`、`gcd_terms`、`series`、`limit`、`integrate`、`integrate_rational`、`integrate_definite`、`solve`、`evalf`） | 包括 `expand_log/expand_mul/...` 等包装器（它们最终走 `expand(expr, options)` 的缓存）。键包含 `ExprPtr` 与全部影响语义的选项字段：`ExpandOptions` 全部 16 个选项、`SimplifyOptions` 的 `ratio/rational/inverse/doit`（自定义 `measure` 函数对象无法安全比较，此时显式旁路缓存）、`PowsimpOptions(combine/deep/force)`、`powdenest(force)`、`radsimp(symbolic/max_terms)`、`factor_terms`/`gcd_terms` 各布尔项、`series(expr,symbol,n)`、`limit(expr,symbol,point,direction)`、`integrate` 的参数/上下限、`solve(equation,symbol)`、`evalf(expr,n,maxn,chop,strict)`；`series` 值带专用调试比较器（order + symbol + removeO 结构相等），`solve` 向量逐元素 `eq` 比较。`simplify(expr)` 与 `solve(equation)` 改为转发到缓存重载，保证单参数/双参数入口共享缓存 | 选项不同不会串缓存（`expand` 不同选项 `currsize>=2`；`expand_log(log(2*x))` 返回 `log(2) + log(x)` 而 `expand_mul` 保持 `log(2*x)`；`series` 阶数、`evalf` 精度、`logcombine` force 均分键）；抛异常的调用（`expand` 非法 modulus、`limit(1/x,x,0)`）不得缓存；`simplify` 自定义 measure 每次调用都执行且不改变默认缓存；`solve(equation)` 复用 `(equation,symbol)` 缓存。`integrate_rational` 的 `x**-1 -> log(x)` 等结果由原有 golden 测试复核 |
| 性能与回归验证 | 24 项微基准（VM Linux/Release `-O3 -DNDEBUG`，Boost 1.74，无 GMP）：开启缓存后热循环相对缓存前 C++ 几何平均加速 **19.38×**，24/24 项均更快（如 `simplify_rat_mix` 1024.29→2.16 µs、`solve_cubic` 79.57→0.55 µs、`expand_log_2pow2048_plus1` 323.88→6.22 µs、`series_exp12` 915.44→13.44 µs、`matrix_det5` 137.09→10.96 µs）。`clear_cache()` 强制每次都 miss 的冷路径下，构造器/内部递归缓存仍使多项算法优于无缓存（如 `expand_multinomial12` 303.6→156.7 µs、`series_exp12` 988.0→241.6 µs），小算子开销约 0–17%（如 `evalf_pi200` 4.7→5.5 µs、`expand_log_2pow2048_plus1` 345.8→363.6 µs）。对冻结 SymPy：缓存后热循环 24/24 快于 SymPy warm（几何平均 128.3×），24/24 快于 SymPy fresh（几何平均 449.4×），全部 24 项输出与 SymPy 逐字符一致（`matrix_inv4` 仅原有列宽空白差异） | 全量 CTest **81/81** 通过（原 74 项 + 7 个缓存变体；`cache_api` 变体新增缓存名映射断言）；输出与缓存前一致（24 项样本逐字符一致）；`cache_api_debug` 与 `robustness` 通过；未改 `sympy/` 冻结上游源码 |

### 缓存名 ↔ 冻结 SymPy 函数对应表

`include/symcpp/core/cache.hpp` 新增 `SympyCacheMapping { sympy_function, direct_cacheit }`、`sympy_cache_mapping(name)` 与 `sympy_cache_mapping_names()`：映射表为静态表，不依赖缓存对象是否已经懒注册；未知缓存名与 `cache_info` 一样抛 `std::out_of_range("unknown symcpp cache: ...")`。`direct_cacheit=true` 表示冻结 SymPy 在该函数上直接使用 `@cacheit`；`false` 表示 C++ 在该顶层入口额外加缓存，冻结 SymPy 的缓存落在内部子步骤或其他入口。当前 31 个缓存名中 15 个直接对应 7 个 SymPy `@cacheit` 函数，另外 16 个为 C++ 额外缓存。

直接对应（`direct_cacheit=true`）：

| C++ 缓存名 | SymPy 函数 |
|---|---|
| `Symbol` | `sympy.core.symbol.Symbol.__xnew_cached_` |
| `Integer` | `sympy.core.numbers.Integer.__new__` |
| `Rational` | `sympy.core.numbers.Rational.__new__` |
| `Pow` | `sympy.core.power.Pow.__new__` |
| `Add`、`Mul` | `sympy.core.operations.AssocOp.__new__` |
| `exp`、`log`、`factorial`、`subfactorial`、`factorial2`、`RisingFactorial`、`FallingFactorial`、`binomial` | `sympy.core.function.DefinedFunction.__new__` |
| `expand` | `sympy.core.expr.Expr.expand` |

额外缓存（`direct_cacheit=false`）：

| C++ 缓存名 | 概念上对应的 SymPy 入口 |
|---|---|
| `simplify`、`logcombine`、`inversecombine`、`signsimp` | 各自 `sympy.simplify.simplify.<name>` |
| `powsimp`、`powdenest` | `sympy.simplify.powsimp.powsimp` / `powdenest` |
| `radsimp` | `sympy.simplify.radsimp.radsimp` |
| `factor_terms`、`gcd_terms` | `sympy.core.exprtools.factor_terms` / `gcd_terms` |
| `series` | `sympy.series.series.series` |
| `limit` | `sympy.series.limits.limit` |
| `integrate`、`integrate_rational`、`integrate_definite` | `sympy.integrals.integrals.integrate`（后两者分别为有理函数切片与定积分路径） |
| `solve` | `sympy.solvers.solvers.solve` |
| `evalf` | `sympy.core.evalf.EvalfMixin.evalf`（`N` 共用） |

### 第 9 批：缓存边界与空输入加固

| 范围 | 根因与修复 | 验证与边界 |
|---|---|---|
| 自动存储 `MemoCache` 生命周期（`include/symcpp/core/cache.hpp`、`src/core/cache.cpp`） | 原 `MemoCache` 构造时把 `this` 裸指针登记到进程级注册表，但析构时不移除。边界测试在函数内创建局部 `MemoCache`，返回后注册表留下悬空指针，随后任意 `clear_cache()`/`print_cache()`/`cache_names()` 解引用已释放对象导致 SIGSEGV。修复：增加 `unregister_cache(CacheBase*)`，`~MemoCache()` 析构时从注册表移除自身；全局静态缓存仍按原设计 `new` 后常驻，不受影响 | `cache_boundary_test` 新增局部缓存用例：局部 `MemoCache` 销毁后 `cache_names()`/`format_cache()` 不再出现其名称，随后 `clear_cache()` 正常完成且不丢其他缓存 |
| 简化/根式接口空指针加固（`src/simplify/simplify.cpp`、`src/simplify/powsimp.cpp`、`src/simplify/radsimp.cpp`、`src/integrals/integrals.cpp`） | 原 `ExprPtr` 空句柄直接解引用：经 `fork` 崩溃探针确认 `simplify`、`logcombine`、`inversecombine`、`signsimp`、`powsimp`、`powdenest`、`radsimp`、`clear_coefficients`、`fraction`、`numer`、`denom`、`collect_sqrt`、`collect_sqrt_unevaluated`、`split_surds`、`rad_rationalize`、`collect*`/`rcollect*` 系列及 `integrate_rational` 共 18 类入口在空输入下 SIGSEGV。修复：所有入口最先做空值检查，按既有异常契约抛 `BaseCoreError`（简化/根式）或 `IntegralError`（有理积分）；`collect`/`rcollect`/`collect_dict`/`collect_const` 同时拒绝空符号指针及向量中的空元素。`gcd_terms`/`factor_terms` 保持既有空值透传返回 null，`count_ops(null)` 返回 0 | `cache_boundary_test` 覆盖 40 余条空输入断言（含异常类型、消息路径、空符号向量、`clear_coefficients(expr, null)`、`integrate_definite` 端点为空等），并验证失败调用不写入缓存、`Rational(1,0)` 与 `exp(null)` 构造失败不污染统计 |
| 缓存框架边界测试（`tests/core/cache_boundary_test.cpp`，CMake 新增 5 个变体） | 新增 `cache_boundary`（默认 1000）、`cache_boundary_size_one`（容量 1）、`cache_boundary_unbounded`（`None` 无界）、`cache_boundary_env_case`（`YES`/`+2` 大小写与前导加号解析）、`cache_boundary_bad_negative`（`-1` 必须非零退出）。覆盖：映射表在缓存懒注册前可用；局部缓存注销；有界/无界 LRU 插入、淘汰、更新刷新 recency 与 `cache_clear` 计数；异常不缓存且失败尝试按 `lru_cache` 语义计 miss；指针身份键边界（`clear_cache` 后同名重建 Symbol 产生新键）；以及所有可选参数键隔离（`expand` 17 组合、`powsimp` 12、`simplify` 16、`factor_terms` 16、`gcd_terms` 8、`evalf` 16，另有 `powdenest`/`radsimp`/`series`/`limit`/`integrate_definite` 变体） | 全量 CTest **86/86** 通过（原 81 项 + 5 个边界变体）；边界测试在容量 1/2 时同时校验 LRU 淘汰不越界、窗口内重复调用命中，在默认/无界容量时逐项断言每个选项组合占用独立缓存键且逆序回放结果一致；`SYMCPP_CACHE_SIZE=-1` 按非法配置拒绝 |

### 第 10 批：空指针、元素空值与矩阵尺寸溢出加固

| 范围 | 根因与修复 | 验证与边界 |
|---|---|---|
| 核心构造与排序入口（`src/core/add.cpp`、`mul.cpp`、`power.cpp`、`expr.cpp`） | 崩溃探针确认 `add({null})`、`mul({null})`、`as_ordered_factors(null)`、`as_ordered_terms(null)` 直接解引用空 `ExprPtr` 触发访问冲突；`Pow::make(null, ...)` 生成含空子节点的坏表达式；`Add/Mul/Pow::from_canonical_args` 同样接受空元素或空指针并构造坏节点。修复：`Add::make` / `Mul::make` 在进入缓存前扫描并拒绝空元素，`Pow::make` 拒绝空底数/指数，`as_ordered_terms` / `as_ordered_factors` 对空输入抛 `BaseCoreError`；三个 `from_canonical_args` 入口同样在构造前拒绝空参数；`add({})` / `mul({})` 的空向量恒等行为保持不变 | 第 10 批断言覆盖全部入口及恒等边界；失败调用不进入缓存键 |
| 布尔逻辑空输入与元素校验（`src/logic/boolalg.cpp`） | 崩溃探针确认 `conjuncts(null)`、`disjuncts(null)`、`distribute_* (null)`、`is_cnf(null)` 等谓词直接解引用空表达式；`Exclusive::make({null})` 单参数路径绕过成对比较静默返回 `True`；`to_int_repr` 子句/符号含空指针时崩溃。修复：`is_anf` / `is_nnf` / `is_cnf` / `is_dnf` 对空输入返回 `false`（与已有 `is_literal(null)` 一致）；`conjuncts` / `disjuncts` / `distribute_*` 抛 `BaseCoreError`；`Exclusive::make` 入口逐项拒绝空参数；`to_int_repr` 拒绝空子句、空符号和空文字；`Not`/`And`/`Or`/`Xor`/`Nand`/`Nor`/`Xnor`/`Implies`/`Equivalent`/`ITE` 的既有空值异常经探针确认全部为干净异常 | 第 10 批回归断言覆盖 14 个逻辑边界；既有 `boolalg_api` 126/126 通过 |
| 矩阵尺寸溢出、空元素与可变元素代理（`include/symcpp/matrices/matrices.hpp`、`src/matrices/matrices.cpp`） | 探针确认 `Matrix(2^31, 2^33, {})`、`Matrix::zeros(2^32, 2^32)` 的 `rows*cols` 在 `size_t` 中回绕为 0，构造出尺寸巨大但无数据的损坏矩阵；构造器/`diag`/`set`/`applyfunc` 接受空 `ExprPtr`；`Matrix * null` 标量崩溃；通过非 const `operator()` / `operator[]` 直接写入空 `ExprPtr` 后打印或 `charpoly_expr()` 解引用空元素崩溃。修复：统一 `checked_flat_size` 校验单维与总元素预算（10,000,000 上限）并阻止乘法溢出，`extract`/`reshape` 复用同一边界；构造器、`diag`、`set`、`applyfunc` 返回空元素及空标量运算抛 `MatrixError`；非 const 元素访问改为 `Matrix::ElementRef` 代理，赋值 `null` 时抛 `MatrixError`，从根上阻止损坏矩阵；`positive_divisors` 改用无符号幅值安全处理 `LLONG_MIN` 系数并移除调用处有符号取反 | 第 10 批断言覆盖 15 个矩阵边界；既有 `matrices_basic_api` 69/69、`matrices_eigen_api` 49/49 通过 |
| 级数、数论与求解器边界（`src/series/series.cpp`、`src/ntheory/digits.cpp`、`src/solvers/solvers.cpp`） | 直接构造 `Series(null, x, 0)` 原先绕过系数提取并返回零级数，现先拒绝空表达式；`digits(n, base, min_digits)` 原先对 `min_digits=10^9` 实际分配 10 亿项（约 8 GB），现限制补零位数上限 1,000,000；`solve(equations, symbols)` 和 `reduce_inequalities` 的容器内空表达式原先在 `as_rational_fraction` 解引用崩溃，现分别以 `std::invalid_argument` 拒绝 | 第 10 批新增 4 条断言；`series_api` 41/41、`ntheory_api` 106 项通过；全量 CTest **86/86** 通过 |
| C ABI 空指针探针（`src/capi/symcpp_c.cpp`） | 对 `sym_add/mul/and/or/xor/...` 数组内含 `NULL`、`sym_ntheory_*` 缓冲区为空但 capacity>0、`sym_integer_to_term(..., NULL)`、`sym_expand_with_options(expr, NULL)`、`sym_conjuncts` 空表达式/空计数指针、空 `crt` 系统等 25 个 C ABI 边界逐一 fork 探针确认：失败路径返回 `NULL`/`-1` 并设置非 OK 状态，不崩溃；`crt([], [])` 按 C++ 语义返回 `(0, 1)` | 探针 25 例全部无信号崩溃；`robustness_test.cpp` 第 10 批另锁定 4 条 C ABI 空元素/空输出缓冲断言（`sym_add`/`sym_mul`/`sym_conjuncts`/`sym_ntheory_factorint`） |

第 10 批共新增 48 条断言：核心 11、逻辑 14、矩阵 15、级数/数论/求解器 4、C ABI 4；全量 CTest **86/86** 通过。

### 第 11 批：边界审计与二次加固

| 范围 | 根因与修复 | 验证与边界 |
|---|---|---|
| 矩阵可变元素代理逃逸（`include/symcpp/matrices/matrices.hpp`） | 第 10 批的 `Matrix::ElementRef` 仍提供 `operator ExprPtr&()` 与 `ExprPtr* operator->()`：`ExprPtr& ref = m(0,0); ref = ExprPtr();` 可绕过代理校验并写空句柄，随后 `sstr(m)` 复现 SIGSEGV（退出码 139）。修复：代理只暴露 `operator const ExprPtr&()` 与 `const ExprPtr* operator->()`，彻底关闭可变引用逃逸；转换后 `ExprPtr& ref = m(0,0)` 编译失败。 | `robustness_test.cpp` 第 11 批用 `std::is_convertible` 静态属性锁定不可转 `ExprPtr&`、可转 `const ExprPtr&`，并验证通过代理读取、`m(0,0)=` 与 `m[1]=` 赋值；全部矩阵 API 测试通过 |
| 零元素矩阵维度放大（`src/matrices/matrices.cpp`） | 原先仅限制 `rows*cols` 总量（10,000,000），`Matrix::zeros(10,000,000, 0)` 可通过，`tolist()` 会按 `rows_` 分配 1000 万个空行容器造成内存/CPU 放大。修复：新增单维预算 `kMaxMatrixDimension = 1,000,000`，与总元素预算 10,000,000 同时生效；`0 x 1,000,000` 合法，`0 x 1,000,001` 与 `2,000,000 x 1` 均抛 `invalid_argument` | 第 11 批新增 3 条矩阵维度/空形状断言 |
| C ABI 域/多项式与逻辑/解析/打印/代码生成审计 | 对 `sym_domain_*`、`sym_poly_*` 的 30 个空指针/空数组/非法 domain/除零/负指数/超大指数探针逐一验证：全部返回 `NULL` 或 `-1` 并设置非 OK 状态，无信号崩溃；另复核解析器深嵌套（20,000 层括号/100,000 个一元负号）抛 `maximum recursion depth exceeded`，打印器深 50,000 层表达式抛 `printing: maximum recursion depth exceeded`，逻辑空变量/真值表 16 变量上限、`Poly::from_expr(null)`、`ccode(null)`/`pycode(null)` 均为干净错误 | 第 11 批在 `robustness_test.cpp` 固化 4 条 C ABI 域/多项式空指针断言（`sym_domain_rep`、`sym_domain_qq_add`、`sym_poly_from_expr`、`sym_poly_str`）；探针 30 例无崩溃 |
| Swift 边界补齐（`bindings/swift`） | 审计补齐此前未覆盖的 11 个数论包装测试：`composite`、`compositePi`、`primeFactors`、`divisorCount`、`multiplicity`、`multiplicityInFactorial`、`core`、`dra`、`drm`、`solveCongruence`、`nOrder`，以及 `Sym.srepr`/`Sym.latex` 直接调用。发现并修复 `divisorCount` 默认 `modulus` 错误为 0（C++ 默认 1，传 0 表示只统计 0 mod 0 类）导致 `divisorCount(12)` 返回 0；修正后与 golden `divisor_count(12)=6` 一致。另补测 `solveCongruence` 对称解 `-52 mod 105`、无解、长度不匹配和空输入 | Swift 检查由 145 增至 **170 项**，全部通过；示例运行成功；`robustness_test.cpp` 第 11 批共 12 条断言 |

### 第 12 批：跨语言接口语义统一

| 范围 | 统一规则与修复 | 验证 |
|---|---|---|
| 空 `crt` 与 `solve_congruence` 语义 | 以 C++/C ABI 为准：`crt([], [])` 返回成功 `(residue=0, modulus=1)`，各绑定移除空输入拒绝并补齐空数组原生处理（Java JNI 允许 `n=0`、C#/F#/VB.NET 使用空指针不 pin、Go 修复空切片 `&mods[0]` panic）；`solve_congruence([], [])` 统一由 C ABI 返回 domain 错误（Swift 不再提前转成 `InvalidArgument`）；长度不匹配错误消息统一 | Python/Rust/Go/Java/Swift/D/C#/F#/VB.NET 全部通过；Haskell 已同步源码与断言（环境缺 `libtinfo5` 未本地重编） |
| 默认参数统一 | `primorial(n)` 默认 `nth = true`（Python 原本已正确；Java/C#/VB.NET/D/Swift 修正错误默认 `false`）；Python `core` 默认 `t = 2`；Python/Swift `dra`/`drm` 默认 `b = 10`；支持可选 `evalf` 的绑定统一默认 15 位；`is_nnf`/`to_nnf` 默认 `simplify = true`、`to_anf` 默认 `deep = true`（修正 Python/D/Java/C#/VB.NET/Swift 中与 C++ 不一致的旧默认） | 各绑定新增/更新默认参数断言；C++ CTest 仍 **86/86** 通过 |
| 回归结果 | .NET SDK 10.0.405 Linux 上 `net10.0` 构建通过，C# 77、F# 71、VB.NET 78 项检查；OpenJDK 17 Java 97 项；Swift 6.0.3 Swift 174 项；LDC 1.40 D 全部断言；Python 20 项、Rust 5 项、Go 4 项 | 所有已运行套件 0 失败；示例输出保持一致 |

### 第 13 批：并行绑定深层审计与 FFI/内存修复

| 范围 | 修复与审计结果 | 验证 |
|---|---|---|
| Python 绑定内存与静默错误 | `Expr`/`Poly` 拷贝共享裸句柄导致 `__del__` 双重释放（复现 SIGSEGV 139），改为共享引用计数所有权；零多项式 `degree()==-1` 不再误抛；`truth_table` 保留非布尔表达式值而非塌缩为 `False`；修复 `divisor_sigma`/`n_order` FFI 缺参导致 `long long` 截断为 `c_int`；补 `simplify_logic` 的 `dontcare` 参数；加固 `bytes` 临时对象保活和 term 编码输入校验 | Python `unittest` 20 → **30/30** 通过 |
| .NET 三绑定 | 补齐缺失的 `sym_ntheory_solve_congruence` 包装（residues 在前、moduli 在后，空输入 Domain 错误）；`Neg/Sub/Divide` 临时 `Expr` 确定性释放；`factorInt/divisors/crt` 的双 `GCHandle` 改为 `try/finally`；`WithModulus(null)` 统一 `SymError(InvalidArgument)`；F# 补 `Int32.MaxValue` 溢出守卫；新增 34–35 条边界/UTF-8/空 n-ary 断言 | Linux `.NET SDK 10.0.405`：C# **112**、F# **105**、VB.NET **113** 项检查通过（此前 Windows `net10.0`/`net472` 历史验证） |
| Java / D / Haskell / Fortran 绑定 | Java JNI `expandWithOptions` 非法 flags 改为 `IllegalArgumentException`；Java/D `neg/sub/divide` 临时句柄确定性释放；Haskell 全部 9 处 `withCString/peekCString` 改为 locale 无关 UTF-8（`LC_ALL=C` 下 2/3/4 字节字符往返正确）；Fortran 修复 `sym_div`/`sym_neg`/`sym_evalf` 泄漏并补错误路径释放、`evalf` 默认 15 位 | Java **120** 项检查与示例通过；D LDC 1.40 `-w` 无警告、全部断言与示例通过；Haskell `-Wall` 零警告、全部断言与示例通过；Fortran 在 Windows PC 使用 Intel `ifx` 2026.1.1（CMake + Ninja，MSVC 链接）重新编译，`ctest` 1/1 与示例通过（`ifort` 不保证可用） |
| Go / Rust 绑定 | Go 将 `Exp/Log/Factorial/Subfactorial/Factorial2` 与 `IsLiteral/IsCNF/IsDNF/IsANF` 的 `runtime.KeepAlive(e)` 改为 `defer`，消除 C 调用期间 GC+finalizer 释放的 UAF 风险；修复空切片 `CRT` 的 `&mods[0]` panic；补 `-Wl,-rpath`；删除有缺陷死代码。Rust 补空 n-ary、CRT 边界、错误状态不残留、`ExpandOptions::default()` 断言 | Go `go test`、`go vet`、`go test -race` 全通过；Rust **6/6** 通过 |
| Swift 绑定 | 逐条审计全部公开入口的默认值/错误状态/所有权；新增 98 条断言（`Expr` 便捷方法、默认分支、空 n-ary 恒等、关闭后使用 22 个入口、term 编码、可选返回值、对称/不检查 CRT） | Swift **272** 项检查通过，ASan+LeakSanitizer 全绿，示例通过 |
| C ABI/C++ 差分与观察项复核 | 对 `ntheory`、`ZZ/QQ` 域、`Poly`、逻辑、解析、`expand_*` 及非法输入做只读差分测试，C ABI 与 C++ **0 不一致**；复核观察项：`quadratic_residues(-5)==[]`、`factorint(0)=={0:1}`、`factorint(-1)=={-1:1}`、`divisors(-1)==[1]`、`divisors(0)==[]`、`digits(-123,10)=[-10,1,2,3]` 均与冻结 SymPy golden/头文件注释一致，保留既有切片语义 | C++ CTest **86/86** 通过 |

### 第 14 批：Fortran 绑定 Intel ifx（Windows）验证

| 范围 | 修复与适配 | 验证 |
|---|---|---|
| Fortran 构建脚本 | `bindings/fortran/CMakeLists.txt` 识别 `IntelLLVM`（`ifx`）：Windows 使用 `/warn:all /stand:f08`，其他平台使用 `-warn all -stand f08`，GNU Fortran 保持 `-Wall -Wextra -std=f2008`；Windows 下 `find_file` 同时识别 `symcpp_c.lib` 与 `libsymcpp_c.dll.a`；CTest 在 CMake ≥ 3.22 使用 `ENVIRONMENT_MODIFICATION` 前置 `PATH`，修复 Windows 分号路径被当作列表分隔符导致的运行环境问题 | Windows PC：Intel Fortran `ifx` 2026.1.1（IntelLLVM）、MSVC 14.44 `link.exe`、Windows SDK 10.0.26100.0、CMake 4.3 + Ninja；使用最新源码重建 `build/windows/symcpp_c.dll` 后，`ctest` 1/1 通过、`symcpp_fortran_example` 输出正常 |
| Fortran 编译器支持说明 | 文档明确：Windows 上已验证 `ifx`；经典 `ifort` 未验证且不保证可以使用 | `bindings/fortran/README.md`、`bindings/README.md`、`README.md`、`docs/symcpp-mapping.md` 同步说明 |

### 第 15 批：上游 SymPy 同步评估（`0e98924` → `59a0426`）

2027-01-02 对上游 `sympy/sympy` `0e98924aa6e5aee612cbe94dcce0f2af10583a86` →
`59a0426eac5f03860db0bdd5ca8f6cfc265a1269`（58 个提交、78 个改动文件）逐文件评估，
对照当前 C++ 已实现切片与接口判定影响。**结论：本批没有影响当前已实现切片的确定可移植
修复，未修改 C++ 源码、测试或黄金用例（`git diff` 仅文档）；黄金基准保持 `0e98924`，
全量 CTest 仍为 86/86。** 分类统计（按 78 个文件计）：不适用/未移植 52、仅类型/等价
包装或重命名 7、仅类型/等价重构（打印器）4、未实现打印器（含仅类型/清理）6、
仅文档/CI/元数据 5、Py2 缺陷不存在（timeutils）2、仅内部重构行为等价 1、仅类型标注 1；
**已移植 0 项**。

| 模块 / 上游改动 | 判定与本批处理 | 说明与后续移植要点 |
|---|---|---|
| 逻辑：`logic/boolalg.py`（`bool_map` 全量重写，新增 `force`、ANF/结构匹配/连通分量/矩阵匹配）、新增 `logic/_matrix_match.py` 及 `test_boolalg.py`/`test_matrix_match.py` 新用例 | **不适用 / 仍未移植（后续切片再评估）**，本批不改代码 | 当前 symcpp `logic.boolalg` 切片明确未包含 `bool_map`（`include/symcpp/logic/boolalg.hpp` 注释），既有节点、`simplify_logic`、`SOPform/POSform`、`truth_table`、`anf_coeffs` 未受上游改动。未来移植 `bool_map` 需按 59a0426 实现：结构 `walk`、重复变量 `fingerprint/match_repeated`、`anf_data`（`doit` 重建 + 真值表 `anf_coeffs`，>8 变量且非 `force` 抛 ValueError、Relational 拒绝）、`components` 与 `_matrix_match`（行/列重排匹配，迭代栈避免递归限制）、`finish`（`count_ops` 比较、未映射变量置 `False`、映射为插入序 dict）、返回 `False` 语义；冻结 golden 无 `bool_map` 用例，届时需用上游新版本生成独立基线而非 `0e98924`。注意 `POSform` 既有空输入语义保持冻结基准。 |
| 逻辑：`logic/algorithms/minisat22_wrapper.py`（`all_models=True` 不可满足时产出 `[False]`）、`test_inference.py`（minisat/CNF 用例） | **不适用（无 `satisfiable`/minisat 接口）** | 当前只移植了 `boolalg` 布尔代数，无 SAT 求解器/模型枚举；未来实现时 `all_models=True` 不可满足须保留 `[False]` 哨兵。 |
| 假设：`assumptions/cnf.py`（`CNF._not()` 对空子句集/含空子句集返回重言式/矛盾式） | **不适用（assumptions CNF 类未移植）** | `src/core/assumptions.cpp` 仅有 `ask` 规则闭包；注意与 `logic.boolalg.to_cnf` 是两套实现，后者不受影响。 |
| 核心：`core/expr.py`（`_expand_hint(expr, hint, deep, hints)` 签名由 `**hints` 改为显式参数，递归显式传 `True`） | **仅内部重构（行为等价，不适用）** | `src/core/expand.cpp` 的 `expand_hint_walk` 递归已硬编码 `true`、顶层传 `opts.deep`，与修改后上游一致；`Mul._eval_expand_mul` 的 `deep` 分支同为死路径；golden 442 条与 API 测试覆盖。 |
| 矩阵：`matrices/eigen.py`（`_eigenvals_dict` 在 `simplify` 后键冲突时累加 multiplicity）及 `test_eigen.py`（三角符号矩阵用例） | **当前切片不适用（无 `simplify`/`multiple` 接口）** | symcpp `eigenvals(bool)` 仅支持精确有理矩阵、返回 `vector<pair<ExprPtr,int>>`，无 dict 推导覆盖；`add_root` 已按 `eq` 合并重数。未来加入 `simplify=`/`multiple=` 时须按简化后 key 累加重数并按重数展开 `multiple=True`，同时补符号矩阵特征值支持（当前无 `sin/cos` 等函数节点）。 |
| 时间工具：`utilities/timeutils.py`（`func.func_name` → `func.__name__`）及 `test_timeutils.py`（`timethis` 用例） | **不适用（Py2 缺陷不存在）** | C++ `timethis(name, func)` 使用显式名字参数，不内省函数名；`tests/utilities/utilities_api_test.cpp` 已覆盖输出含名字、嵌套、异常恢复与开关；无需补测试。 |
| 整数函数：`functions/elementary/integers.py`（实为 `frac.__ge__/__gt__` 比较分支修复，非 floor/ceiling）及 `test_integers.py` | **不适用（`frac`/`floor`/`ceiling`/`Max`/`Min` 未移植）** | `src/functions/elementary/` 仅有 `exp/log`；未来移植 `frac` 时须保留三值判定顺序修复及 `Max/Min(frac(y), 1)` 测试。 |
| 化简：`simplify/simplify.py`（`_separatevars` 递归须 `separatevars(a, force=force)`，原位置传参把布尔错传给 `symbols` 并丢 `force`）、`simplify/trigsimp.py`（仅 `method != 'old'` 时弹出 `deep/recursive`）及对应测试 | **不适用 / 仍待处理（`separatevars`、`trigsimp` 未实现）** | 现有 `powsimp`/`radsimp`/`simplify` 切片无同构递归参数错位；未来移植须携带这两处修复与新增断言（`separatevars(2*(x*y)**z, force=True) == 2*x**z*y**z`、`trigsimp(log(2*sin(x)**2 + 2*cos(x)**2), method='old', deep=True) == log(2)`）。 |
| 打印器：`printing/{str,repr,latex,printer}.py`（`Generic[str]`、注解、`super()` 等价重构、`emptyPrinter -> str`） | **仅类型/等价重构（无行为变化）** | 三个打印器输出规则未变；C++ 无泛型 `Printer` 基类。 |
| 打印器：`printing/pretty/pretty.py`（`_print_stringPict` → `_print_prettyForm`、空格占位改 `prettyForm`、`_hprint_vseparator` 改 `prettyForm`、`_print_ConditionSet` 去重复打印）及 pretty 测试 | **不适用（pretty 未实现）/ 仍待处理** | 含 3 处真实 bug 修复；未来实现 pretty 切片时必须整体带上，并补单元素元组 `prettyForm` 回归测试。 |
| 打印器：`printing/{mathml,smtlib,llvmjitcode,aesaracode,theanocode}.py`（类型/注解调整）、`printing/pycode.py`（删除一行自导入） | **不适用（打印器未实现）+ 仅类型/清理** | symcpp `src/printing` 仅 str/repr/latex，`codegen` 仅 ccode/pycode；上游 `pycode` 为纯清理，无行为变化。 |
| 多项式：`polys/{densebasic,euclidtools,polyclasses,sqfreetools,domains/gaussiandomains,zippel,rootoftools}.py` | **仅类型/等价包装/重命名（无行为变化）** | 多为 `_dup`/`_dmp` 类型化包装、变量重命名与 `discriminant` 等价 `return`；symcpp 无 dense/euclid/ring/field/Gaussian 域对应实现。 |
| 多项式：`polys/polytools.py`（`intervals` 列表分支：`all=True` 对列表报 NotImplementedError、`sqf=True` 逐多项式 `sqf_part`）、`polys/densearith.py`（`dup_series_mul` 估值截断、`dup_series_sqr` 截断、Karatsuba 递归改 `dup_series_sqr`）、`polys/fields.py`（`FracElement.evaluate` 多项式/有限域 ground 域返回域元素）、`polys/ring_series.py`（`_rs_mul_high`/`rs_nth_root`/`rs_series_inversion` 边界修复）及对应测试 | **不适用（功能未移植）；future 移植须复现** | symcpp `Poly` 切片无 `intervals`/根隔离、无 dense series（`src/series/series.cpp` 为定长 Taylor 级数，输入天然截断，无同构估值越界）、无 `FracField`/多项式 ground、无 `ring_series`；`domain.hpp` 的 FractionField/Gaussian 标志未启用。未来实现 `intervals` 时列表分支须拒绝 `all=True` 并支持 `sqf`；实现 dense series 时须按 n 截断输入并收缩 `min(n, len(f)+len(g)-1)`；实现 `ring_series` 时注意 `prec<=0` 与 Newton 高阶残差用例。黄金 `golden_polytools.tsv` 不含 `intervals`。 |
| 积分：`integrals/integrals.py`（仅 `SymbolLimits` typing 扩展）、`integrals/heurisch.py`（`poly_coeffs` 改为局部 `coeffs=list(...)`，避免多次调用累积重复符号进入 `PolyRing`）及 `test_heurisch.py`（issue 31902） | **仅类型标注 / 不适用（heurisch 未实现）** | 当前积分切片仅手写多项式、线性分母 exp/log 与分部积分子集，无 Heurisch/PolyRing；未来移植 heurisch 须保留局部拷贝与 `ring.symbols` 唯一性回归测试。 |
| 数论：`ntheory/elliptic_curve.py`（`torsion_points` 一般 Weierstrass 整数化/短 Weierstrass 映射、候选点枚举与 1..12 倍点判阶）及测试 | **不适用（椭圆曲线模块未实现）** | 当前 `ntheory` 切片仅素数/分解/模运算/剩余/数位；未来实现需 `cpp_int` 配套 `divisors(generator=True)` 与有理数运算。 |
| 集合：`sets/fancysets.py`（Range 符号步长用 `ceiling` 统一规范化）、`sets/handlers/issubset.py`（整数 Range 子集整除/端点规则）及测试 | **不适用（`Range` 未移植）** | 当前集合切片仅 FiniteSet/有限 Interval/Union/Intersection/Complement；未来实现 Range 时须用统一 `ceiling` 规范化并对整数步长集合启用整除子集规则。 |
| 求解器：`solvers/tests/test_solveset.py`（solveset 实域零点测试新增） | **不适用（`solveset` 未移植）** | 当前 `solvers` 切片为 `solve`/一元有理不等式/一阶 ODE；仅测试新增无源码改动。 |
| 未实现模块：`combinatorics/{permutations,free_groups}.py`、`functions/special/tensor_functions.py`、`geometry/{line,point,polygon,util}.py`、`vector/coordsysrect.py`、`physics/quantum/innerproduct.py` 及对应测试 | **不适用（模块均未移植）** | 为未来移植记录要点：`Permutation.max/min` 改返回错位位置下标并修恒等排列 ValueError；`free_groups.power_of` 加空词守卫；`LeviCivita` 改用 `sign()`（依赖未移植 `sign` 节点）；`geometry.Line.contains` 对非序列先返回 False；`point.affine_rank` 使用精确 Rational 且依赖缺失的 `Matrix.rank`；`RegularPolygon.scale` 支持中心/负缩放但依赖缺失 `Piecewise`；`idiff` 的 `Function` 分支补 `dep=set()`；`CoordSys3D` 修 `_check_strings('variable_names', variable_names)` 误用、迭代器物化顺序、移除死方法与空逆变换守卫；`InnerProduct` 错误信息用 `bra` 而非 `ket`。 |
| 文档 / CI / 元数据：`doc/requirements.txt`、`doc/src/_static/custom.css`、`doc/src/modules/printing.rst`、`.github/workflows/runtests.yml`、`.mailmap` | **仅文档/CI/元数据（不改）** | 按任务约束不改 `.github/workflows`；vendored `sympy/` 冻结参考树保持 `0e98924` 不变，确保黄金生成可复现。 |

### 第 16 批：Windows 全量回归、Build 工作流与推送验证

| 范围 | 内容 | 验证 |
|---|---|---|
| Windows C++ 全量回归 | Windows PC 使用 MSYS2 g++ 16.2.0、CMake 4.3、Ninja Release 配置构建 `build` | 全量 CTest **86/86** 通过 |
| .NET Windows 双目标回归 | Windows PC（.NET SDK 11.0.101、.NET 10 运行时、.NET Framework 4.7.2 参考程序集）基于最新绑定源码构建 `net10.0` 与 `net472` | C# **112**、F# **105**、VB.NET **113** 项检查在两个目标均通过，均 0 警告 0 错误 |
| 推送与 GitHub Actions | 将最新提交推送到远端 `dev`（`ac19745`），合并 `master` 并推送 `e38a706`，再推送工作流更新 `f390b7c`；`symcpp-build.yml` 增加 `master` push 触发并保留 `master` PR 触发 | 工作流运行 53287790783：Test、Bindings（Python/Go/Rust/Fortran/Haskell/D/Java/**Swift 6.0.3**/C#/F#/VB.NET）、Pre-Release 全部成功；`Build` 预发布刷新为 `Build pre-release (master f390b7c...)`，资产 `symcpp-0.1.0-linux-x86_64.tar.gz`（约 4.4 MB） |
| 上游 SymPy 同步评估 | 完成 `0e98924` → `59a0426` 的 58 提交/78 文件逐类评估（详见第 15 批），无适用修复、无源码改动 | VM CTest **86/86** 保持通过 |

## 语言绑定

`bindings/` 通过 `symcpp_c_shared` 共享库复用同一套 C ABI（`include/symcpp/symcpp.h`），当前提供十一种语言接口，均不要求调用方嵌入 Python 解释器：

| 语言 | 目录 | C ABI 覆盖概要 | 验证结果 |
|---|---|---|---|
| Python | `bindings/python` | 核心 `Expr`（运算符/解析/打印/求值/展开/假设）、`logic` 全套、`ntheory` 全套、`polys`（`Poly` ZZ/QQ） | Linux：`unittest` 30/30 通过 |
| Rust | `bindings/rust` | RAII `Expr`、核心算术/解析/打印/求值/展开/假设、`logic`、`ntheory` 常用集合 | Linux：`cargo test` 6/6 通过 |
| Go | `bindings/go` | cgo `Expr`（finalizer + `Close`）、核心/解析/打印/求值/展开/假设、`logic`、`ntheory` 常用集合 | Linux：`go test` 6/6 通过，`go vet`、`go test -race` 通过 |
| Fortran | `bindings/fortran` | Fortran 2008 `iso_c_binding` 模块 `symcpp`：核心构造/算术/打印/求值/展开/假设、`sym_expand_options_t` | Windows Intel `ifx` 2026.1.1：`ctest` 1/1 与示例通过；历史 Linux `gfortran` `ctest` 1/1；`ifort` 不保证可用 |
| Haskell | `bindings/haskell` | `SymCpp` 模块 + `symcpp.cabal`：安全 `Expr`（`ForeignPtr` finalizer）、核心/解析/打印/求值/展开/假设、`logic`、`ntheory` 常用集合 | Linux：GHC `-Wall` 零警告，全部断言通过；`LC_ALL=C` UTF-8 通过 |
| D | `bindings/d` | 模块 `symcpp`（底层 `symcpp.cabi`）：安全 `Expr` 类（析构 + `close()`）、核心构造/算术/解析/打印/求值/展开/假设、`logic`、`ntheory` 常用集合 | Linux：LDC 1.40 `-w` 无警告，全部断言与示例通过 |
| C# | `bindings/csharp` | 命名空间 `SymCpp`：静态类 `Sym` + `Expr`（`IDisposable` + 终结器、运算符）、核心构造/算术/解析/打印/求值/展开/假设、`logic`、`ntheory`（含 `solve_congruence`）；`ExpandOptions`/`ParseFlags` 等 | Linux `.NET SDK 10.0.405` `net10.0`：112 项检查通过；Windows `net10.0` 与 `net472` 历史验证通过 |
| F# | `bindings/fsharp` | 顶层模块 `SymCpp`：小驼峰函数 + `Expr`（`IDisposable` + 终结器）、记录 `Factor`/`CrtResult`、核心构造/算术/解析/打印/求值/展开/假设、`logic`、`ntheory`（含 `solve_congruence`）；`ExpandOptions`/`ParseFlags` 等 | Linux `.NET SDK 10.0.405` `net10.0`：105 项检查通过；Windows `net10.0` 与 `net472` 历史验证通过 |
| VB.NET | `bindings/vbnet` | 命名空间 `SymCpp`：模块 `Sym` + `Expr`（`IDisposable` + 终结器、运算符）、核心构造/算术/解析/打印/求值/展开/假设、`logic`、`ntheory`（含 `solve_congruence`）；`ExpandOptions`/`ParseFlags` 等 | Linux `.NET SDK 10.0.405` `net10.0`：113 项检查通过；Windows `net10.0` 与 `net472` 历史验证通过 |
| Java | `bindings/java` | JNI 绑定（包 `symcpp`）：静态类 `Sym` + `Expr`（`AutoCloseable` + 终结器）、核心构造/算术/解析/打印/求值/展开/假设、`logic`、`ntheory` 常用集合；`ExpandOptions`/`ParseFlags` 等；附 `Makefile` 与 jar | Linux：OpenJDK 17（`--release 8`）构建，120 项检查与示例通过 |
| Swift | `bindings/swift` | SwiftPM 包 `SymCpp`（`CSymCpp` C 模块重导出 C ABI）：`Expr`（`close()` + `deinit`）、静态命名空间 `Sym`、`ExpandOptions`/`ParseFlags`/`Factor`/`CrtResult`/`TriState`、`SymError`；核心构造/算术/解析/打印/求值/展开/假设、逻辑连接词/谓词/NNF/CNF/DNF/ANF/化简/项编码、数论完整 C ABI 切片；附 `Makefile` 与示例 | Linux：Swift 6.0.3（Ubuntu 22.04）编译，272 项检查通过、ASan/LSan 全绿；示例运行成功 |

共享库目标为 `symcpp_c_shared`（`SYMCPP_BUILD_SHARED` 默认 ON）：Linux 产物 `build/libsymcpp_c.so`，Windows MinGW 产物 `build/libsymcpp_c.dll`（MSVC 为 `symcpp_c.dll`）。统一构建、各语言测试命令与修复记录见 `bindings/README.md`。六种早期绑定（Python/Rust/Go/Fortran/Haskell/D）已在云主机 Linux Release 构建上实际编译并通过测试；C#/F#/VB.NET 三种 .NET 绑定在 Windows PC 上使用 .NET SDK 11.0.101（.NET 10 运行时）与 .NET Framework 参考程序集，同时验证了 `net10.0` 与 `net472` 两个目标，示例均运行成功；Java 绑定在 Linux 云主机上使用 Temurin JDK 17.0.13（`--release 8` 字节码）构建 JNI 库与类并通过 120 项测试和示例；Swift 绑定在 Linux 云主机上使用官方 Swift 6.0.3（Ubuntu 22.04）工具链构建，272 项检查、ASan/LSan 与示例通过；C#/F#/VB.NET 本轮在 Linux `.NET SDK 10.0.405` 上通过 112/105/113 项检查，此前 Windows `net10.0`/`net472` 历史验证通过；Python 30、Rust 6、Go 6、D 与 Haskell 全部断言通过，Fortran 补丁已在 Windows 上使用 Intel `ifx` 2026.1.1 重新编译并通过 CTest 1/1 与示例（`ifort` 不保证可用）。SymC++ 自身仍不保证线程安全，绑定约定调用方单线程或自行加锁；.NET 与 Java 终结器可能在线程池/GC 线程运行，长期运行程序建议显式 `Close()`/`Dispose()`/`use` 或 `close()`。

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
python tests/golden/gen_polytools.py        # 生成 golden_polytools.tsv（curated Poly 首切片差分）
python tests/golden/gen_expand.py           # 生成 golden_expand.tsv（curated + 随机 expand 差分）
python tests/golden/gen_simplify.py         # 生成 golden_simplify.tsv 与 golden_simplify_fraction.tsv（powsimp/powdenest/fraction 首切片）
python tests/golden/gen_simplify_radsimp.py  # 生成 golden_simplify_collect_sqrt*/split_surds/rad_rationalize.tsv（radsimp 第二切片）
python tests/golden/gen_simplify_logcombine.py  # 生成 golden_simplify_logcombine.tsv 与 golden_simplify_inversecombine.tsv（logcombine 切片）
python tests/golden/gen_signsimp.py  # 生成 golden_signsimp.tsv（signsimp 切片）
python tests/golden/gen_simplify_fraction_expand.py  # 生成 golden_simplify_fraction_expand.tsv（fraction_expand/numer_expand/denom_expand 切片）
python tests/golden/gen_simplify_collect.py  # 生成 golden_simplify_collect.tsv（collect/rcollect 切片）
python tests/golden/gen_simplify_clear_coefficients.py  # 生成 golden_simplify_clear_coefficients.tsv（clear_coefficients 切片）
python tests/golden/gen_simplify_collect_const.py  # 生成 golden_simplify_collect_const.tsv（collect_const 切片）
python tests/golden/gen_simplify_main.py  # 生成 golden_simplify_main.tsv（simplify 主流程与 radsimp 主函数切片）
python tests/golden/gen_gcd_terms.py  # 生成 golden_gcd_terms.tsv（gcd_terms 切片）
python tests/golden/gen_factor_terms.py  # 生成 golden_factor_terms.tsv（factor_terms 切片）
python tests/golden/gen_matrices_basic.py  # 生成 golden_matrices_basic.tsv（矩阵 basic 首切片）
python tests/golden/gen_matrices_det.py  # 生成 golden_matrices_det.tsv（矩阵 det/inverse 切片）
python tests/golden/gen_matrices_eigen.py  # 生成 golden_matrices_eigen.tsv（矩阵 eigen 切片）
python tests/golden/gen_solvers_equations.py  # 生成 golden_solvers_equations.tsv（solvers 单方程首切片）
python tests/golden/gen_solvers_systems.py  # 生成 golden_solvers_systems.tsv（solvers 线性方程组）
python tests/golden/gen_solvers_inequalities.py  # 生成 golden_solvers_inequalities.tsv（solvers 不等式）
python tests/golden/gen_solvers_ode.py  # 生成 golden_solvers_ode.tsv（solvers 一阶 ODE）
python tests/golden/differential.py          # 随机差分：多组 seed × N 条 recipe
python tools/gen_parsing_globals.py          # 重新生成 src/parsing/sympy_global_names.hpp（SymPy __all__ + 希腊名表）
python tools/gen_unicode_classes.py          # 重新生成 src/printing/unicode_classes.hpp（Py3 re.UNICODE 表）
```
