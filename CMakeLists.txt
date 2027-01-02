cmake_minimum_required(VERSION 3.16)
project(symcpp VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SYMCPP_BUILD_TESTS "Build SymC++ tests" ON)
option(SYMCPP_BUILD_SHARED "Build shared C ABI library for language bindings" ON)

# Boost is a build-time dependency only; its headers stay inside src/.
find_package(Boost 1.66 REQUIRED)

set(SYMCPP_SOURCES
    src/core/coreerrors.cpp
    src/core/singleton.cpp
    src/core/basic.cpp
    src/core/cache.cpp
    src/core/symbol.cpp
    src/core/numbers.cpp
    src/core/mpf.cpp
    src/core/mpfc.cpp
    src/core/float.cpp
    src/core/numval.cpp
    src/core/expr.cpp
    src/core/add.cpp
    src/core/mul.cpp
    src/core/power.cpp
    src/core/evalf.cpp
    src/core/expand.cpp
    src/core/exprtools_factors.cpp
    src/core/exprtools.cpp
    src/core/assumptions.cpp
    src/core/assumptions_handlers.cpp
    src/core/assumptions_rules.cpp
    src/core/numeric_sign.cpp
    src/functions/elementary/exponential.cpp
    src/functions/combinatorial/factorials.cpp
    src/logic/boolalg.cpp
    src/parsing/sympy_parser.cpp
    src/parsing/sympify.cpp
    src/printing/str.cpp
    src/printing/repr.cpp
    src/printing/latex.cpp
    src/ntheory/primetest.cpp
    src/ntheory/generate.cpp
    src/ntheory/factor_.cpp
    src/ntheory/modular.cpp
    src/ntheory/residue_ntheory.cpp
    src/ntheory/digits.cpp
    src/polys/domains/domain.cpp
    src/polys/domains/pythonrational.cpp
    src/polys/domains/integerring.cpp
    src/polys/domains/rationalfield.cpp
    src/polys/polytools.cpp
    src/utilities/timeutils.cpp
    src/utilities/iterables.cpp
    src/utilities/py_container.cpp
    src/sets/sets.cpp
    src/simplify/powsimp.cpp
    src/simplify/radsimp.cpp
    src/simplify/simplify.cpp
    src/matrices/matrices.cpp
    src/solvers/solvers.cpp
    src/series/series.cpp
    src/series/limits.cpp
    src/integrals/integrals.cpp
    src/codegen/codegen.cpp
)

