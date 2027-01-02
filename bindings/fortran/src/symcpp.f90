! SymC++ Fortran 2008 binding (ISO C interop over symcpp/symcpp.h).
module symcpp
  use, intrinsic :: iso_c_binding
  implicit none
  private

  public :: sym_expr_t, sym_expand_options_t
  public :: sym_status, sym_error_message, sym_is_valid
  public :: sym_default_expand_options
  public :: sym_symbol, sym_integer, sym_rational
  public :: sym_imaginary_unit, sym_exp1, sym_pi, sym_zoo
  public :: sym_exp, sym_log, sym_factorial, sym_subfactorial, sym_factorial2
  public :: sym_rising_factorial, sym_falling_factorial, sym_binomial
  public :: sym_add, sym_mul, sym_pow, sym_div, sym_neg
  public :: sym_sympify, sym_parse_expr, sym_parse_expr_ex
  public :: sym_evalf, sym_expand, sym_expand_with_options, sym_expand_mul
  public :: sym_expand_power_exp, sym_expand_func, sym_assumption, sym_free
  public :: sym_str, sym_srepr, sym_latex
  public :: sym_unknown, sym_false, sym_true
  public :: sym_parse_implicit, sym_parse_convert_xor, sym_parse_rational

  integer(c_int), parameter :: sym_unknown = -1_c_int
  integer(c_int), parameter :: sym_false = 0_c_int
  integer(c_int), parameter :: sym_true = 1_c_int
  integer(c_int), parameter :: sym_parse_implicit = 1_c_int
  integer(c_int), parameter :: sym_parse_convert_xor = 2_c_int
  integer(c_int), parameter :: sym_parse_rational = 4_c_int

  type :: sym_expr_t
    type(c_ptr) :: ptr = c_null_ptr
  contains
    procedure :: str => expr_str
    procedure :: srepr => expr_srepr
    procedure :: latex => expr_latex
    procedure :: evalf => expr_evalf
    procedure :: expand => expr_expand
    procedure :: free => expr_free
  end type sym_expr_t

  type, bind(C) :: sym_expand_options_t
    integer(c_int) :: deep
    integer(c_int) :: power_base
    integer(c_int) :: power_exp
    integer(c_int) :: mul
    integer(c_int) :: log
    integer(c_int) :: multinomial
    integer(c_int) :: basic
    integer(c_int) :: func
    integer(c_int) :: force
    integer(c_int) :: factor
    integer(c_int) :: exact
    integer(c_int) :: frac
    integer(c_int) :: numer
    integer(c_int) :: denom
    integer(c_int) :: has_modulus
    integer(c_int64_t) :: modulus
  end type sym_expand_options_t

  integer(c_int), save :: g_status = 0_c_int
  character(len=1024), save :: g_message = ""

  interface
    function c_strlen(s) bind(C, name="strlen") result(n)
      import :: c_ptr, c_size_t
      type(c_ptr), value :: s
      integer(c_size_t) :: n
    end function c_strlen

    function sym_c_last_status() bind(C, name="sym_last_status") result(v)
      import :: c_int
      integer(c_int) :: v
    end function sym_c_last_status

    function sym_c_status_message(status) bind(C, name="sym_status_message") result(p)
      import :: c_int, c_ptr
      integer(c_int), value :: status
      type(c_ptr) :: p
    end function sym_c_status_message

    subroutine sym_c_expr_free(expr) bind(C, name="sym_expr_free")
      import :: c_ptr
      type(c_ptr), value :: expr
    end subroutine sym_c_expr_free

    subroutine sym_c_string_free(s) bind(C, name="sym_string_free")
      import :: c_ptr
      type(c_ptr), value :: s
    end subroutine sym_c_string_free

    function sym_c_symbol(name) bind(C, name="sym_symbol") result(p)
      import :: c_ptr, c_char
      character(kind=c_char), dimension(*), intent(in) :: name
      type(c_ptr) :: p
    end function sym_c_symbol

    function sym_c_integer(v) bind(C, name="sym_integer") result(p)
      import :: c_ptr, c_int64_t
      integer(c_int64_t), value :: v
      type(c_ptr) :: p
    end function sym_c_integer

    function sym_c_rational(a, b) bind(C, name="sym_rational") result(p)
      import :: c_ptr, c_int64_t
      integer(c_int64_t), value :: a, b
      type(c_ptr) :: p
    end function sym_c_rational

    function sym_c_imaginary_unit() bind(C, name="sym_imaginary_unit") result(p)
      import :: c_ptr
      type(c_ptr) :: p
    end function sym_c_imaginary_unit

    function sym_c_exp1() bind(C, name="sym_exp1") result(p)
      import :: c_ptr
      type(c_ptr) :: p
    end function sym_c_exp1

    function sym_c_pi() bind(C, name="sym_pi") result(p)
      import :: c_ptr
      type(c_ptr) :: p
    end function sym_c_pi

    function sym_c_zoo() bind(C, name="sym_zoo") result(p)
      import :: c_ptr
      type(c_ptr) :: p
    end function sym_c_zoo

    function sym_c_exp(e) bind(C, name="sym_exp") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_exp

    function sym_c_log(e) bind(C, name="sym_log") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_log

    function sym_c_factorial(e) bind(C, name="sym_factorial") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_factorial

    function sym_c_subfactorial(e) bind(C, name="sym_subfactorial") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_subfactorial

    function sym_c_factorial2(e) bind(C, name="sym_factorial2") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_factorial2

    function sym_c_rising_factorial(a, b) bind(C, name="sym_rising_factorial") result(p)
      import :: c_ptr
      type(c_ptr), value :: a, b
      type(c_ptr) :: p
    end function sym_c_rising_factorial

    function sym_c_falling_factorial(a, b) bind(C, name="sym_falling_factorial") result(p)
      import :: c_ptr
      type(c_ptr), value :: a, b
      type(c_ptr) :: p
    end function sym_c_falling_factorial

    function sym_c_binomial(a, b) bind(C, name="sym_binomial") result(p)
      import :: c_ptr
      type(c_ptr), value :: a, b
      type(c_ptr) :: p
    end function sym_c_binomial

    function sym_c_add(args, n) bind(C, name="sym_add") result(p)
      import :: c_ptr, c_size_t
      type(c_ptr), intent(in) :: args(*)
      integer(c_size_t), value :: n
      type(c_ptr) :: p
    end function sym_c_add

    function sym_c_mul(args, n) bind(C, name="sym_mul") result(p)
      import :: c_ptr, c_size_t
      type(c_ptr), intent(in) :: args(*)
      integer(c_size_t), value :: n
      type(c_ptr) :: p
    end function sym_c_mul

    function sym_c_pow(a, b) bind(C, name="sym_pow") result(p)
      import :: c_ptr
      type(c_ptr), value :: a, b
      type(c_ptr) :: p
    end function sym_c_pow

    function sym_c_sympify(text) bind(C, name="sym_sympify") result(p)
      import :: c_ptr, c_char
      character(kind=c_char), dimension(*), intent(in) :: text
      type(c_ptr) :: p
    end function sym_c_sympify

    function sym_c_parse_expr(text) bind(C, name="sym_parse_expr") result(p)
      import :: c_ptr, c_char
      character(kind=c_char), dimension(*), intent(in) :: text
      type(c_ptr) :: p
    end function sym_c_parse_expr

    function sym_c_parse_expr_ex(text, flags) bind(C, name="sym_parse_expr_ex") result(p)
      import :: c_ptr, c_char, c_int
      character(kind=c_char), dimension(*), intent(in) :: text
      integer(c_int), value :: flags
      type(c_ptr) :: p
    end function sym_c_parse_expr_ex

    function sym_c_evalf(e, n) bind(C, name="sym_evalf") result(p)
      import :: c_ptr, c_int
      type(c_ptr), value :: e
      integer(c_int), value :: n
      type(c_ptr) :: p
    end function sym_c_evalf

    function sym_c_expand(e) bind(C, name="sym_expand") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_expand

    function sym_c_expand_with_options(e, options) bind(C, name="sym_expand_with_options") result(p)
      import :: c_ptr, sym_expand_options_t
      type(c_ptr), value :: e
      type(sym_expand_options_t), intent(in) :: options
      type(c_ptr) :: p
    end function sym_c_expand_with_options

    function sym_c_expand_mul(e, deep) bind(C, name="sym_expand_mul") result(p)
      import :: c_ptr, c_int
      type(c_ptr), value :: e
      integer(c_int), value :: deep
      type(c_ptr) :: p
    end function sym_c_expand_mul

    function sym_c_expand_power_exp(e, deep) bind(C, name="sym_expand_power_exp") result(p)
      import :: c_ptr, c_int
      type(c_ptr), value :: e
      integer(c_int), value :: deep
      type(c_ptr) :: p
    end function sym_c_expand_power_exp

    function sym_c_expand_func(e, deep) bind(C, name="sym_expand_func") result(p)
      import :: c_ptr, c_int
      type(c_ptr), value :: e
      integer(c_int), value :: deep
      type(c_ptr) :: p
    end function sym_c_expand_func

    function sym_c_assumption(e, fact) bind(C, name="sym_assumption") result(v)
      import :: c_ptr, c_char, c_int
      type(c_ptr), value :: e
      character(kind=c_char), dimension(*), intent(in) :: fact
      integer(c_int) :: v
    end function sym_c_assumption

    function sym_c_str(e) bind(C, name="sym_str") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_str

    function sym_c_srepr(e) bind(C, name="sym_srepr") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_srepr

    function sym_c_latex(e) bind(C, name="sym_latex") result(p)
      import :: c_ptr
      type(c_ptr), value :: e
      type(c_ptr) :: p
    end function sym_c_latex
  end interface

