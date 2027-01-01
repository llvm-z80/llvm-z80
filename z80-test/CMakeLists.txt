if(NOT LLVM_MAIN_SRC_DIR)
  message(FATAL_ERROR "z80-test is built as an LLVM external project; "
                      "see z80-test/README.md")
endif()

add_subdirectory(tools/z80-run)

set(Z80_TEST_TARGETS_TO_BUILD
  ${LLVM_TARGETS_TO_BUILD} ${LLVM_EXPERIMENTAL_TARGETS_TO_BUILD})

set(Z80_TOOLS_TEST_DIR ${CMAKE_CURRENT_SOURCE_DIR}/tools/test)
set(Z80_TOOLS_OBJ_ROOT ${CMAKE_CURRENT_BINARY_DIR}/tools/test)
configure_lit_site_cfg(
  ${Z80_TOOLS_TEST_DIR}/lit.site.cfg.py.in
  ${Z80_TOOLS_OBJ_ROOT}/lit.site.cfg.py
  MAIN_CONFIG
  ${Z80_TOOLS_TEST_DIR}/lit.cfg.py
  PATHS
  "LLVM_TOOLS_DIR"
  "Z80_TOOLS_OBJ_ROOT"
  "Z80_TOOLS_TEST_DIR"
  )

set(Z80_CPUS z80 sm83)
set(Z80_OPT_LEVELS O0 O1 O2 O3 Os Oz)
set(Z80_VARIANTS base omit-fp no-static-frames omit-fp+no-static-frames)
set(Z80_FORMATS elf sdcc)

function(z80_variant_applies cpu opt variant out)
  set(${out} TRUE PARENT_SCOPE)
  if((variant MATCHES "omit-fp" AND NOT cpu STREQUAL "z80")
     OR (variant MATCHES "no-static-frames" AND opt STREQUAL "O0"))
    set(${out} FALSE PARENT_SCOPE)
  endif()
endfunction()

function(z80_variant_flags variant clang_out llc_out)
  set(clang "")
  set(llc "")
  if(variant MATCHES "omit-fp")
    list(APPEND clang -fomit-frame-pointer)
  endif()
  if(variant MATCHES "no-static-frames")
    list(APPEND clang -mllvm -z80-static-frames=false)
    list(APPEND llc -z80-static-frames=false)
  endif()
  string(JOIN " " clang ${clang})
  string(JOIN " " llc ${llc})
  set(${clang_out} "${clang}" PARENT_SCOPE)
  set(${llc_out} "${llc}" PARENT_SCOPE)
endfunction()

# Configure the end-to-end suites and store the suite directories in out.
set(Z80_E2E_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/e2e)
function(z80_e2e_suites out cpus opts variants formats)
  set(suites "")
  foreach(Z80_E2E_CPU ${cpus})
    foreach(Z80_E2E_OPT ${opts})
      foreach(variant ${variants})
        z80_variant_applies(${Z80_E2E_CPU} ${Z80_E2E_OPT} ${variant} applies)
        if(NOT applies)
          continue()
        endif()
        z80_variant_flags(${variant} Z80_E2E_CLANG_FLAGS Z80_E2E_LLC_FLAGS)
        string(REPLACE "base" "" Z80_E2E_VARIANT ${variant})
        foreach(Z80_E2E_FORMAT ${formats})
          string(JOIN "-" name ${Z80_E2E_CPU} ${Z80_E2E_OPT}
            ${Z80_E2E_VARIANT} ${Z80_E2E_FORMAT})
          set(Z80_E2E_OBJ_ROOT ${CMAKE_CURRENT_BINARY_DIR}/e2e/${name})
          configure_lit_site_cfg(
            ${Z80_E2E_SOURCE_DIR}/lit.site.cfg.py.in
            ${Z80_E2E_OBJ_ROOT}/lit.site.cfg.py
            MAIN_CONFIG
            ${Z80_E2E_SOURCE_DIR}/lit.cfg.py
            PATHS
            "LLVM_TOOLS_DIR"
            "Z80_E2E_OBJ_ROOT"
            "Z80_E2E_SOURCE_DIR"
            )
          list(APPEND suites ${Z80_E2E_OBJ_ROOT})
        endforeach()
      endforeach()
    endforeach()
  endforeach()
  set(${out} ${suites} PARENT_SCOPE)
