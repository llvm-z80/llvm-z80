// The linker gets the values of -Wl and -Xlinker in order, without the option
// names.

// RUN: %clang -### --target=z80 %s -o %t -Wl,--gc-sections,-Map=%t.map \
// RUN:   -Xlinker --print-gc-sections 2>&1 | FileCheck %s --check-prefix=ELF
// ELF: "{{[^"]*}}ld.lld"
// ELF-SAME: "--gc-sections" "-Map={{[^"]*}}.map" "--print-gc-sections"

// RUN: env -u SDCC_LIB SDCC_HOME=%S/Inputs/z80_sdcc_tree \
// RUN:   %clang -### --target=z80-unknown-none-sdcc %s -o %t -Wl,-b,_CODE=0x100 \
// RUN:   -Xlinker -m -ccc-install-dir %S/Inputs/z80_sdcc_tree/bin 2>&1 \
// RUN:   | FileCheck %s --check-prefix=SDCC
// SDCC: "{{[^"]*}}sdldz80"
// SDCC-SAME: "-b" "_CODE=0x100" "-m"

// Every triple of a CPU links the same builtins library.
// RUN: rm -rf %t.res && mkdir -p %t.res/lib/z80
// RUN: touch %t.res/lib/z80/libclang_rt.builtins.a
// RUN: %clang -### --target=z80 %s -resource-dir %t.res 2>&1 \
// RUN:   | FileCheck %s --check-prefix=BUILTINS
// RUN: %clang -### --target=z80-unknown-none-elf %s -resource-dir %t.res 2>&1 \
// RUN:   | FileCheck %s --check-prefix=BUILTINS
// BUILTINS: "{{[^"]*}}.res{{/|\\\\}}lib{{/|\\\\}}z80{{/|\\\\}}libclang_rt.builtins.a"

// RUN: %clang -### --target=z80 %s -resource-dir %t.res -nodefaultlibs 2>&1 \
// RUN:   | FileCheck %s --check-prefix=NOBUILTINS
// NOBUILTINS-NOT: libclang_rt.builtins
