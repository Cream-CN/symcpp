! Basic SymC++ Fortran binding test.
program test_symcpp
  use, intrinsic :: iso_c_binding
  use symcpp
  implicit none

  type(sym_expr_t) :: x, one, two, sum, expr, expanded, ev, pi, parsed, modded
  type(sym_expr_t) :: negx, divx
  type(sym_expand_options_t) :: opts
  character(len=:), allocatable :: s

  x = sym_symbol("x")
  one = sym_integer(1_c_int64_t)
  two = sym_integer(2_c_int64_t)
  sum = sym_add(x, one)
  expr = sym_pow(sum, two)
  call check_ok("construct")
  s = sym_str(expr)
  call check_string("expr", s, "(x + 1)**2")
  s = sym_srepr(expr)
  call check_string("srepr", s, "Pow(Add(Integer(1), Symbol('x')), Integer(2))")
  s = sym_latex(expr)
  call check_string("latex", s, '\left(x + 1\right)^{2}')

  expanded = sym_expand(expr)
  call check_ok("expand")
  s = sym_str(expanded)
  call check_string("expanded", s, "x**2 + 2*x + 1")

  pi = sym_pi()
  ev = sym_evalf(pi, 15_c_int)
  call check_ok("evalf")
  s = sym_str(ev)
  call check_string("evalf pi", s, "3.14159265358979")
  call sym_free(ev)

  ! n is optional and defaults to 15 digits, both as a free function and as
  ! a type-bound method.
  ev = sym_evalf(pi)
  call check_ok("evalf default")
  s = sym_str(ev)
  call check_string("evalf default pi", s, "3.14159265358979")
  call sym_free(ev)
  ev = pi%evalf()
  call check_ok("method evalf default")
  s = sym_str(ev)
  call check_string("method evalf default pi", s, "3.14159265358979")
  call sym_free(ev)

  negx = sym_neg(x)
  call check_ok("neg")
  s = sym_str(negx)
  call check_string("neg", s, "-x")
  divx = sym_div(x, two)
  call check_ok("div")
  s = sym_str(divx)
  call check_string("div", s, "x/2")

  parsed = sym_parse_expr_ex("2x^2", ior(sym_parse_implicit, sym_parse_convert_xor))
  call check_ok("parse_expr_ex")
  s = sym_str(parsed)
  call check_string("parsed", s, "2*x**2")
  call sym_free(parsed)

  opts = sym_default_expand_options()
  opts%modulus = 5_c_int64_t
  opts%has_modulus = 1_c_int
  if (c_sizeof(opts) /= 72_c_size_t) then
    print *, "sym_expand_options_t ABI size mismatch: ", c_sizeof(opts)
    stop 1
  end if
  parsed = sym_parse_expr("(3*x + 1)**2")
  modded = sym_expand_with_options(parsed, opts)
  call check_ok("expand_with_options")
  s = sym_str(modded)
  call check_string("mod expand", s, "4*x**2 + x + 1")
  call sym_free(parsed)

  if (sym_assumption(two, "positive") /= sym_true) then
    print *, "assumption positive failed"
    stop 1
  end if
  call check_ok("assumption")

  s = expanded%latex()
  call check_ok("method latex")
  call check_string("method latex", s, "x^{2} + 2 x + 1")

  call sym_free(x)
  call sym_free(one)
  call sym_free(two)
  call sym_free(sum)
  call sym_free(expr)
  call sym_free(expanded)
  call sym_free(ev)
  call sym_free(pi)
  call sym_free(parsed)
  call sym_free(modded)
  call sym_free(negx)
  call sym_free(divx)

  ! Invalid input must set status and return null handles.
  parsed = sym_rational(1_c_int64_t, 0_c_int64_t)
  if (sym_status() == 0_c_int) then
    print *, "expected error for rational(1,0)"
    stop 1
  end if
  if (sym_is_valid(parsed)) then
    print *, "expected null handle after error"
    stop 1
  end if
  if (len(sym_error_message()) == 0) then
    print *, "expected non-empty error message"
    stop 1
  end if
  call sym_free(parsed)

  ! evalf with zero digits is rejected at the binding boundary.
  pi = sym_pi()
  ev = sym_evalf(pi, 0_c_int)
  if (sym_status() == 0_c_int .or. sym_is_valid(ev)) then
    print *, "expected error and null handle for evalf(pi, 0)"
    stop 1
  end if
  call sym_free(ev)
  call sym_free(pi)

  ! A null expression handle must be rejected without dereferencing it.
  if (sym_assumption(x, "positive") /= sym_unknown) then
    print *, "assumption on a freed handle should return unknown"
    stop 1
  end if
  if (sym_status() == 0_c_int) then
    print *, "expected error status for assumption on a null handle"
    stop 1
  end if

  print *, "symcpp Fortran binding tests passed"
contains
  subroutine check_ok(label)
    character(len=*), intent(in) :: label
    if (sym_status() /= 0_c_int) then
      print *, "error in ", label, ": status=", sym_status(), &
        " message=", sym_error_message()
      stop 1
    end if
  end subroutine check_ok

  subroutine check_string(label, actual, expected)
    character(len=*), intent(in) :: label, actual, expected
    if (actual /= expected) then
      print *, "mismatch in ", label, ": got [", actual, "] expected [", expected, "]"
      stop 1
    end if
  end subroutine check_string
end program test_symcpp
