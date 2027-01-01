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

# MinSizeRel passes -Os to the builtins build, which is not what we want here.
target_compile_options(clang_rt.builtins-${arch} PRIVATE -O2)

# Build the library that clang links at -Os and -Oz.
set(size_lib clang_rt.builtins-size-${arch})
list(TRANSFORM ${arch}_SOURCES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/../
     OUTPUT_VARIABLE sources)
get_compiler_rt_output_dir(${arch} builtins_out_dir)
get_compiler_rt_install_dir(${arch} builtins_install_dir)
add_library(${size_lib} STATIC ${sources})
target_compile_options(${size_lib} PRIVATE
                       ${TARGET_${arch}_CFLAGS} -fno-lto
                       ${BUILTIN_CFLAGS_${arch}} -Os)
target_compile_definitions(${size_lib} PRIVATE ${BUILTIN_DEFS})
set_target_properties(${size_lib} PROPERTIES
                      OUTPUT_NAME clang_rt.builtins
                      ARCHIVE_OUTPUT_DIRECTORY ${builtins_out_dir}/size
                      LINKER_LANGUAGE C)
add_dependencies(builtins ${size_lib})
install(TARGETS ${size_lib}
        ARCHIVE DESTINATION ${builtins_install_dir}/size
        COMPONENT builtins)

configure_file(${src_dir}/${arch}.ld ${out_dir}/${arch}.ld COPYONLY)
configure_file(multilib.yaml ${out_dir}/multilib.yaml COPYONLY)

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
  foreach(opt O2 Os)
    if(opt STREQUAL "Os")
      set(subdir /size)
    else()
      set(subdir)
    endif()
    set(rel_dir ${CMAKE_CURRENT_BINARY_DIR}${subdir})
    set(lib ${out_dir}${subdir}/${arch}_sdcc_rt.lib)
    file(MAKE_DIRECTORY ${rel_dir} ${out_dir}${subdir})

    set(rels)
    foreach(source ${${arch}_SOURCES})
      get_filename_component(name ${source} NAME_WE)
      if(name IN_LIST sdcc_functions)
        continue()
      endif()
      # Use -P because sdas cannot read line markers.
      add_custom_command(
        OUTPUT ${rel_dir}/${name}.rel
        COMMAND ${CMAKE_ASM_COMPILER} --target=${arch}-unknown-none-sdcc -${opt}
                -E -P ${src_dir}/${name}.S -o ${rel_dir}/${name}.asm
        COMMAND ${SDAS} -g -o ${rel_dir}/${name}.rel ${rel_dir}/${name}.asm
        DEPENDS ${src_dir}/${name}.S ${incs} ${CMAKE_ASM_COMPILER}
        COMMENT "Assembling ${arch} ${name}.S (SDCC, -${opt})")
      list(APPEND rels ${rel_dir}/${name}.rel)
    endforeach()

    add_custom_command(
      OUTPUT ${lib}
      COMMAND ${CMAKE_COMMAND} -E rm -f ${lib}
      COMMAND ${SDAR} rs ${lib} ${rels}
      DEPENDS ${rels}
      COMMENT "Creating ${arch}_sdcc_rt.lib (-${opt})")
    list(APPEND outputs ${lib})
    install(FILES ${lib} DESTINATION lib/${arch}${subdir} COMPONENT builtins)
  endforeach()
endif()

add_custom_target(builtins-support-${arch} DEPENDS ${outputs})
add_dependencies(builtins builtins-support-${arch})
install(FILES ${out_dir}/${arch}.ld ${out_dir}/${arch}_crt0.o
              ${out_dir}/multilib.yaml
        DESTINATION lib/${arch}
        COMPONENT builtins)
