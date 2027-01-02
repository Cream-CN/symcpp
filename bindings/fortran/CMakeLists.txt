cmake_minimum_required(VERSION 3.16)
project(symcpp_fortran LANGUAGES Fortran)

set(SYMCPP_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build" CACHE PATH
    "Directory containing the SymC++ shared C ABI library")

find_library(SYMCPP_C_LIBRARY
  NAMES symcpp_c
  PATHS "${SYMCPP_LIB_DIR}"
  NO_DEFAULT_PATH)
if(NOT SYMCPP_C_LIBRARY)
  message(FATAL_ERROR "symcpp_c shared library not found in ${SYMCPP_LIB_DIR}")
endif()

add_library(symcpp_fortran STATIC src/symcpp.f90)
target_compile_options(symcpp_fortran PRIVATE -Wall -Wextra -std=f2008)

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
  set_tests_properties(fortran_basic PROPERTIES
    ENVIRONMENT "PATH=${SYMCPP_LIB_DIR};$ENV{PATH}")
else()
  set_tests_properties(fortran_basic PROPERTIES
    ENVIRONMENT "LD_LIBRARY_PATH=${SYMCPP_LIB_DIR}:$ENV{LD_LIBRARY_PATH}")
endif()
