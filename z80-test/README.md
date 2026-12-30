# z80-test

```bash
git submodule update --init --recursive --depth 1 z80-test/vendor
cmake -G Ninja -S llvm -B build -C clang/cmake/caches/Z80.cmake \
  -DLLVM_ENABLE_ASSERTIONS=ON \
  -DLLVM_EXTERNAL_PROJECTS=z80-test \
  -DLLVM_EXTERNAL_Z80_TEST_SOURCE_DIR=$PWD/z80-test
ninja -C build check-z80
```

End-to-end tests for LLVM-Z80 and the runner they use.

## Running

`check-z80` builds the required tools and runs these suites:

| Suite | Contents |
|-------|----------|
| LLVM, Clang, lld | Z80 and SM83 tests in `llvm/test`, `clang/test` and `lld/test` |
| z80-tools | `tools/test/`, tests for z80-run |
| z80-e2e | `e2e/`, once per configuration |
| z80-torture | `vendor/gcc-torture`, once per configuration |

SDCC is optional. The SDCC-format configurations need SDCC's library, assembler
and linker (`sdasz80` and `sdldz80`, or `sdasgb` and `sdldgb` for the SM83). The
`sdcc-abi` tests also need `sdcc`. Tests with missing tools are reported as
unsupported.

To run a single configuration or a few tests:

```bash
build/bin/llvm-lit build/tools/z80-test/e2e/z80-Os-elf
build/bin/llvm-lit build/tools/z80-test/torture/sm83-O2 --filter execute/pr
LIT_FILTER=z80-torture ninja -C build check-z80
```

## z80-run

z80-run runs a linked program on the z88dk-ticks CPU core and checks the result.
Differences from z88dk-ticks:

* Loads ELF and Intel HEX files.
* Stops at `HALT`, endless loops and faults.
* No interrupts, memory banking, I/O devices or debugger.
* 3 to 5 times as fast.

```bash
z80-run [options] <ELF or Intel HEX file>
```

| Option | Meaning |
|--------|---------|
| `--cpu=z80\|sm83` | CPU to emulate. Defaults to the CPU in the ELF header |
| `--result=de\|bc\|hl\|<variable>` | Location of the result. Defaults to `de` on the Z80 and `bc` on the SM83 |
| `--expect-result=<value>\|any` | Expected result. Defaults to 0 |
| `--max-cycles=<n>` | Limit in T-states, with an optional `k`, `M`, `G` or `T` suffix. Defaults to `10G` |
| `--report=<file>\|-` | Write the outcome as JSON |
| `--console` | Print the bytes written to port 0xE9 on the Z80, or sent through the serial port (0xFF01, 0xFF02) on the SM83 |
| `-v` | Describe the outcome even when the program passes |

A run ends at:

* `HALT`. z80-run then checks the result.
* A taken jump to the same address.
* The cycle limit.
* An `ED FE` trap, or an opcode that locks up the SM83.

The CPU core is built with profile-guided optimization, trained on the programs
in `tools/z80-run/pgo/corpus.txt`. Profiling needs GCC 11 or later, or Clang
with a matching `llvm-profdata`. `-DZ80_RUN_PGO=OFF` turns the optimization off.
`tools/z80-run/pgo/build-corpus.sh <build directory>` rebuilds the programs from
CoreMark with Clang and SDCC.

## End-to-end tests

The RUN lines compile the program and check the result with z80-run:

```c
// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x00FF %t
// UNSUPPORTED: sm83
```

| Substitution | Meaning |
|--------------|---------|
| `%cc` | `clang` for the configuration's CPU, optimization level, variant and format |
| `%llc` | `llc` for the configuration's CPU and optimization level |
| `%run` | `z80-run` for the configuration's CPU |
| `%{sdcc}` | `sdcc` for the configuration's CPU |

`UNSUPPORTED:` and `REQUIRES:` accept the CPU (`z80`, `sm83`), the optimization
level (`O0` to `Oz`), the variant, the format (`elf`, `sdcc`) and
`sdcc-compiler`.

| Directory | Contents |
|-----------|----------|
| `e2e/c/` | C programs |
| `e2e/ir/` | LLVM IR programs |
| `e2e/sdcc-abi/` | programs compiled partly by SDCC and partly by Clang |

An `sdcc-abi` test keeps both parts in the same file and uses `split-file`:

```c
// RUN: rm -rf %t && split-file %s %t
// RUN: %{sdcc} -c %t/sdcc.c -o %t/sdcc.rel
// RUN: %cc %t/clang.c %t/sdcc.rel -o %t/prog
// RUN: %run --expect-result=0x000F %t/prog

//--- clang.c
...
//--- sdcc.c
...
```

## GCC torture tests

Tests in `vendor/gcc-torture/compile` only need to compile. Tests in
`vendor/gcc-torture/execute` are linked with `torture/crt0/<cpu>.asm`, and
`main` should return 0. `abort()` ends the run with the result `0xDEAD`.

`torture/manifest.txt` lists the exceptions. `skip=<reason>` marks a test that
Z80 targets cannot pass, and `clang=<note>` marks a Clang bug.

| Result | Meaning |
|--------|---------|
| Passed | the test compiled, and an execute test returned 0 |
| Failed | an execute test returned another value or hit a fault |
| Timed Out | the program did not halt |
| Crashed | the compiler crashed or the machine verifier reported an error |
| Rejected | Clang rejected the source |
| Link Failed | the link failed |
| Not Optimized | a call to `link_error` was not optimized away |
| Too Large | the program does not fit in 64 KB |
| Expectedly Failed | a test with `dg-error` was rejected |
| Unexpectedly Passed | a test with `dg-error` compiled |
| Clang Bug | the manifest marks the failure as a Clang bug. Not counted as a failure |
| Unsupported | the manifest or a `dg-` directive skips the test |

`run-skipped` runs only the skipped tests and reports passing tests as
`Needlessly Skipped`:

```bash
build/bin/llvm-lit --param run-skipped build/tools/z80-test/torture/z80-Os
```

## Configurations

A configuration combines a CPU, an optimization level and a variant. End-to-end
tests also have an output format.

| Variant | Flags |
|---------|-------|
| `base` | none |
| `omit-fp` | `-fomit-frame-pointer` (Z80 only) |
| `no-static-frames` | `-mllvm -z80-static-frames=false` (`-O1` and above) |

These CMake cache variables select the configurations of `check-z80`:

| Variable | Default |
|----------|---------|
| `Z80_E2E_CPUS` | `z80;sm83` |
| `Z80_E2E_OPT_LEVELS` | `O0;O1;O2;O3;Os;Oz` |
| `Z80_E2E_VARIANTS` | `base;omit-fp` |
| `Z80_E2E_FORMATS` | `elf;sdcc` |
| `Z80_TORTURE_CPUS` | `z80;sm83` |
| `Z80_TORTURE_OPT_LEVELS` | `O2;Os` |

`check-z80-all` runs every optimization level and variant. End-to-end tests also
run with both variants combined.

## Licenses

| Component | License |
|-----------|---------|
| z80-run and the tests in this directory | Apache License 2.0 with LLVM Exceptions |
| z88dk | Clarified Artistic License |
| gcc-torture | GNU General Public License version 3 |
| CoreMark | Apache License 2.0 with EEMBC's acceptable use agreement |

A z80-run binary contains the CPU core of z88dk. The CoreMark port and the
corpus programs in `tools/z80-run/pgo` are derived from CoreMark and use the
CoreMark license.