contains

  function c_string(p) result(res)
    type(c_ptr), value :: p
    character(len=:), allocatable :: res
    integer(c_size_t) :: n, i
    character(kind=c_char), pointer :: chars(:)

    if (.not. c_associated(p)) then
      res = ""
      return
    end if
    n = c_strlen(p)
    allocate(character(len=int(n)) :: res)
    if (n == 0) return
    call c_f_pointer(p, chars, [int(n)])
    do i = 1, int(n)
      res(i:i) = chars(i)
    end do
  end function c_string

  subroutine update_error()
    integer(c_int) :: st
    st = sym_c_last_status()
    g_status = st
    if (st == 0_c_int) then
      g_message = ""
    else
      g_message = c_string(sym_c_status_message(st))
    end if
  end subroutine update_error

  subroutine set_local_error(code, message)
    integer(c_int), intent(in) :: code
    character(len=*), intent(in) :: message
    g_status = code
    g_message = message
  end subroutine set_local_error

  function finish_expr(p) result(e)
    type(c_ptr), intent(in) :: p
    type(sym_expr_t) :: e
    call update_error()
    if (g_status == 0_c_int) then
      e%ptr = p
    else
      ! The C ABI returns NULL on failure; free defensively in case a future
      ! implementation ever returns a non-null handle alongside an error.
      if (c_associated(p)) call sym_c_expr_free(p)
      e%ptr = c_null_ptr
    end if
  end function finish_expr

  integer(c_int) function sym_status() result(code)
    code = g_status
  end function sym_status

  function sym_error_message() result(message)
    character(len=:), allocatable :: message
    message = trim(g_message)
  end function sym_error_message

  logical function sym_is_valid(e) result(ok)
    type(sym_expr_t), intent(in) :: e
    ok = c_associated(e%ptr)
  end function sym_is_valid

  function sym_default_expand_options() result(o)
    type(sym_expand_options_t) :: o
    o%deep = 1_c_int
    o%power_base = 1_c_int
    o%power_exp = 1_c_int
    o%mul = 1_c_int
    o%log = 1_c_int
    o%multinomial = 1_c_int
    o%basic = 1_c_int
    o%func = 0_c_int
    o%force = 0_c_int
    o%factor = 0_c_int
    o%exact = 0_c_int
    o%frac = 0_c_int
    o%numer = 0_c_int
    o%denom = 0_c_int
    o%has_modulus = 0_c_int
    o%modulus = 0_c_int64_t
  end function sym_default_expand_options

  function sym_symbol(name) result(e)
    character(len=*), intent(in) :: name
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_symbol(trim(name) // c_null_char))
  end function sym_symbol

  function sym_integer(v) result(e)
    integer(c_int64_t), intent(in) :: v
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_integer(v))
  end function sym_integer

  function sym_rational(a, b) result(e)
    integer(c_int64_t), intent(in) :: a, b
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_rational(a, b))
  end function sym_rational

  function sym_imaginary_unit() result(e)
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_imaginary_unit())
  end function sym_imaginary_unit

  function sym_exp1() result(e)
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_exp1())
  end function sym_exp1

  function sym_pi() result(e)
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_pi())
  end function sym_pi

  function sym_zoo() result(e)
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_zoo())
  end function sym_zoo

  function sym_exp(x) result(e)
    type(sym_expr_t), intent(in) :: x
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_exp(x%ptr))
  end function sym_exp

  function sym_log(x) result(e)
    type(sym_expr_t), intent(in) :: x
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_log(x%ptr))
  end function sym_log

  function sym_factorial(x) result(e)
    type(sym_expr_t), intent(in) :: x
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_factorial(x%ptr))
  end function sym_factorial

  function sym_subfactorial(x) result(e)
    type(sym_expr_t), intent(in) :: x
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_subfactorial(x%ptr))
  end function sym_subfactorial

  function sym_factorial2(x) result(e)
    type(sym_expr_t), intent(in) :: x
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_factorial2(x%ptr))
  end function sym_factorial2

  function sym_rising_factorial(x, k) result(e)
    type(sym_expr_t), intent(in) :: x, k
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_rising_factorial(x%ptr, k%ptr))
  end function sym_rising_factorial

  function sym_falling_factorial(x, k) result(e)
    type(sym_expr_t), intent(in) :: x, k
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_falling_factorial(x%ptr, k%ptr))
  end function sym_falling_factorial

  function sym_binomial(n, k) result(e)
    type(sym_expr_t), intent(in) :: n, k
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_binomial(n%ptr, k%ptr))
  end function sym_binomial

  function sym_add(a, b) result(e)
    type(sym_expr_t), intent(in) :: a, b
    type(sym_expr_t) :: e
    type(c_ptr) :: args(2)
    args(1) = a%ptr
    args(2) = b%ptr
    e = finish_expr(sym_c_add(args, 2_c_size_t))
  end function sym_add

  function sym_mul(a, b) result(e)
    type(sym_expr_t), intent(in) :: a, b
    type(sym_expr_t) :: e
    type(c_ptr) :: args(2)
    args(1) = a%ptr
    args(2) = b%ptr
    e = finish_expr(sym_c_mul(args, 2_c_size_t))
  end function sym_mul

  function sym_pow(a, b) result(e)
    type(sym_expr_t), intent(in) :: a, b
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_pow(a%ptr, b%ptr))
  end function sym_pow

  function sym_div(a, b) result(e)
    type(sym_expr_t), intent(in) :: a, b
    type(sym_expr_t) :: e
    type(sym_expr_t) :: minus_one, inv
    ! The C ABI does not consume its input handles; release the temporaries
    ! explicitly (Fortran has no finalizer on sym_expr_t).
    minus_one = sym_integer(-1_c_int64_t)
    inv = sym_pow(b, minus_one)
    e = sym_mul(a, inv)
    call sym_free(inv)
    call sym_free(minus_one)
  end function sym_div

  function sym_neg(a) result(e)
    type(sym_expr_t), intent(in) :: a
    type(sym_expr_t) :: e
    type(sym_expr_t) :: minus_one
    minus_one = sym_integer(-1_c_int64_t)
    e = sym_mul(a, minus_one)
    call sym_free(minus_one)
  end function sym_neg

  function sym_sympify(text) result(e)
    character(len=*), intent(in) :: text
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_sympify(trim(text) // c_null_char))
  end function sym_sympify

  function sym_parse_expr(text) result(e)
    character(len=*), intent(in) :: text
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_parse_expr(trim(text) // c_null_char))
  end function sym_parse_expr

  function sym_parse_expr_ex(text, flags) result(e)
    character(len=*), intent(in) :: text
    integer(c_int), intent(in) :: flags
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_parse_expr_ex(trim(text) // c_null_char, flags))
  end function sym_parse_expr_ex

  function sym_evalf(x, n) result(e)
    type(sym_expr_t), intent(in) :: x
    integer(c_int), intent(in), optional :: n
    integer(c_int) :: digits
    type(sym_expr_t) :: e
    ! Match the C++/other-binding default of 15 digits.
    if (present(n)) then
      digits = n
    else
      digits = 15_c_int
    end if
    if (digits < 1_c_int) then
      call set_local_error(1_c_int, "evalf digits must be >= 1")
      e%ptr = c_null_ptr
      return
    end if
    e = finish_expr(sym_c_evalf(x%ptr, digits))
  end function sym_evalf

  function sym_expand(x) result(e)
    type(sym_expr_t), intent(in) :: x
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_expand(x%ptr))
  end function sym_expand

  function sym_expand_with_options(x, options) result(e)
    type(sym_expr_t), intent(in) :: x
    type(sym_expand_options_t), intent(in) :: options
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_expand_with_options(x%ptr, options))
  end function sym_expand_with_options

  function sym_expand_mul(x, deep) result(e)
    type(sym_expr_t), intent(in) :: x
    logical, intent(in) :: deep
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_expand_mul(x%ptr, merge(1_c_int, 0_c_int, deep)))
  end function sym_expand_mul

  function sym_expand_power_exp(x, deep) result(e)
    type(sym_expr_t), intent(in) :: x
    logical, intent(in) :: deep
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_expand_power_exp(x%ptr, merge(1_c_int, 0_c_int, deep)))
  end function sym_expand_power_exp

  function sym_expand_func(x, deep) result(e)
    type(sym_expr_t), intent(in) :: x
    logical, intent(in) :: deep
    type(sym_expr_t) :: e
    e = finish_expr(sym_c_expand_func(x%ptr, merge(1_c_int, 0_c_int, deep)))
  end function sym_expand_func

  function sym_assumption(x, fact) result(code)
    type(sym_expr_t), intent(in) :: x
    character(len=*), intent(in) :: fact
    integer(c_int) :: code
    if (.not. c_associated(x%ptr)) then
      call set_local_error(1_c_int, "expression handle is null")
      code = sym_unknown
      return
    end if
    code = sym_c_assumption(x%ptr, trim(fact) // c_null_char)
    call update_error()
  end function sym_assumption

  function sym_str(x) result(res)
    type(sym_expr_t), intent(in) :: x
    character(len=:), allocatable :: res
    type(c_ptr) :: p
    p = sym_c_str(x%ptr)
    call update_error()
    res = c_string(p)
    if (c_associated(p)) call sym_c_string_free(p)
  end function sym_str

  function sym_srepr(x) result(res)
    type(sym_expr_t), intent(in) :: x
    character(len=:), allocatable :: res
    type(c_ptr) :: p
    p = sym_c_srepr(x%ptr)
    call update_error()
    res = c_string(p)
    if (c_associated(p)) call sym_c_string_free(p)
  end function sym_srepr

  function sym_latex(x) result(res)
    type(sym_expr_t), intent(in) :: x
    character(len=:), allocatable :: res
    type(c_ptr) :: p
    p = sym_c_latex(x%ptr)
    call update_error()
    res = c_string(p)
    if (c_associated(p)) call sym_c_string_free(p)
  end function sym_latex

  subroutine sym_free(x)
    type(sym_expr_t), intent(inout) :: x
    if (c_associated(x%ptr)) then
      call sym_c_expr_free(x%ptr)
      x%ptr = c_null_ptr
    end if
  end subroutine sym_free

  function expr_str(self) result(res)
    class(sym_expr_t), intent(in) :: self
    character(len=:), allocatable :: res
    res = sym_str(self)
  end function expr_str

  function expr_srepr(self) result(res)
    class(sym_expr_t), intent(in) :: self
    character(len=:), allocatable :: res
    res = sym_srepr(self)
  end function expr_srepr

  function expr_latex(self) result(res)
    class(sym_expr_t), intent(in) :: self
    character(len=:), allocatable :: res
    res = sym_latex(self)
  end function expr_latex

  function expr_evalf(self, n) result(e)
    class(sym_expr_t), intent(in) :: self
    integer(c_int), intent(in), optional :: n
    type(sym_expr_t) :: e
    if (present(n)) then
      e = sym_evalf(self, n)
    else
      e = sym_evalf(self)
    end if
  end function expr_evalf

  function expr_expand(self) result(e)
    class(sym_expr_t), intent(in) :: self
    type(sym_expr_t) :: e
    e = sym_expand(self)
  end function expr_expand

  subroutine expr_free(self)
    class(sym_expr_t), intent(inout) :: self
    call sym_free(self)
  end subroutine expr_free

end module symcpp
