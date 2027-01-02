cmake_minimum_required(VERSION 3.16)
project(symcpp_fortran LANGUAGES Fortran)

set(SYMCPP_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build" CACHE PATH
    "Directory containing the SymC++ shared C ABI library")

if(WIN32)
  find_file(SYMCPP_C_LIBRARY
    NAMES symcpp_c.lib libsymcpp_c.dll.a
    PATHS "${SYMCPP_LIB_DIR}"
    NO_DEFAULT_PATH)
else()
  find_library(SYMCPP_C_LIBRARY
    NAMES symcpp_c
    PATHS "${SYMCPP_LIB_DIR}"
    NO_DEFAULT_PATH)
endif()
if(NOT SYMCPP_C_LIBRARY)
  message(FATAL_ERROR "symcpp_c shared library not found in ${SYMCPP_LIB_DIR}")
endif()

add_library(symcpp_fortran STATIC src/symcpp.f90)
if(CMAKE_Fortran_COMPILER_ID STREQUAL "IntelLLVM")
  # Intel ifx (LLVM-based) is the tested Intel Fortran compiler.  Classic
  # ifort is intentionally not guaranteed/supported by this build file.
  if(WIN32)
    target_compile_options(symcpp_fortran PRIVATE /warn:all /stand:f08)
  else()
    target_compile_options(symcpp_fortran PRIVATE -warn all -stand f08)
  endif()
else()
  target_compile_options(symcpp_fortran PRIVATE -Wall -Wextra -std=f2008)
endif()

add_executable(symcpp_fortran_test tests/test_symcpp.f90)
target_link_libraries(symcpp_fortran_test PRIVATE symcpp_fortran "${SYMCPP_C_LIBRARY}")
set_target_properties(symcpp_fortran_test PROPERTIES
  BUILD_RPATH "${SYMCPP_LIB_DIR}"
  INSTALL_RPATH "${SYMCPP_LIB_DIR}")

add_executable(symcpp_fortran_example examples/basic.f90)
target_link_libraries(symcpp_fortran_example PRIVATE symcpp_fortran "${SYMCPP_C_LIBRARY}")
set_target_properties(symcpp_fortran_example PROPERTIES
  BUILD_RPATH "${SYMCPP_LIB_DIR}"
  INSTALL_RPATH "${SYMCPP_LIB_DIR}")

enable_testing()
add_test(NAME fortran_basic COMMAND symcpp_fortran_test)
if(WIN32)
  if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.22)
    set_tests_properties(fortran_basic PROPERTIES
      ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${SYMCPP_LIB_DIR}")
  else()
    file(TO_NATIVE_PATH "${SYMCPP_LIB_DIR}" _symcpp_lib_native)
    string(REPLACE ";" "\\;" _symcpp_path_escaped "$ENV{PATH}")
    set_tests_properties(fortran_basic PROPERTIES
      ENVIRONMENT "PATH=${_symcpp_lib_native}\\;${_symcpp_path_escaped}")
  endif()
else()
  set_tests_properties(fortran_basic PROPERTIES
    ENVIRONMENT "LD_LIBRARY_PATH=${SYMCPP_LIB_DIR}:$ENV{LD_LIBRARY_PATH}")
endif()