endfunction()

# Configure the torture suites and store the suite directories in out.
set(Z80_TORTURE_CONFIG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/torture)
set(Z80_TORTURE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/vendor/gcc-torture)
function(z80_torture_suites out cpus opts variants)
  set(suites "")
  foreach(Z80_TORTURE_CPU ${cpus})
    foreach(Z80_TORTURE_OPT ${opts})
      foreach(variant ${variants})
        z80_variant_applies(
          ${Z80_TORTURE_CPU} ${Z80_TORTURE_OPT} ${variant} applies)
        if(NOT applies)
          continue()
        endif()
        z80_variant_flags(${variant} Z80_TORTURE_CLANG_FLAGS unused)
        string(REPLACE "base" "" Z80_TORTURE_VARIANT ${variant})
        string(JOIN "-" name
          ${Z80_TORTURE_CPU} ${Z80_TORTURE_OPT} ${Z80_TORTURE_VARIANT})
        set(Z80_TORTURE_OBJ_ROOT ${CMAKE_CURRENT_BINARY_DIR}/torture/${name})
        configure_lit_site_cfg(
          ${Z80_TORTURE_CONFIG_DIR}/lit.site.cfg.py.in
          ${Z80_TORTURE_OBJ_ROOT}/lit.site.cfg.py
          MAIN_CONFIG
          ${Z80_TORTURE_CONFIG_DIR}/lit.cfg.py
          PATHS
          "LLVM_TOOLS_DIR"
          "Z80_TORTURE_OBJ_ROOT"
          "Z80_TORTURE_SOURCE_DIR"
          "Z80_TORTURE_CONFIG_DIR"
          )
        list(APPEND suites ${Z80_TORTURE_OBJ_ROOT})
      endforeach()
    endforeach()
  endforeach()
  set(${out} ${suites} PARENT_SCOPE)
endfunction()

# The configurations of check-z80.
set(Z80_E2E_CPUS ${Z80_CPUS} CACHE STRING
  "CPUs the end-to-end tests run on")
set(Z80_E2E_OPT_LEVELS ${Z80_OPT_LEVELS} CACHE STRING
  "Optimization levels the end-to-end tests are compiled at")
set(Z80_E2E_VARIANTS base omit-fp CACHE STRING
  "Code generation variants of the end-to-end tests")
set(Z80_E2E_FORMATS ${Z80_FORMATS} CACHE STRING
  "Output formats the end-to-end tests are linked in")
set(Z80_TORTURE_CPUS ${Z80_CPUS} CACHE STRING
  "CPUs the GCC torture tests run on")
set(Z80_TORTURE_OPT_LEVELS O2 Os CACHE STRING
  "Optimization levels the GCC torture tests are compiled at")

foreach(option E2E_CPUS E2E_OPT_LEVELS E2E_VARIANTS E2E_FORMATS
        TORTURE_CPUS TORTURE_OPT_LEVELS)
  string(REGEX REPLACE "^(E2E|TORTURE)_" "Z80_" known ${option})
  foreach(value ${Z80_${option}})
    if(NOT value IN_LIST ${known})
      message(FATAL_ERROR "unknown value '${value}' in Z80_${option}; "
                          "expected ${${known}}")
    endif()
  endforeach()
endforeach()

z80_e2e_suites(z80_e2e_dirs "${Z80_E2E_CPUS}" "${Z80_E2E_OPT_LEVELS}"
  "${Z80_E2E_VARIANTS}" "${Z80_E2E_FORMATS}")
z80_torture_suites(z80_torture_dirs "${Z80_TORTURE_CPUS}"
  "${Z80_TORTURE_OPT_LEVELS}" base)

# The configurations of check-z80-all.
z80_e2e_suites(z80_all_e2e_dirs "${Z80_CPUS}" "${Z80_OPT_LEVELS}"
  "${Z80_VARIANTS}" "${Z80_FORMATS}")