add_library(symcpp STATIC ${SYMCPP_SOURCES})
set_target_properties(symcpp PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(symcpp
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${Boost_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(symcpp PUBLIC cxx_std_14)
if(MSVC)
    target_compile_options(symcpp PRIVATE /W4)
else()
    target_compile_options(symcpp PRIVATE -Wall -Wextra -pedantic)
endif()

add_library(symcpp_c STATIC src/capi/symcpp_c.cpp)
target_include_directories(symcpp_c PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(symcpp_c PUBLIC symcpp)

if(SYMCPP_BUILD_SHARED)
    add_library(symcpp_c_shared SHARED src/capi/symcpp_c.cpp)
    set_target_properties(symcpp_c_shared PROPERTIES
        OUTPUT_NAME symcpp_c
        POSITION_INDEPENDENT_CODE ON
        WINDOWS_EXPORT_ALL_SYMBOLS ON)
    target_include_directories(symcpp_c_shared PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(symcpp_c_shared PUBLIC symcpp)
endif()

if(SYMCPP_BUILD_TESTS)
    enable_testing()

    add_executable(symcpp_golden_runner tests/golden/runner.cpp)
    target_link_libraries(symcpp_golden_runner PRIVATE symcpp)
    target_include_directories(symcpp_golden_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(symcpp_golden_runner PRIVATE
        SYMCPP_GOLDEN_FILE="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden.tsv")
    add_test(NAME golden COMMAND symcpp_golden_runner)

    add_executable(symcpp_assumptions_runner tests/golden/assumptions_runner.cpp)
    target_link_libraries(symcpp_assumptions_runner PRIVATE symcpp)
    target_include_directories(symcpp_assumptions_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME assumptions COMMAND symcpp_assumptions_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_assumptions.tsv")

    add_executable(symcpp_evalf_runner tests/golden/runner.cpp)
    target_link_libraries(symcpp_evalf_runner PRIVATE symcpp)
    target_include_directories(symcpp_evalf_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME evalf COMMAND symcpp_evalf_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_evalf.tsv")

    add_executable(symcpp_boolalg_runner tests/golden/runner.cpp)
    target_link_libraries(symcpp_boolalg_runner PRIVATE symcpp)
    target_include_directories(symcpp_boolalg_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME boolalg_golden COMMAND symcpp_boolalg_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_boolalg.tsv")

    add_executable(symcpp_boolalg_api_test tests/boolalg/boolalg_api_test.cpp)
    target_link_libraries(symcpp_boolalg_api_test PRIVATE symcpp)
    add_test(NAME boolalg_api COMMAND symcpp_boolalg_api_test)

    add_executable(symcpp_elementary_runner tests/golden/runner.cpp)
    target_link_libraries(symcpp_elementary_runner PRIVATE symcpp)
    target_include_directories(symcpp_elementary_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME elementary_golden COMMAND symcpp_elementary_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_elementary.tsv")

    add_executable(symcpp_elementary_assumptions_runner tests/golden/assumptions_runner.cpp)
    target_link_libraries(symcpp_elementary_assumptions_runner PRIVATE symcpp)
    target_include_directories(symcpp_elementary_assumptions_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME elementary_assumptions COMMAND symcpp_elementary_assumptions_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_elementary_assumptions.tsv")

    add_executable(symcpp_elementary_evalf_runner tests/golden/runner.cpp)
    target_link_libraries(symcpp_elementary_evalf_runner PRIVATE symcpp)
    target_include_directories(symcpp_elementary_evalf_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME elementary_evalf COMMAND symcpp_elementary_evalf_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_elementary_evalf.tsv")

    add_executable(symcpp_elementary_api_test tests/elementary/elementary_api_test.cpp)
    target_link_libraries(symcpp_elementary_api_test PRIVATE symcpp)
    add_test(NAME elementary_api COMMAND symcpp_elementary_api_test)

    add_executable(symcpp_combinatorial_runner tests/golden/runner.cpp)
    target_link_libraries(symcpp_combinatorial_runner PRIVATE symcpp)
    target_include_directories(symcpp_combinatorial_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME combinatorial_golden COMMAND symcpp_combinatorial_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_combinatorial.tsv")

    add_executable(symcpp_combinatorial_assumptions_runner tests/golden/assumptions_runner.cpp)
    target_link_libraries(symcpp_combinatorial_assumptions_runner PRIVATE symcpp)
    target_include_directories(symcpp_combinatorial_assumptions_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME combinatorial_assumptions COMMAND symcpp_combinatorial_assumptions_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_combinatorial_assumptions.tsv")

    add_executable(symcpp_combinatorial_evalf_runner tests/golden/runner.cpp)
    target_link_libraries(symcpp_combinatorial_evalf_runner PRIVATE symcpp)
    target_include_directories(symcpp_combinatorial_evalf_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME combinatorial_evalf COMMAND symcpp_combinatorial_evalf_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_combinatorial_evalf.tsv")

    add_executable(symcpp_combinatorial_api_test tests/combinatorial/combinatorial_api_test.cpp)
    target_link_libraries(symcpp_combinatorial_api_test PRIVATE symcpp)
    add_test(NAME combinatorial_api COMMAND symcpp_combinatorial_api_test)

    add_executable(symcpp_parsing_runner tests/golden/parsing_runner.cpp)
    target_link_libraries(symcpp_parsing_runner PRIVATE symcpp)
    target_include_directories(symcpp_parsing_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME parsing_golden COMMAND symcpp_parsing_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_parsing.tsv")

    add_executable(symcpp_parsing_api_test tests/parsing/parsing_api_test.cpp)
    target_link_libraries(symcpp_parsing_api_test PRIVATE symcpp)
    add_test(NAME parsing_api COMMAND symcpp_parsing_api_test)

    add_executable(symcpp_ntheory_runner tests/golden/ntheory_runner.cpp)
    target_link_libraries(symcpp_ntheory_runner PRIVATE symcpp)
    target_include_directories(symcpp_ntheory_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME ntheory_golden COMMAND symcpp_ntheory_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_ntheory.tsv")

    add_executable(symcpp_ntheory_api_test tests/ntheory/ntheory_api_test.cpp)
    target_link_libraries(symcpp_ntheory_api_test PRIVATE symcpp)
    add_test(NAME ntheory_api COMMAND symcpp_ntheory_api_test)

    add_executable(symcpp_domains_runner tests/golden/domains_runner.cpp)
    target_link_libraries(symcpp_domains_runner PRIVATE symcpp)
    target_include_directories(symcpp_domains_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME domains_golden COMMAND symcpp_domains_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_domains.tsv")

    add_executable(symcpp_domains_api_test tests/polys/domains_api_test.cpp)
    target_link_libraries(symcpp_domains_api_test PRIVATE symcpp)
    add_test(NAME domains_api COMMAND symcpp_domains_api_test)

    add_executable(symcpp_polytools_runner tests/golden/polytools_runner.cpp)
    target_link_libraries(symcpp_polytools_runner PRIVATE symcpp)
    target_include_directories(symcpp_polytools_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME polytools_golden COMMAND symcpp_polytools_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_polytools.tsv")

    add_executable(symcpp_polytools_api_test tests/polys/polytools_api_test.cpp)
    target_link_libraries(symcpp_polytools_api_test PRIVATE symcpp)
    add_test(NAME polytools_api COMMAND symcpp_polytools_api_test)

    add_executable(symcpp_expand_runner tests/golden/expand_runner.cpp)
    target_link_libraries(symcpp_expand_runner PRIVATE symcpp)
    add_test(NAME expand_golden COMMAND symcpp_expand_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_expand.tsv")

    add_executable(symcpp_expand_api_test tests/core/expand_api_test.cpp)
    target_link_libraries(symcpp_expand_api_test PRIVATE symcpp)
    add_test(NAME expand_api COMMAND symcpp_expand_api_test)

    add_executable(symcpp_latex_runner tests/golden/latex_runner.cpp)
    target_link_libraries(symcpp_latex_runner PRIVATE symcpp)
    target_include_directories(symcpp_latex_runner PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden)
    add_test(NAME latex_golden COMMAND symcpp_latex_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_latex.tsv")
    add_test(NAME latex_settings_golden COMMAND symcpp_latex_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_latex_settings.tsv")

    add_executable(symcpp_latex_api_test tests/printing/latex_api_test.cpp)
    target_link_libraries(symcpp_latex_api_test PRIVATE symcpp)
    add_test(NAME latex_api COMMAND symcpp_latex_api_test)

    add_executable(symcpp_c_smoke tests/capi/smoke.c)
    set_target_properties(symcpp_c_smoke PROPERTIES LINKER_LANGUAGE CXX)
    target_link_libraries(symcpp_c_smoke PRIVATE symcpp_c)
    add_test(NAME capi_smoke COMMAND symcpp_c_smoke)

    add_executable(symcpp_utilities_runner tests/golden/utilities_runner.cpp)
    target_link_libraries(symcpp_utilities_runner PRIVATE symcpp)
    add_test(NAME utilities_golden COMMAND symcpp_utilities_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_utilities.tsv")

    add_executable(symcpp_utilities_api_test tests/utilities/utilities_api_test.cpp)
    target_link_libraries(symcpp_utilities_api_test PRIVATE symcpp)
    add_test(NAME utilities_api COMMAND symcpp_utilities_api_test)

    add_executable(symcpp_sets_runner tests/golden/sets_runner.cpp)
    target_link_libraries(symcpp_sets_runner PRIVATE symcpp)
    add_test(NAME sets_golden COMMAND symcpp_sets_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_sets.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_sets_relations.tsv")

    add_executable(symcpp_sets_api_test tests/sets/sets_api_test.cpp)
    target_link_libraries(symcpp_sets_api_test PRIVATE symcpp)
    add_test(NAME sets_api COMMAND symcpp_sets_api_test)

    add_executable(symcpp_simplify_runner tests/golden/simplify_runner.cpp)
    target_link_libraries(symcpp_simplify_runner PRIVATE symcpp)
    add_test(NAME simplify_golden COMMAND symcpp_simplify_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_fraction.tsv")

    add_executable(symcpp_simplify_api_test tests/simplify/simplify_api_test.cpp)
    target_link_libraries(symcpp_simplify_api_test PRIVATE symcpp)
    add_test(NAME simplify_api COMMAND symcpp_simplify_api_test)

    add_executable(symcpp_simplify_radsimp_runner
        tests/golden/simplify_radsimp_runner.cpp)
    target_link_libraries(symcpp_simplify_radsimp_runner PRIVATE symcpp)
    add_test(NAME simplify_radsimp_golden COMMAND symcpp_simplify_radsimp_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_collect_sqrt.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_collect_sqrt_terms.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_split_surds.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_rad_rationalize.tsv")

    add_executable(symcpp_simplify_radsimp_api_test
        tests/simplify/simplify_radsimp_api_test.cpp)
    target_link_libraries(symcpp_simplify_radsimp_api_test PRIVATE symcpp)
    add_test(NAME simplify_radsimp_api
        COMMAND symcpp_simplify_radsimp_api_test)

    add_executable(symcpp_simplify_logcombine_runner
        tests/golden/simplify_logcombine_runner.cpp)
    target_link_libraries(symcpp_simplify_logcombine_runner PRIVATE symcpp)
    add_test(NAME simplify_logcombine_golden
        COMMAND symcpp_simplify_logcombine_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_logcombine.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_inversecombine.tsv")

    add_executable(symcpp_simplify_logcombine_api_test
        tests/simplify/simplify_logcombine_api_test.cpp)
    target_link_libraries(symcpp_simplify_logcombine_api_test PRIVATE symcpp)
    add_test(NAME simplify_logcombine_api
        COMMAND symcpp_simplify_logcombine_api_test)

    add_executable(symcpp_simplify_signsimp_runner
        tests/golden/simplify_signsimp_runner.cpp)
    target_link_libraries(symcpp_simplify_signsimp_runner PRIVATE symcpp)
    add_test(NAME simplify_signsimp_golden
        COMMAND symcpp_simplify_signsimp_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_signsimp.tsv")

    add_executable(symcpp_simplify_signsimp_api_test
        tests/simplify/simplify_signsimp_api_test.cpp)
    target_link_libraries(symcpp_simplify_signsimp_api_test PRIVATE symcpp)
    add_test(NAME simplify_signsimp_api
        COMMAND symcpp_simplify_signsimp_api_test)

    add_executable(symcpp_simplify_fraction_expand_runner
        tests/golden/simplify_fraction_expand_runner.cpp)
    target_link_libraries(symcpp_simplify_fraction_expand_runner PRIVATE symcpp)
    add_test(NAME simplify_fraction_expand_golden
        COMMAND symcpp_simplify_fraction_expand_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_fraction_expand.tsv")

    add_executable(symcpp_simplify_fraction_expand_api_test
        tests/simplify/simplify_fraction_expand_api_test.cpp)
    target_link_libraries(symcpp_simplify_fraction_expand_api_test PRIVATE symcpp)
    add_test(NAME simplify_fraction_expand_api
        COMMAND symcpp_simplify_fraction_expand_api_test)

    add_executable(symcpp_simplify_collect_runner
        tests/golden/simplify_collect_runner.cpp)
    target_link_libraries(symcpp_simplify_collect_runner PRIVATE symcpp)
    add_test(NAME simplify_collect_golden
        COMMAND symcpp_simplify_collect_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_collect.tsv")

    add_executable(symcpp_simplify_collect_api_test
        tests/simplify/simplify_collect_api_test.cpp)
    target_link_libraries(symcpp_simplify_collect_api_test PRIVATE symcpp)
    add_test(NAME simplify_collect_api
        COMMAND symcpp_simplify_collect_api_test)

    add_executable(symcpp_simplify_clear_coefficients_runner
        tests/golden/simplify_clear_coefficients_runner.cpp)
    target_link_libraries(symcpp_simplify_clear_coefficients_runner PRIVATE symcpp)
    add_test(NAME simplify_clear_coefficients_golden
        COMMAND symcpp_simplify_clear_coefficients_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_clear_coefficients.tsv")

    add_executable(symcpp_simplify_clear_coefficients_api_test
        tests/simplify/simplify_clear_coefficients_api_test.cpp)
    target_link_libraries(symcpp_simplify_clear_coefficients_api_test PRIVATE symcpp)
    add_test(NAME simplify_clear_coefficients_api
        COMMAND symcpp_simplify_clear_coefficients_api_test)

    add_executable(symcpp_gcd_terms_runner
        tests/golden/gcd_terms_runner.cpp)
    target_link_libraries(symcpp_gcd_terms_runner PRIVATE symcpp)
    add_test(NAME gcd_terms_golden
        COMMAND symcpp_gcd_terms_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_gcd_terms.tsv")

    add_executable(symcpp_exprtools_gcd_terms_api_test
        tests/core/exprtools_gcd_terms_api_test.cpp)
    target_link_libraries(symcpp_exprtools_gcd_terms_api_test PRIVATE symcpp)
    add_test(NAME exprtools_gcd_terms_api
        COMMAND symcpp_exprtools_gcd_terms_api_test)

    add_executable(symcpp_factor_terms_runner
        tests/golden/factor_terms_runner.cpp)
    target_link_libraries(symcpp_factor_terms_runner PRIVATE symcpp)
    add_test(NAME factor_terms_golden
        COMMAND symcpp_factor_terms_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_factor_terms.tsv")

    add_executable(symcpp_exprtools_factor_terms_api_test
        tests/core/exprtools_factor_terms_api_test.cpp)
    target_link_libraries(symcpp_exprtools_factor_terms_api_test PRIVATE symcpp)
    add_test(NAME exprtools_factor_terms_api
        COMMAND symcpp_exprtools_factor_terms_api_test)

    add_executable(symcpp_simplify_collect_const_runner
        tests/golden/simplify_collect_const_runner.cpp)
    target_link_libraries(symcpp_simplify_collect_const_runner PRIVATE symcpp)
    add_test(NAME simplify_collect_const_golden
        COMMAND symcpp_simplify_collect_const_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_collect_const.tsv")

    add_executable(symcpp_simplify_collect_const_api_test
        tests/simplify/simplify_collect_const_api_test.cpp)
    target_link_libraries(symcpp_simplify_collect_const_api_test PRIVATE symcpp)
    add_test(NAME simplify_collect_const_api
        COMMAND symcpp_simplify_collect_const_api_test)

    add_executable(symcpp_simplify_main_runner
        tests/golden/simplify_main_runner.cpp)
    target_link_libraries(symcpp_simplify_main_runner PRIVATE symcpp)
    add_test(NAME simplify_main_golden
        COMMAND symcpp_simplify_main_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_simplify_main.tsv")

    add_executable(symcpp_simplify_main_api_test
        tests/simplify/simplify_main_api_test.cpp)
    target_link_libraries(symcpp_simplify_main_api_test PRIVATE symcpp)
    add_test(NAME simplify_main_api
        COMMAND symcpp_simplify_main_api_test)


    add_executable(symcpp_matrices_basic_runner
        tests/golden/matrices_basic_runner.cpp)
    target_link_libraries(symcpp_matrices_basic_runner PRIVATE symcpp)
    add_test(NAME matrices_basic_golden
        COMMAND symcpp_matrices_basic_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_matrices_basic.tsv")

    add_executable(symcpp_matrices_basic_api_test
        tests/matrices/matrices_basic_api_test.cpp)
    target_link_libraries(symcpp_matrices_basic_api_test PRIVATE symcpp)
    add_test(NAME matrices_basic_api
        COMMAND symcpp_matrices_basic_api_test)

    add_executable(symcpp_matrices_det_runner
        tests/golden/matrices_det_runner.cpp)
    target_link_libraries(symcpp_matrices_det_runner PRIVATE symcpp)
    add_test(NAME matrices_det_golden
        COMMAND symcpp_matrices_det_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_matrices_det.tsv")

    add_executable(symcpp_matrices_det_api_test
        tests/matrices/matrices_det_api_test.cpp)
    target_link_libraries(symcpp_matrices_det_api_test PRIVATE symcpp)
    add_test(NAME matrices_det_api
        COMMAND symcpp_matrices_det_api_test)

    add_executable(symcpp_matrices_eigen_runner
        tests/golden/matrices_eigen_runner.cpp)
    target_link_libraries(symcpp_matrices_eigen_runner PRIVATE symcpp)
    add_test(NAME matrices_eigen_golden
        COMMAND symcpp_matrices_eigen_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_matrices_eigen.tsv")

    add_executable(symcpp_matrices_eigen_api_test
        tests/matrices/matrices_eigen_api_test.cpp)
    target_link_libraries(symcpp_matrices_eigen_api_test PRIVATE symcpp)
    add_test(NAME matrices_eigen_api
        COMMAND symcpp_matrices_eigen_api_test)

    add_executable(symcpp_solvers_equations_runner
        tests/golden/solvers_equations_runner.cpp)
    target_link_libraries(symcpp_solvers_equations_runner PRIVATE symcpp)
    add_test(NAME solvers_equations_golden
        COMMAND symcpp_solvers_equations_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_solvers_equations.tsv")

    add_executable(symcpp_solvers_equations_api_test
        tests/solvers/solvers_equations_api_test.cpp)
    target_link_libraries(symcpp_solvers_equations_api_test PRIVATE symcpp)
    add_test(NAME solvers_equations_api
        COMMAND symcpp_solvers_equations_api_test)

    add_executable(symcpp_solvers_extras_runner
        tests/golden/solvers_extras_runner.cpp)
    target_link_libraries(symcpp_solvers_extras_runner PRIVATE symcpp)
    add_test(NAME solvers_systems_golden
        COMMAND symcpp_solvers_extras_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_solvers_systems.tsv")
    add_test(NAME solvers_inequalities_golden
        COMMAND symcpp_solvers_extras_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_solvers_inequalities.tsv")
    add_test(NAME solvers_ode_golden
        COMMAND symcpp_solvers_extras_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_solvers_ode.tsv")

    add_executable(symcpp_solvers_extras_api_test
        tests/solvers/solvers_extras_api_test.cpp)
    target_link_libraries(symcpp_solvers_extras_api_test PRIVATE symcpp)
    add_test(NAME solvers_extras_api
        COMMAND symcpp_solvers_extras_api_test)

    add_executable(symcpp_series_runner tests/golden/series_runner.cpp)
    target_link_libraries(symcpp_series_runner PRIVATE symcpp)
    add_test(NAME series_golden
        COMMAND symcpp_series_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_series.tsv")

    add_executable(symcpp_series_api_test tests/series/series_api_test.cpp)
    target_link_libraries(symcpp_series_api_test PRIVATE symcpp)
    add_test(NAME series_api COMMAND symcpp_series_api_test)

    add_executable(symcpp_codegen_runner tests/golden/codegen_runner.cpp)
    target_link_libraries(symcpp_codegen_runner PRIVATE symcpp)
    add_test(NAME codegen_golden
        COMMAND symcpp_codegen_runner
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_codegen.tsv")

    add_executable(symcpp_codegen_api_test tests/codegen/codegen_api_test.cpp)
    target_link_libraries(symcpp_codegen_api_test PRIVATE symcpp)
    add_test(NAME codegen_api COMMAND symcpp_codegen_api_test)

    add_executable(symcpp_limits_runner tests/golden/limits_runner.cpp)
    target_link_libraries(symcpp_limits_runner PRIVATE symcpp)
    add_test(NAME limits_golden COMMAND symcpp_limits_runner "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_limits.tsv")
    add_executable(symcpp_limits_api_test tests/series/limits_api_test.cpp)
    target_link_libraries(symcpp_limits_api_test PRIVATE symcpp)
    add_test(NAME limits_api COMMAND symcpp_limits_api_test)

    add_executable(symcpp_integrals_runner tests/golden/integrals_runner.cpp)
    target_link_libraries(symcpp_integrals_runner PRIVATE symcpp)
    add_test(NAME integrals_golden COMMAND symcpp_integrals_runner "${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/golden_integrals.tsv")
    add_executable(symcpp_integrals_api_test tests/integrals/integrals_api_test.cpp)
    target_link_libraries(symcpp_integrals_api_test PRIVATE symcpp)
    add_test(NAME integrals_api COMMAND symcpp_integrals_api_test)

    add_executable(symcpp_robustness_test tests/core/robustness_test.cpp)
    target_link_libraries(symcpp_robustness_test PRIVATE symcpp_c symcpp)
    if(MINGW)
        # The recursion-guard checks intentionally recurse a few hundred frames
        # (evalf/evalf_log frames are large); MinGW's default 2 MiB stack runs
        # out before the 512-level guard can throw, so match the 8 MiB Linux
        # default for this test binary.
        target_link_options(symcpp_robustness_test PRIVATE -Wl,--stack,8388608)
    endif()
    add_test(NAME robustness COMMAND symcpp_robustness_test)

    add_executable(symcpp_cache_api_test tests/core/cache_api_test.cpp)
    target_link_libraries(symcpp_cache_api_test PRIVATE symcpp)
    add_test(NAME cache_api COMMAND symcpp_cache_api_test)
    set_tests_properties(cache_api PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=1000")
    add_test(NAME cache_api_nocache COMMAND symcpp_cache_api_test)
    set_tests_properties(cache_api_nocache PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=no;SYMCPP_CACHE_SIZE=1000")
    add_test(NAME cache_api_size_zero COMMAND symcpp_cache_api_test)
    set_tests_properties(cache_api_size_zero PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=0")
    add_test(NAME cache_api_small COMMAND symcpp_cache_api_test)
    set_tests_properties(cache_api_small PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=3")
    add_test(NAME cache_api_debug COMMAND symcpp_cache_api_test)
    set_tests_properties(cache_api_debug PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=debug;SYMCPP_CACHE_SIZE=1000")
    add_test(NAME cache_api_bad_size COMMAND symcpp_cache_api_test)
    set_tests_properties(cache_api_bad_size PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=garbage"
        WILL_FAIL TRUE)
    add_test(NAME cache_api_bad_use COMMAND symcpp_cache_api_test)
    set_tests_properties(cache_api_bad_use PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=bogus;SYMCPP_CACHE_SIZE=1000"
        WILL_FAIL TRUE)

    add_executable(symcpp_cache_boundary_test tests/core/cache_boundary_test.cpp)
    target_link_libraries(symcpp_cache_boundary_test PRIVATE symcpp)
    add_test(NAME cache_boundary COMMAND symcpp_cache_boundary_test)
    set_tests_properties(cache_boundary PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=1000")
    add_test(NAME cache_boundary_size_one COMMAND symcpp_cache_boundary_test)
    set_tests_properties(cache_boundary_size_one PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=1")
    add_test(NAME cache_boundary_unbounded COMMAND symcpp_cache_boundary_test)
    set_tests_properties(cache_boundary_unbounded PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=None")
    add_test(NAME cache_boundary_env_case COMMAND symcpp_cache_boundary_test)
    set_tests_properties(cache_boundary_env_case PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=YES;SYMCPP_CACHE_SIZE=+2")
    add_test(NAME cache_boundary_bad_negative COMMAND symcpp_cache_boundary_test)
    set_tests_properties(cache_boundary_bad_negative PROPERTIES
        ENVIRONMENT "SYMCPP_USE_CACHE=yes;SYMCPP_CACHE_SIZE=-1"
        WILL_FAIL TRUE)
endif()