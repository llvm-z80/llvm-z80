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

// The linker options reach ld.lld, and the libraries come before the builtins.
// RUN: rm -rf %t.tree && mkdir -p %t.tree/bin %t.tree/lib/z80
// RUN: touch %t.tree/lib/z80/z80.ld %t.tree/lib/z80/z80_crt0.o
// RUN: %clang -### --target=z80 %s -resource-dir %t.res \
// RUN:   -ccc-install-dir %t.tree/bin -T my.ld -Ldir -lfoo -Wl,--gc-sections \
// RUN:   -lbar 2>&1 | FileCheck %s --check-prefix=FORWARD
// FORWARD-NOT: argument unused
// FORWARD: "{{[^"]*}}ld.lld"
// FORWARD-SAME: "--default-script" "{{[^"]*}}z80.ld"
// FORWARD-SAME: "{{[^"]*}}z80_crt0.o"
// FORWARD-SAME: "-T" "my.ld" "-Ldir"
// FORWARD-SAME: "-L{{[^"]*}}.res{{/|\\\\}}lib{{/|\\\\}}z80"
// FORWARD-SAME: "-lfoo" "--gc-sections" "-lbar" "{{[^"]*}}libclang_rt.builtins.a"
// FORWARD-NOT: "--gc-sections"

// -r links neither the default script, crt0 nor the builtins library.
// RUN: %clang -### --target=z80 %s -resource-dir %t.res \
// RUN:   -ccc-install-dir %t.tree/bin -r 2>&1 \
// RUN:   | FileCheck %s --check-prefix=RELOCATABLE \
// RUN:     --implicit-check-not=--default-script --implicit-check-not=crt0 \
// RUN:     --implicit-check-not=libclang_rt.builtins
// RELOCATABLE: "{{[^"]*}}ld.lld"
// RELOCATABLE-SAME: "-r"