z80_torture_suites(z80_all_torture_dirs "${Z80_CPUS}" "${Z80_OPT_LEVELS}"
  "base;omit-fp;no-static-frames")

set(z80_lit_paths
  ${LLVM_MAIN_SRC_DIR}/test/CodeGen/Z80
  ${LLVM_MAIN_SRC_DIR}/test/DebugInfo/Z80
  ${LLVM_MAIN_SRC_DIR}/test/MC/Z80
  ${LLVM_MAIN_SRC_DIR}/test/Transforms/LoopStrengthReduce/Z80
  ${LLVM_MAIN_SRC_DIR}/test/Transforms/SLPVectorizer/Z80
  ${LLVM_MAIN_SRC_DIR}/test/tools/llvm-mca/Z80
  ${LLVM_MAIN_SRC_DIR}/test/tools/llvm-objdump/ELF/Z80)
# The tools are listed by hand, since the *-test-depends targets also build
# every unit test.
set(z80_test_depends
  FileCheck count not split-file yaml2obj llvm-config llc opt llvm-mc
  llvm-mca llvm-objdump llvm-objcopy llvm-readobj llvm-readelf llvm-ar
  llvm-dwarfdump llvm-symbolizer llvm-nm)
if(TARGET z80-run)
  list(APPEND z80_test_depends z80-run)
endif()
if(LLVM_BUILTIN_TARGETS)
  list(APPEND z80_test_depends builtins)
endif()
set(clang_test_dir ${LLVM_MAIN_SRC_DIR}/../clang/test)
set(lld_test_dir ${LLVM_MAIN_SRC_DIR}/../lld/test)
if("clang" IN_LIST LLVM_ENABLE_PROJECTS)
  file(GLOB clang_z80_tests CONFIGURE_DEPENDS
    ${clang_test_dir}/*/*z80* ${clang_test_dir}/*/*sm83*)
  # Upstream tests that also cover Z80 are listed by hand.
  list(APPEND clang_z80_tests
    ${clang_test_dir}/Driver/mdouble.c
    ${clang_test_dir}/Driver/print-multi-selection-flags.c)
  list(REMOVE_DUPLICATES clang_z80_tests)
  list(APPEND z80_lit_paths ${clang_z80_tests})
  list(APPEND z80_test_depends clang)
endif()
if("lld" IN_LIST LLVM_ENABLE_PROJECTS)
  file(GLOB lld_z80_tests CONFIGURE_DEPENDS
    ${lld_test_dir}/ELF/*z80* ${lld_test_dir}/ELF/*sm83*)
  list(REMOVE_DUPLICATES lld_z80_tests)
  list(APPEND z80_lit_paths ${lld_z80_tests})
  list(APPEND z80_test_depends lld)
endif()
file(GLOB llvm_tool_z80_tests CONFIGURE_DEPENDS
  ${LLVM_MAIN_SRC_DIR}/test/tools/*/*z80*
  ${LLVM_MAIN_SRC_DIR}/test/tools/*/*sm83*)
list(APPEND z80_lit_paths ${llvm_tool_z80_tests})
# file(GLOB) is case-insensitive on macOS, so *z80* also matches the Z80
# directories listed above.
list(REMOVE_DUPLICATES z80_lit_paths)

add_lit_testsuite(check-z80 "Running the Z80 tests"
  ${z80_lit_paths}
  ${Z80_TOOLS_OBJ_ROOT}
  ${z80_e2e_dirs}
  ${z80_torture_dirs}
  EXCLUDE_FROM_CHECK_ALL
  DEPENDS ${z80_test_depends}
  )
add_lit_testsuite(check-z80-all "Running every configuration of the Z80 tests"
  ${z80_lit_paths}
  ${Z80_TOOLS_OBJ_ROOT}
  ${z80_all_e2e_dirs}
  ${z80_all_torture_dirs}
  EXCLUDE_FROM_CHECK_ALL
  DEPENDS ${z80_test_depends}
  )
