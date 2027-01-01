// -Os and -Oz link the runtime library built for size.

// REQUIRES: Os || Oz
// RUN: %if elf %{ %cc -print-libgcc-file-name | FileCheck %s %}
// RUN: %if elf && z80 %{ %cc --target=z80-unknown-none-elf \
// RUN:   -print-libgcc-file-name | FileCheck %s %}
// RUN: %if elf && sm83 %{ %cc --target=sm83-unknown-none-elf \
// RUN:   -print-libgcc-file-name | FileCheck %s %}
// RUN: %if sdcc && z80 %{ %cc -print-file-name=z80_sdcc_rt.lib \
// RUN:   | FileCheck %s %}
// RUN: %if sdcc && sm83 %{ %cc -print-file-name=sm83_sdcc_rt.lib \
// RUN:   | FileCheck %s %}
// CHECK: {{[/\\]}}size{{[/\\]}}{{libclang_rt.builtins.a|(z80|sm83)_sdcc_rt.lib}}
