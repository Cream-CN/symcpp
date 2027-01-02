program basic
  use, intrinsic :: iso_c_binding
  use symcpp
  implicit none

  type(sym_expr_t) :: x, one, two, sum, expr, expanded
  character(len=:), allocatable :: s

  x = sym_symbol("x")
  one = sym_integer(1_c_int64_t)
  two = sym_integer(2_c_int64_t)
  sum = sym_add(x, one)
  expr = sym_pow(sum, two)
  expanded = sym_expand(expr)

  s = sym_str(expr)
  print *, "expr     = ", s
  s = sym_str(expanded)
  print *, "expanded = ", s
  s = sym_latex(expanded)
  print *, "latex    = ", s

  call sym_free(x)
  call sym_free(one)
  call sym_free(two)
  call sym_free(sum)
  call sym_free(expr)
  call sym_free(expanded)
end program basic
