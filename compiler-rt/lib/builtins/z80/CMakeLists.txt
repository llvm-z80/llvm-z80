# Build the startup code, the linker script and the SDCC runtime library.

set(src_dir ${CMAKE_CURRENT_SOURCE_DIR}/${arch})
if(LLVM_TREE_AVAILABLE)
  set(out_dir ${LLVM_LIBRARY_OUTPUT_INTDIR}/${arch})
else()
  set(out_dir ${COMPILER_RT_OUTPUT_DIR}/lib/${arch})
endif()

# CMake appends to an archive of assembly files and keeps deleted functions.
# So use the C archive rule, which creates a new archive on each build.
set_target_properties(clang_rt.builtins-${arch} PROPERTIES LINKER_LANGUAGE C)

configure_file(${src_dir}/${arch}.ld ${out_dir}/${arch}.ld COPYONLY)

add_custom_command(
  OUTPUT ${out_dir}/${arch}_crt0.o
  COMMAND ${CMAKE_ASM_COMPILER} --target=${arch} -c ${src_dir}/crt0.S
          -o ${out_dir}/${arch}_crt0.o
  DEPENDS ${src_dir}/crt0.S ${CMAKE_ASM_COMPILER}
  COMMENT "Assembling ${arch} crt0.S")
set(outputs ${out_dir}/${arch}_crt0.o)

if(arch STREQUAL "sm83")
  find_program(SDAS sdasgb)
else()
  find_program(SDAS sdasz80)
endif()
find_program(SDAR sdar)

if(SDAS AND SDAR)
  # Skip the functions that SDCC's library also defines.
  set(sdcc_functions
    ceilf floorf memchr memcmp memcpy memmove memset modff strcat strchr strcmp
    strcpy strlen strncmp strncpy strnlen)

  file(GLOB incs ${src_dir}/*.inc)
  set(rels)
  foreach(source ${${arch}_SOURCES})
    get_filename_component(name ${source} NAME_WE)
    if(name IN_LIST sdcc_functions)
      continue()
    endif()
    # Use -P because sdas cannot read line markers.
    add_custom_command(
      OUTPUT ${name}.rel
      COMMAND ${CMAKE_ASM_COMPILER} --target=${arch}-unknown-none-sdcc -E -P
              ${src_dir}/${name}.S -o ${name}.asm
      COMMAND ${SDAS} -g -o ${name}.rel ${name}.asm
      DEPENDS ${src_dir}/${name}.S ${incs} ${CMAKE_ASM_COMPILER}
      COMMENT "Assembling ${arch} ${name}.S (SDCC)")
    list(APPEND rels ${name}.rel)
  endforeach()

  add_custom_command(
    OUTPUT ${out_dir}/${arch}_sdcc_rt.lib
    COMMAND ${CMAKE_COMMAND} -E rm -f ${out_dir}/${arch}_sdcc_rt.lib
    COMMAND ${SDAR} rs ${out_dir}/${arch}_sdcc_rt.lib ${rels}
    DEPENDS ${rels}
    COMMENT "Creating ${arch}_sdcc_rt.lib")
  list(APPEND outputs ${out_dir}/${arch}_sdcc_rt.lib)
endif()

add_custom_target(builtins-support-${arch} DEPENDS ${outputs})
add_dependencies(builtins builtins-support-${arch})
install(FILES ${out_dir}/${arch}.ld ${outputs}
        DESTINATION lib/${arch}
        COMPONENT builtins)
