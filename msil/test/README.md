# MSIL execution tests

This directory holds the end-to-end tests of the MSIL backend
(`llvm/docs/MSIL/Design.md`): C or LLVM IR is compiled for an MSIL triple,
assembled with ilasm, verified, force-JIT-compiled, run on .NET, and its
transcript is compared with a checked-in expected file. Since M14, programs
of several files, archives and stock-clang bitcode are also linked by
`msil-ld` (`M2/`, `%{msil_prog}`), since M15 they call native libraries
through the P/Invokes that `msil-ld` binds, and since M20 `msil-ld` links
them from CIL objects (`clang -c`) and writes their image itself, with no
ilasm, which the `obj` pipeline also does for every one-file test of `M1/`.
Since M21 `msil-ld` binds the .NET base class library against reference
assemblies, which `--param msil_references` gives every MSIL link (the
reference legs) and the tests of `M2/05-refs/` give their own links.
Since M22 tests also build library assemblies with `msil-ld -shared`
(`%{msil_shlibs}`) and link programs, other libraries and C# programs
(`%msil_csc`) against them (`M2/04-shared/`). Since M23, the Phase 2 exit,
CIL objects are the default pipeline: with no parameter every test builds
with `clang -c` (or `llc -filetype=obj`) and runs `msil-ld`'s image, and
`clang -S` plus ilasm is the oracle route of `--param msil_pipeline=asm`;
`--param msil_also_run` runs every verified image on further .NET runtimes;
and `Programs/` holds the exit corpus, nine third-party programs of several
files and c-testsuite's libc-free tests, built from a cache that
`msil/utils/corpus/fetch.py` fills outside the repository.
Since M24, the first milestone of Phase 3, `M3/` holds the execution tests
of Phase 3's features, all of them hosted: they include the triple's real
C library headers, and their native oracle is the hosted one (the DLL C
runtime on Windows triples, E7h on the Linux triple); each level of a
composite runs its steps after the build in one Python process
(`msil/utils/msil-steps.py`); the local runner runs the programs on .NET 10
by default; and the standard milestone gate of Phase 3 runs the `-Quick`
legs `net-core`, `p3-full`, `harness` and `wsl-p3`.
Since M25 programs that call compiler-runtime helpers (`_Float16` and
`__bf16` conversions, C `_Complex` multiplication and division,
`__builtin_powi`, and on the Linux triple the C library's `long double`
functions) link the triple's helper archive `clang_rt.builtins`, which
`msil/utils/build/build-builtins.py` builds and clang passes to `msil-ld`
(`M3/03-helpers/`), and E7h links native compiler-rt's builtins
(`--param msil_linux_rtlib`), so that the hosted oracle gets
compiler-rt's results too.
Since M26 tests use variadic functions, `va_list` and the C library's
`printf` and `scanf` families (`M3/05-variadics/`, the `printf` tests of
`M3/10-hosted/`), and VLAs and `alloca` outside loops (`M3/00-frames/`);
`Programs/zlib-full/` builds zlib in full as a hosted program, c-testsuite
runs its second list, `libc.txt`, hosted, and the legs `programs-hosted`,
`programs-hosted-wsl` and `ctest-lto` are new.
Since P-1a, the first step of the portable work (plan 5.18), `Portable/`
holds the execution tests of the portable triple `msil64-unknown-dotnet`,
whose images name no CPU, operating system or native library: freestanding
programs linked with `-nolibc` (P-1b adds programs that link the managed C
library `c.dll` from the portable sysroot, and the link errors that stay
until P-3), which check themselves and run on .NET 10, .NET 10 with
TieredCompilation=0, a .NET Framework 4.8 direct start and WSL .NET 10,
and under the 32-bit hosts, where the image's width guard must refuse
them. They run only under `--param msil_triple=msil64-unknown-dotnet`, in
the `-Portable` legs `portable-smoke` and `portable-smoke-wsl` and in each
P-step's own gate steps; under a host triple every one is UNSUPPORTED.
Since M27 tests use `setjmp` and `longjmp`, which the compiler lowers to
IL exception clauses (`M3/07-sjlj/`, with a `-shared` library that
longjmps into its program, the matrix row `sjlj-xasm`, and the signal
mask of `sigsetjmp` on the Linux triple); `Programs/lua/` builds Lua 5.4.9
as a hosted program and runs Lua's own test suite, and
`Programs/zlib-full/contrib/` runs zlib's `puff` and `blast`, whose
end-of-input errors are `longjmp`s; and a test can give every run of its
program `msil-run.py` options and program arguments through the
placeholders `%{msil_run_opts}` and `%{msil_run_args}` ("What runs").
It is an LLVM external
project (`-DLLVM_EXTERNAL_PROJECTS=msil -DLLVM_EXTERNAL_MSIL_SOURCE_DIR=<repo>/msil`,
set by `msil/utils/build/msil-configure.ps1` and `msil/cmake/caches/MSIL.cmake`),
so it needs no upstream CMake change. Plan section 5.5 has the rules every test
follows.

## What runs

Under the default pipeline `obj` (since M23), `%{msil_c}` and `%{msil_ll}`
build their one source as a program of one file, as `%{msil_prog}` does
(below): `clang -c` (an IR file `llc -filetype=obj`), then `msil-ld`'s
image `prog.exe`, which is verified, force-JIT-compiled and run like every
image here. Under `--param msil_pipeline=asm`, the Phase 1 route that the
`asm-oracle` leg keeps, for every level of `--param msil_opt_levels`
(default `O0,O2`), `%{msil_c}` runs:

```text
prog.c --clang --target=<triple> -S-->  %t.<L>.il  --ilasm -dll-->  %t.<L>.dll
  --> msil-verify.py   ILVerify with ilverify-allowed.txt, PEVerify on Windows,
                       then both again on a neutralized copy (ildasm + ilasm)
  --> msil-jitall.py   JIT-compile every method (if jitall exists); the entry
                       point does not run, but <Module>::.cctor (data segment
                       and C constructors) does, where the program would run
  --> msil-run.py      run from a private directory, under a timeout and a memory
                       cap, and compare the transcript with prog[.<os>].expected
                       (the stem is %{msil_expect}, default %S/<test stem>)
  [--> also run]       msil-jitall.py and msil-run.py again on each runtime of
                       msil_also_run (M23), against the same expected file
  [--> round trip]     ildasm, ilasm and ildasm again (the .NET tools); both
                       listings must match (apart from the MVID, the image
                       base, the numbers in ildasm's I_<rva> data labels and,
                       since M21, an ldc.r4 float32 signaling NaN that ilasm
                       quieted), and the reassembled image runs against the
                       same .expected (msil_roundtrip=1)
  [--> native oracle]  the same source built natively must give the same transcript
  [--> .NET Framework] ilasm -exe and run on .NET Framework 4.8
```

Since M24 (plan 5.17.10) every level of a composite (`%{msil_c}`,
`%{msil_ll}`, `%{msil_prog}`, their per-level forms and
`%{msil_prog_loud_<L>}`) is its build followed by one `%msil_steps`
command, `<build> && %msil_steps --step=verify %msil_verify ...
--step=run %msil_exec ...`: every `--step=NAME` starts a step, whose command
line is the expansion of the atom (`%msil_verify`, `%msil_jitall`,
`%msil_exec`, `%ilasm`, `%msil_equiv`, `FileCheck`, ...) that an explicit
RUN line would run. `msil/utils/msil-steps.py` runs the steps in order in
one Python process: msil-run.py, msil-jitall.py, msil-verify.py,
msil-prog.py and msil-equiv.py as functions of the imported scripts, with
their own output, messages and exit status, and every other step
(FileCheck, a compiler) as a child process under ten times the timeout;
under `msil_runner=wsl` the consecutive WSL steps of a level go through one
`wsl.exe` (`msil-run.py --runner wsl --steps`). Before each step it prints
`msil-steps: <step>: <command line>`, a line that runs by itself, and the
step's own output follows; the first step that fails ends the level with
`msil-steps: <step> failed (exit status <n>)` on stderr and that exit
status. The host's steps (assembly, verification, the round trip, the
native build) come first, then the level's jitall and runs (main,
`msil_also_run` entries, round trip, native oracle), then the equivalence
oracles and the .NET Framework run. Every native-oracle command takes
`--expected-rule '%{msil_expected_rule}'` and every .NET Framework run
`%{msil_netfx_skip}` ("Adding a test"). The atoms stay for explicit RUN
lines, and this suite raises lit's `output_limit` to 24 x 10 KiB unless the
run gives it, so lit's log keeps every step's command line and output.
`harness/steps-equivalence.test` replays each step's line by itself and
requires the same output and exit status.

The native oracle (`--param msil_native_oracle=1` or `required`) builds the
test for the native triple with the same clang and `%{msil_cflags}` (and a C
test's `%{msil_copts}`): on
Windows linked by the MSVC linker with the compiler-rt builtins of the Visual
Studio LLVM (`msil_native_rtlib`, for the `__int128` helpers `__udivti3`,
`__fixdfti`, ... that a native build calls), on Linux by the system linker
with `-lm`, and with `msil_runner=wsl` by the *E7 Linux oracle*: compiled on
Windows for `x86_64-unknown-linux-gnu` (`-fno-pic -c`), linked by `ld.lld`
with `msil/utils/linux-oracle/start.c` against the distribution's
`libm.so.6`, `libc.so.6` and `libgcc_s.so.1` (copied into
`msil_linux_sysroot` by `msil/utils/make-linux-sysroot.py`; `--as-needed`), and
run inside WSL by `msil-run.py --native --runner wsl`. WSL needs no compiler,
headers or root for it. A hosted test (since M24 every test of `M3/`;
"Directories") has the hosted native oracle instead, `msil-prog.py --mode
native --hosted` (`%{msil_oracle_flags}`): for a Windows triple every
native compile adds `-fms-runtime-lib=dll`, so the program runs on the DLL
C runtime (`vcruntime140.dll` and the `ucrtbase.dll` that MSIL programs
bind) and leaves through its exit path; for the Linux triple under WSL it is
the *E7h oracle*: clang `--target=x86_64-unknown-linux-gnu
--sysroot=<msil_glibc_sysroot>` compiles (PIE code, the driver's default),
and `clang -fuse-ld=lld -nostartfiles -nodefaultlibs` links glibc's own
`crt1.o` and `crti.o`, the program, `-lm`, since M25 native compiler-rt's
builtins (`--param msil_linux_rtlib`, "Parameters and features"), `-lc` (the
sysroot's `libc.so` script) and `crtn.o` with `-Wl,-rpath,$ORIGIN`, without
crtbegin or libgcc, so `atexit` handlers and `.fini_array` run as natively
and a program that calls a runtime helper gets compiler-rt's results, as its
MSIL build gets them from the helper archive; it runs under WSL as E7 does.
On a Linux host (the Linux CI job, `msil_glibc_sysroot=/`) the hosted oracle
is the host's own link, with the same archive after the driver's flags. E7
stays the oracle of `M1/`, `M2/` and c-testsuite's libc-free tests, and
keeps `libgcc_s.so.1`.
`llvm/docs/MSIL/GettingStarted.md` section 7 has the details and the host
setup.

jitall runs on the host with the local runner and inside WSL (on the WSL .NET
runtime the programs use: the private one of `msil/utils/msil-wsl-dotnet.sh`,
`$HOME/.dotnet-msil`, in every gate leg) with `msil_runner=wsl`: the module
initializer of a linux-triple program calls libc and libm, which exist only
there. ILVerify, PEVerify, ildasm and ilasm run on the host, except that
`--param msil_wsl_ilasm` makes `%ilasm` the Linux ilasm inside WSL (the
neutralized pass of msil-verify.py still reassembles with the host ilasm).

`%msil_canon` (M16) prints the canonical listing of an assembly: canonical
listing v1 of plan 5.7.10, the text of its metadata and IL without tokens,
heap offsets, RVAs, header forms or anything else that depends on how the
image was laid out, so two images of the same program compare equal whoever
wrote them. From M17 it is `llvm-cil-dump --canonical` (the tree's
`llvm-cil-dump`, `%msil_cil_dump`; feature `msil-cil-dump`), which runs on the
host, also with `msil_runner=wsl`. In M16, and still when there is no
`llvm-cil-dump` (but under `msil_require_verify=1` that is a configuration
error), it is `mdcanon` (`msil/utils/mdtools/mdcanon.cs`, also
`%msil_mdcanon`), which lit builds on configuration and runs on the host's
dotnet; the two print the same bytes. Its options (`--order=decl`,
`--forms=canon`, `--scopes=strip` and the six normalizations of plan 5.12.6,
such as `--params=drop`) remove the differences that a comparison allows.
`harness/canon-listing.test` pins it, `harness/canon-agree.test` compares the
two dumpers, and the oracles of later milestones compare with it.

`%{msil_ll}` is the same for hand-written IR run through `llc` (`O0`..`O3`
only; `.ll` files carry no target triple or datalayout). `llc` does no IPO, so
values passed to `noinline` functions stay opaque even at `-O2`.

Since M18 the `.il` that these steps assemble uses the shortest instruction
forms (short branches where the target is in reach, `ldc.i4.<n>` and
`ldc.i4.s`) and `nomangle cdecl` in every P/Invoke (plan Q26 and 5.10.11),
which the ilasm of each leg (the Framework's, the NuGet Windows one, the Linux
one) must accept; the tests themselves did not change, because they compare
transcripts, not IL.

`%{msil_prog}` (M14) builds a program of several files with
`msil/utils/msil-prog.py` (`%msil_prog_build`) in a fresh `%t.<L>.d` per level,
then checks and runs `prog.exe` as `%{msil_c}` does. Since M20 it compiles CIL
objects (`clang -c`, the pipeline `obj`) under `msil_pipeline=asm` and `obj`,
and bitcode (`clang -flto -c`, the pipeline `lto`) under `msil_pipeline=lto`;
every compile of both the MSIL and the native build gets `%{msil_cflags}
%{msil_copts}` (M23):

```text
%{msil_shlibs}      first (M22), in order: clang -shared, each against the
                      libraries built before it-->            shlib/<NAME>.dll
                      (?NAME: -Wl,--interface-only-->          shlib-iface/<NAME>.dll)
%{msil_srcs}        --clang -c (obj) / -flto -c (lto)-->       obj/<stem>.o
%{msil_stock_srcs}  --clang --target=<native> -flto -c-->      stock/<stem>.o
%{msil_archives}    --compiled as %{msil_srcs}, then
                      llvm-ar rcs-->                           ar/<NAME>/lib<NAME>.a
  --clang -<L> %{msil_ldflags} <objects> -Lar/<NAME> -l<NAME> %{msil_libs}
     %{msil_native_libs} shlib/<NAME>.dll... -o prog.exe (clang runs msil-ld,
     which also reads the driver's default libraries and writes the
     image)-->                                                 prog.exe
     (msil_link_output=il, lto only: -Wl,--lto-emit-asm -o prog.il, then
     ilasm -exe, as every link did in M14-M19)
  --> msil-verify.py, msil-jitall.py, msil-run.py   as for %{msil_c}, each
                        with --dep-dir <workdir>/shlib (msil-verify.py also
                        --also-verify-deps) --dep %{msil_deps} -- before the
                        program; msil-run.py compares with %{msil_expect}
  [--> also run]        msil-jitall.py and msil-run.py of the same prog.exe on
                        each runtime of msil_also_run (M23)
  [--> round trip]      of prog.exe (msil_roundtrip=1)
  [--> equivalence]     lto with msil_equiv=1: O4 (below) on equiv/prog.exe,
                        a -Wl,--no-gc-sections link, against ilasm of
                        equiv/prog.il, the same link's --lto-emit-asm text
  [--> native oracle]   msil-prog.py --mode native: the same sources, archives,
                        %{msil_native_libs} and %{msil_shlibs} built for the
                        native triple (clang -fuse-ld=lld; the E7 recipe in
                        WSL, with -rpath $ORIGIN; hosted, --hosted, in a
                        hosted directory), run with the same --dep
                        files and its own shlib/ directory
  [--> .NET Framework]  the same prog.exe, run by the Framework
```

`prog.exe` is an EXE image, so the one file runs under `dotnet exec` and on the
.NET Framework. Stock sources are compiled by the tree's clang for the native
triple (with `-fno-ms-volatile` on windows-msvc), as stock-clang bitcode (plan
Q12); natively every source is an ordinary one. The MSIL link reads the
driver's default libraries of the triple (M15): on a Windows triple the import
libraries of `LIB` (a VS developer prompt, or `msil-lit.ps1`), on a Linux
triple the E7 sysroot, which `%{msil_ldflags}` names as
`--sysroot=<msil_linux_sysroot>` (it is empty on Windows triples; it was
`-nodefaultlibs` in M14, when the default libraries only had to exist). A
test's own native libraries go in `%{msil_native_libs}`, which both builds
link, and the files a run needs next to the program (a test-built
`native.dll` or `libnative.so`) in `%{msil_deps}`, which `msil-verify.py`,
`msil-jitall.py` and every `msil-run.py` run copy there (`--dep`). On Linux,
locally and in WSL, `msil-run.py` also puts that directory first in
`LD_LIBRARY_PATH`, because a native data import (M20) loads its library with
`dlopen` of the bare name, which never searches the program's directory
(Status.md section 3, "Limits"; natively the E7 recipe's `-rpath $ORIGIN`).

`%{msil_shlibs}` (M22; default empty) names the shared libraries of a test,
`[?]NAME=SRC[,SRC...][;...]`, which `msil-prog.py --shlibs` builds before
anything else, in that order, each linked against the latest build of every
other name, with the program's `--cflags` and `--ldflags` (`%{msil_ref_flags}`
included; no `%{msil_libs}` or `%{msil_native_libs}`); a `SRC` written
`stock:SRC` is a stock source. `?NAME` builds only the interface of `NAME`
(`-Wl,--interface-only`, into `shlib-iface/`), for a cycle: `?b=b.c;a=a.c;b=b.c`
links `b`'s interface, then `a` against it, then the real `b` against `a`. The
program links every real library after its archives. Natively the same
specification gives, on Windows, `-shared -fuse-ld=lld` DLLs with their import
libraries (an interface is the same link with `-Wl,/force:unresolved`, of
which only the import library is kept), every compile with
`-fms-runtime-lib=dll`, so that all DLLs share one C runtime as MSIL
assemblies do; and, for the E7 oracle and the Linux driver, `-fPIC` objects
linked `-shared -Bsymbolic` into `shlib/lib<NAME>.so` (`-soname lib<NAME>.so`;
no interfaces: the dynamic loader resolves cycles), with `-rpath $ORIGIN` on
the program; `-Bsymbolic` gives the CLR's semantics, in which a library's own
references never bind to the program. The build directory always has a
`shlib/` directory, empty without libraries, which every run, jitall and
verification of the composite gets as `--dep-dir`; `msil-verify.py` verifies
each library in it too (`--also-verify-deps`). `%{msil_det}` compares the
libraries as well. `%{msil_shlibs}` with `msil_link_output=il` is a usage
error of `msil-prog.py`, because a library has no `--lto-emit-asm` text, so
the tests that set it (`04-shared/` but `csharp-consumer`, and the three
`08-semantics/p2c-*` rows) say `UNSUPPORTED: msil-link-output=il` and are
UNSUPPORTED under `msil_pipeline=lto` with `msil_link_output=il`.
`%msil_csc SRC --out EXE [--reference DLL]... [--refs net8|net48]
[--unsafe]` (feature `msil-csc`) compiles a C# program with the newest .NET
SDK's csc (`msil/utils/jitall/build-jitall.py --csharp`): `net8` (the default)
against the newest 8.x reference pack, writing `<stem>.runtimeconfig.json`,
`net48` against the .NET Framework 4.8 reference assemblies and their
`Facades`; `$MSIL_REF_NET8` and `$MSIL_REF_NET48` name other packs, and lit
passes both variables to tests when they are set.

`--param msil_pipeline` (feature `msil-pipeline=<p>`) picks how `%{msil_c}`
and `%{msil_ll}` build: `obj` (M20, the default since M23) builds the one
source as `%{msil_prog}` does through CIL objects, a C file with `clang -c`
and an IR file with `llc -filetype=obj` (`%{msil_llc}`), into `msil-ld`'s
image (every leg that does not name another pipeline: `net8`, `more-levels`,
`wsl-net10`, ...); `asm` is the Phase 1 flow above (the `asm-oracle`,
`modern-ilasm` and `wsl-ilasm` legs, and the default before M23); `lto`
builds the one C source as `%{msil_prog}` does through `clang -flto -c` (the
`lto` legs), while `%{msil_ll}` stays on llc text. Under the default, a
missing `msil-ld` or `llvm-ar` takes away the feature `msil-exec` with a
note, so the execution tests are UNSUPPORTED; an explicit `obj` or `lto` and
`msil_require_link=1` make it a configuration error. The feature
`msil-prog-pipeline=<p>` names the pipeline that `%{msil_prog}` actually uses:
`obj` under `asm` and `obj` since M20 (`lto` under every pipeline in
M14-M19), `lto` under `lto`. A check that depends on how `%{msil_prog}` builds
(an object-only or LTO-only diagnostic or warning, `--lto-emit-asm` text, a
`--check-prefix=OBJ` or `LTO` block) is guarded by
`%if msil-prog-pipeline=<p> %{ ... %}` or `REQUIRES: msil-prog-pipeline=<p>`,
never by `msil-pipeline=<p>`, which decides only `%{msil_c}` and `%{msil_ll}`
(whose `ASM` checks stay under `%if msil-pipeline=asm`).
`--param msil_link_output` is `pe` (the default since M20: `msil-ld` writes
the image) or `il` (`lto` only: `msil-ld` writes `--lto-emit-asm` text, which
`ilasm -exe` assembles; under `asm` and `obj` it is a configuration error,
because CIL objects have no text link).

`--param msil_equiv=1` (feature `msil-equiv`, M20) adds the equivalence
oracles of plan 5.12.6, which compare `msil-ld`'s images canonically
(`%msil_canon`) with ilasm's images of the text that the same compiler
writes. Under `obj`, `%{msil_c}` and `%{msil_ll}` also link the objects again
with `-Wl,--no-gc-sections` into `equiv/prog.exe` and build the `-S` (or llc)
text of the same source with the same assembly name into `asm/prog.il`, which
ilasm assembles into `asm/prog.exe`: O3 requires the two images to list alike
(`%msil_equiv --oracle O3`), and O6 requires the PEVerify `/md` messages of
the image that runs to be among those of `asm/prog.exe` (`msil-verify.py
--md-baseline`; skipped with a note where PEVerify is missing). Under `lto`
with `pe`, `%{msil_prog}` runs O4: `equiv/prog.exe`, a `--no-gc-sections` LTO
link, against ilasm's image of `equiv/prog.il`, the same link's
`--lto-emit-asm` text. A test that a `skip` line of `equiv-allowed.txt`
covers (for the composite's triple and level, when the line names them)
builds neither file and prints `<oracle> skipped: <reason>`; the rest of the
test runs as usual. Since M21 a `skip O6` line works the same way for O6:
the composite passes `msil-verify.py --md-baseline` the file and the test's
`--test`, `--triple` and `--level` (`--equiv-skip`), which prints `O6
skipped: <reason>` for a covered test and compares as before for every
other one. `msil_equiv=1` under `asm`, or under `lto` with
`il`, is a configuration error. `--param msil_scale_tests=1` (feature
`msil-scale-tests`, M20) enables the tests at the CLR's per-type limits
(`M2/00-link/spill-limits.test`), which `lit-legs.ps1`'s `net8` leg sets
(its `obj` leg before M23) and, since M24, its `-Quick` leg `scale`, for the
gate of a milestone that changes the trailer, the spill classes or a type's
member limit.

`--param msil_also_run=<entry>[,<entry>...]` (M23, feature `msil-also-run`)
repeats, after the main run of every composite, `msil-jitall.py` and
`msil-run.py` of the same verified image once per entry: `<major>` on
Microsoft.NETCore.App `<major>.x` of the runner, with its own runtimeconfig,
and `<major>+tc0` also with `DOTNET_TieredCompilation=0`; each compares with
the same expected file and writes `<t>.<L>.also-net<major>[-tc0].out`. The
leg's `msil_dotnet_env` applies to these runs too, and the .NET Framework run
stays `msil_run_netfx=1`. An entry of another form, one named twice and, under
`msil_require_exec=1`, a runtime that the runner lacks are configuration
errors (without it the entry is left out with a note). `net8` passes
`10,8+tc0`, `wsl-net10` `8,10+tc0`, `lto`, `programs`, `programs-lto`
and `refs-net8` `10` (`8` in the WSL legs), `ctest`, which runs on .NET 10
since M24, `8`, and the gate legs `p3-full` and `wsl-p3` (its first run)
`10+tc0` (M24), so one verified build serves .NET 8, .NET 10 and the
optimizing JIT.

A test with explicit RUN lines gets the same runs from the substitution
`%{msil_also_run_check}` (M23): it REDEFINEs the placeholder
`%{msil_also_run_image}` to its image (the default,
`msil-also-run-image-not-set`, makes a test that forgets it fail) and appends
`%{msil_also_run_check}` after its main run's FileCheck (the expansion begins
with `&&`). Per `msil_also_run` entry, in the parameter's order, it expands to
one `msil-jitall.py` (where `msil-jitall` holds), one `msil-run.py` into
`<image>.also-net<major>[-tc0].out` and one `FileCheck --match-full-lines %s`
of that transcript, with the runtimeconfig and environment of the
composites' runs, and without `msil_also_run` to nothing;
`harness/also-run.test` pins both forms. The three trap tests of `M1/`
(`01-int/trap-call-before-div.ll`, `01-int/trap-call-before-rem.ll` and
`03-control/trap.ll`, which have no native oracle) use it in place of
their own `DOTNET_TieredCompilation=0` and .NET 10 runs, so they follow each
leg's folded runtimes (`net8` `10,8+tc0`, `wsl-net10` `8,10+tc0`,
`lit-legs.sh`'s `net8` also `10+tc0`).

`%{msil_copts}` (M23, default empty) is a test's extra compile flags, which
`%msil_prog_build` passes inside `--cflags='%{msil_cflags} %{msil_copts}'` to
every compile of both builds of `%{msil_prog}` and `%{msil_det}`, and which
every build of `%{msil_c}` gets after `%{msil_cflags}` on every pipeline (the
`asm` route's `-S` compile and native oracle, and the `asm` reference image
of O3 and O6 under `msil_equiv=1`, included); `%{msil_ll}` takes none,
because llc has no C flags (its native oracle compiles the IR). It may not
contain a single quote. `%{msil_expect}` (M23) is the stem of the expected file of
every composite's runs (main, native, .NET Framework, round trip and
`msil_also_run`), by default `%S/%{s:stem}`, so a test can compare with a
file kept elsewhere (since M24 each c-testsuite test with `%t/<name>`, the
file its format writes before the test runs; M23's tests shared one
`exit0.expected`). `%{msil_cflags}` stays a placeholder inside the
composites, so a directory may redefine it too (c-testsuite uses
`-std=gnu17 -w`, and `config.msil_enable_hosted` gives a hosted directory
the hosted flags).

The program inputs (M27, plan 5.17.2): `%{msil_run_opts}` and
`%{msil_run_args}`, both empty by default, reach every run of a test's
program: the native oracle's run, the main run, the round trip's run, the
.NET Framework run and each `msil_also_run` run of `%{msil_c}`,
`%{msil_ll}`, `%{msil_prog}` and `%{msil_prog_loud_<L>}`, and the runs of
`%{msil_also_run_check}`. `%{msil_run_opts}` holds `msil-run.py` options
(`--dep FILE`, `--dep-dir DIR`, `--stdin FILE`) and stands after `--out
<file>`, before the run's own dependency options and the image; in
`%{msil_prog}` and the loud composites the `--` that ends those options
follows it, while a run without a dependency list (`%{msil_c}`,
`%{msil_ll}`, `%{msil_also_run_check}`) has no `--`, so there a `--dep` in
it must be followed by another option. `%{msil_run_args}` holds the
program's arguments and follows the image; none may start with `--step=`,
where `msil-steps.py` starts a step, and an argument that spells an
`msil-run.py` option (`--runner wsl`) stays the program's, because
`msil-steps.py` reads a run with `msil-run.py`'s own parser. A test sets
them with `REDEFINE:` lines (`Programs/lua/lua-embed.test`: `--dep` of two
scripts and their names; `Programs/zlib-full/contrib/puff.test`: a file of
the corpus cache; `M3/05-variadics/ucrt-noinc.test`: `--stdin` of a file
that its split-file part writes, so the `scanf` members read input), and
`update-expected.py` runs the native program with the same values: it
decides `%if`, expands `%{msil_corpus}`, `%{s:stem}`, `%s`, `%S`, `%p` and
`%t` in them, and logs `FAIL (test file)` for a substitution it cannot
expand. jitall and `msil-verify.py` take neither, and
`harness/run-inputs.test` pins every position.

The exit corpus (M23): `--param msil_corpus_dir=<dir>` names the cache that
`msil/utils/corpus/fetch.py` fills (default `$MSIL_CORPUS_CACHE`, else
`<repo>\..\llvm-msil-scratch\corpus-cache` on Windows and `~/.cache/msil-corpus`
elsewhere; an empty value, or a path with a blank, disables the corpus).
The feature `msil-corpus` holds when `<cache>/msil-corpus.stamp` was written
for the checked-in `msil/utils/corpus/manifest.json` (its SHA-256 over the
raw bytes, which `msil/.gitattributes` keeps LF on every host), and
`msil-corpus-<name>` for every tree the stamp lists with the manifest's
tree hash whose directory `<cache>/<name>-<ref>` exists; `%{msil_corpus}` is
the cache with `/` separators, for `%{msil_srcs}` and `%{msil_archives}`.
Without `msil-corpus` lit notes why and `Programs/` is UNSUPPORTED; with
`--param msil_require_corpus=1` (the corpus legs) that is a configuration
error naming `python msil/utils/corpus/fetch.py --cache <dir>`, and so is an
entry the stamp lacks unless `--param msil_corpus_skip=<name>[,<name>...]`
names it, whose tests are then UNSUPPORTED with a note (a name the manifest
does not have is a configuration error).

`--param msil_references` (M21; feature `msil-ref=<name>`) is `none` (the
default: `msil-ld` binds through its built-in `[mscorlib]` table), `net48`,
`net8`, `net10` or the path of a reference assembly or of a directory of
them (feature `msil-ref=path`). Anything but `none` makes
`%{msil_ref_flags}` `-Wl,--reference=<dir>`, a placeholder inside
`%{msil_ldflags}`, so it reaches the MSIL side of every link (`%{msil_prog}`,
and `%{msil_c}` and `%{msil_ll}` under `obj` and `lto`) and never the native
oracle; a test that needs references of its own `REDEFINE`s
`%{msil_ref_flags}` (empty, or `-Wl,--reference=%{msil_ref_dir_<pack>}`).
lit finds the three packs at configuration time, prints `msil: reference
packs: ...`, and sets the feature `msil-refpack=<name>` and
`%{msil_ref_dir_<name>}` (quoted, so `/<file>` may follow it) for each one
it finds: `net48` is `$MSIL_REF_NET48`, else the .NET Framework 4.8
reference directory (`Reference Assemblies\Microsoft\Framework\.NETFramework\v4.8`
under `%ProgramFiles(x86)%`), else `build/.NETFramework/v4.8` of the NuGet
package `microsoft.netframework.referenceassemblies.net48` at
`MsilNet48RefAssembliesVersion` of `msil/utils/tools/msil-tools.proj`;
`net8` and `net10` are `$MSIL_REF_NET8` and `$MSIL_REF_NET10`, else
`ref/net<N>.0` of the newest `Microsoft.NETCore.App.Ref` `<N>.x` pack of the
dotnet installation. A path that names a .NET pack (a path that is, or is a
directory holding, `System.Runtime.dll`, such as
`<dotnet>/packs/Microsoft.NETCore.App.Ref/<v>/ref/net<N>.0`) is handled as
`net<N>`, `<N>` being the major version of that `System.Runtime`'s Assembly
row (5 or more: the .NET Framework facade's `System.Runtime` and .NET Core
3's are 4.x, and such a path is any other path); lit prints `msil:
references: path (<path>), a .NET <N> pack`. Any other path (the .NET
Framework's reference directory, a directory of your own) keeps PEVerify. A
`System.Runtime.dll` whose version lit cannot read, a directory one of
those variables names without the pack's core library (`mscorlib.dll`,
`System.Runtime.dll`), a pack that `msil_references` names but lit does not
find, a path that does not exist, any value other than `none` under
`msil_pipeline=asm` (no link), `msil_run_netfx=1` with `net8`, `net10` or a
path to a .NET pack (such images do not load on the .NET Framework), and a
programs' runtime older than the pack's .NET (`net10` with
`msil_dotnet_runtime=8`, say) are configuration errors, and so is
`msil_pipeline=lto` with `msil_equiv=1` under `net8`, `net10` or a path to a
.NET pack: O4 would compare the `--lto-emit-asm` text, which is never bound
(plan 5.11.8), with an image whose data-import helper calls `NativeLibrary`.
With references, O3 and O4 also allow the entry `scopes`, and with `net8`,
`net10` or a path to a .NET pack `%msil_verify` passes the pack as
`--runtime-dir` and `--skip-peverify "bound to .NET <n> references"`:
ILVerify checks the image against the assemblies it is bound to, and
PEVerify, which cannot load such an image, is skipped with that line (O6
with it).

Since MC-1 (plan 5.20.11 MT3) a test that binds a .NET member outside
`msil-ld`'s built-in table, a managed call of `M3/13-managed-calls/` (since
R-a also of `M3/14-references/`), links
with `%{msil_refs_netfx}`: `-Wl,--reference=<file>` for `mscorlib.dll` and
`System.dll` of the .NET Framework 4.8 implementation directory
`%WINDIR%/Microsoft.NET/Framework64/v4.0.30319` (the `netfx_dir` that lit
also uses for ilasm), with the feature `msil-refs-netfx` when both files
exist on a Windows host (lit prints `msil: Framework references: ...`), and
the placeholder `msil-refs-netfx-not-found` elsewhere. Such a test says
`REQUIRES: msil-refs-netfx` and `REDEFINE: %{msil_ref_flags} =
%{msil_refs_netfx}`, which replaces the references of `msil_references` on
the MSIL side of every link of the test; unlike `%{msil_ref_dir_net48}` it
needs no targeting pack. Its images reference `mscorlib` and `System`
4.0.0.0 and run on the .NET Framework, on .NET 8 and 10 and under WSL (the
link runs on the Windows host), so `wsl-p3` runs the same tests.

Most gate and CI legs run the default levels `O0,O2`. The `more-levels` leg
runs `M1/` again with `--param msil_opt_levels=O1,O3,Os,Oz` on .NET 8 in every
gate run and in both CI jobs (the gate and the Windows job on
`x86_64-pc-windows-msvc-msil`, the Linux job on
`x86_64-unknown-linux-gnu-msil`), so every `%{msil_c}` test runs at all six
levels and every `%{msil_ll}` test at `O0`..`O3`. The `utc` leg is not part
of this suite: `msil/utils/run-utc-tests.py` runs six tests of
`llvm/test/tools/UpdateTestChecks/update_llc_test_checks` (`msil-basic`,
`x86-basic`, `x86-mir-only`, `x86-asm-mir-mixed`, `x86-constant-pool`,
`asm-show-inst`) without lit, which reports them UNSUPPORTED on Windows
(`llvm/test/tools/UpdateTestChecks/lit.local.cfg` sets the `llc-binary`
feature they require only when a file named exactly `llc` exists). Neither is
the `encoder-parity` leg (M18, Windows only; since M23 one of the `-Full` legs):
`msil/utils/mdtools/cli-corpus-check.py --mode encoder` compiles every C
program of `M1/` that has an `.expected` file at `O0` and `O2` with
`clang -S -emit-llvm` and `llc -show-mc-encoding`, assembles the same text
with the .NET Framework ilasm, and requires the bytes that the encoding
comments give for each method to equal ilasm's (code bytes, the token at each
fixup and `.maxstack`), for at least 2,600 methods (2,819 at M18); its log is
`build/lit-results/encoder-parity.log`. Nor are the `obj-text` and
`obj-text-wsl` legs (M19): `obj-text` (Windows only) runs
`cli-corpus-check.py --mode object` over every C program of `M1/` with an
`.expected` file at `O0` and `O2`, and over `M1/11-programs` for
`x86_64-unknown-linux-gnu-msil`. It compiles each with `clang -c` into a CIL
object twice, from two directories, and with
`-S -mllvm -msil-object-form`, which the .NET Framework ilasm assembles into
an object too, and requires the two compiles to give the same bytes, the
object to list exactly like ilasm's (`llvm-cil-dump --canonical
--params=drop --initlocals=ignore-without-locals --snan=quiet`, the
link-info record included) with the same `--link-info` lines, `mdcanon` and
both ildasms to open it, the netmodule envelope, the consistency rules C1-C5
and C7 between its metadata and its record (and between ilasm's object and
the same record), and the `llvm-nm` letters and `llvm-ar` index of its COFF
symbol view that the record gives. `obj-text-wsl` (`-Wsl`) runs
`--mode gnu-tools` at `O0` and `O2` over `M1/`, and over `M1/11-programs`
for `x86_64-unknown-linux-gnu-msil`: GNU `nm` and `ar` inside WSL must read
those objects as `llvm-nm` does. Their logs are
`build/lit-results/obj-text.log` and `obj-text-wsl.log`.

Every child process (ilasm, ildasm, ILVerify, PEVerify, jitall, dotnet, native
programs) runs under a wall-clock timeout (60 s) and a cap on committed memory
(4096 MiB): a Windows Job Object, or `RLIMIT_DATA` in a new session on POSIX.
The .NET 10 JIT was seen growing past 40 GB on bad IL
(`llvm/docs/MSIL/recon/cil-runtime.md`, e15). Since M24 (plan 5.17.9) every
command that takes the limits gets them from the placeholder
`%{msil_limits}`, `--timeout <msil_timeout> --mem-limit-mb
<msil_mem_limit_mb>`, which stays a placeholder inside `%ilasm`,
`%msil_exec`, `%msil_ld`, `%msil_mdcanon`, `%msil_cil_dump`, `%msil_verify`,
`%msil_roundtrip`, `%msil_jitall`, `%msil_steps`,
`%msil_check_mscorlib_safe` and `%msil_prog_build` (there as
`%{msil_limits} --timeout-factor 10`, the build steps' ten-fold timeout),
so a test of a large program REDEFINEs it once for all of its commands
("Adding a test"). A tool timeout is the one failure that a leg re-runs
("Running the tests").

What makes a test UNSUPPORTED: `M1/` needs the feature `msil-exec` (clang with
the MSIL target, a .NET runtime, and ilasm under `asm` or `msil-ld` and the
tree's `llvm-ar` under the default `obj`); `harness/` needs `msil-ilasm` and
`msil-dotnet`, and `harness/canon-listing.test` and `harness/canon-agree.test`
also `msil-cil-dump` and `msil-mdcanon`. Without
them `check-all` still passes. With `--param msil_require_verify=1` (every
gate) a missing ILVerify, ildasm, jitall, mdcanon, `llvm-cil-dump` (M17),
PEVerify (Windows), ilasm or .NET runtime for the selected runner is a
configuration error instead, also when an empty `--param msil_<tool>=` or
`$MSIL_<TOOL>` switched it off, so a gate cannot pass with every harness test
UNSUPPORTED; so is a failed mdcanon build. `--param msil_require_exec=1`
(every gate leg) does the same for `msil-exec`: `M1/` without clang, the MSIL
target, ilasm or a runtime is a configuration error instead of UNSUPPORTED.
`M2/` also needs the feature
`msil-ld` (the tree's `msil-ld`), its archive tests `msil-ar` (the tree's
`llvm-ar`), and most tests of `M2/05-refs/` the reference packs they link
against (`msil-refpack=net48`, `net8` or `net10`) and `msil-cil-dump`;
`--param msil_require_link=1` (every gate leg) makes a missing
`msil-ld` or `llvm-ar` a configuration error, and so do `msil_pipeline=lto` and
`obj`. `msil_equiv=1` needs `llvm-cil-dump` or `mdcanon` for `%msil_canon` (a
configuration error otherwise), and the tests of `M2/07-equiv/` require the
feature `msil-cil-dump` or `msil-mdcanon`. `M2/04-shared/csharp-consumer.test`
needs the feature `msil-csc` (the newest .NET SDK's csc), and
`--param msil_require_csc=1` makes a missing csc a configuration error.
The compile-only tests of `M2/09-hosted/` need only clang with the MSIL
target, and the feature `msil-glibc-sysroot` (glibc) or `msil-ucrt-headers`
(UCRT) of their C library; the `hosted` leg names the glibc sysroot, so there
a missing one is a configuration error. `Programs/` needs what `M2/` needs and
the feature `msil-corpus`, and each test the trees it builds from
(`msil-corpus-<name>`), so an entry left out of the cache on purpose is
UNSUPPORTED without a change to the tests; `msil_require_corpus=1` (the
corpus legs) makes a missing cache or entry a configuration error unless
`msil_corpus_skip` names it.
`M3/` (M24) needs the features `msil-exec` and `msil-ld`, as `M2/` does (a
configuration error naming what is missing under `msil_require_link=1`, or
without `msil-exec` under `msil_require_exec=1`), and, being hosted, the
feature `msil-hosted`: the triple's C headers, a `msil_glibc_sysroot` with
`usr/include/stdio.h` for the Linux triple, a directory of `INCLUDE` with
the UCRT's `corecrt.h` for a Windows one. On a Linux triple whose native
oracle is E7 it also needs `msil-linux-hosted-oracle` (E7h's files in the
glibc sysroot, and `ld.lld`) under `msil_native_oracle=required`; under a
native oracle that is not required it only loses the native oracle, with a
note. Since M25, on a Linux triple whose native oracle runs (E7h, or a Linux
host's link), it also needs native compiler-rt's builtins (feature
`msil-linux-rtlib`, `--param msil_linux_rtlib`): without them a hosted
directory is a configuration error under `msil_native_oracle=required`,
whatever `msil_require_hosted` says, and otherwise loses only its native
oracle, with a note naming the files lit tried. `--param
msil_require_hosted=1` (every lit leg since M24) makes a missing header set
or hosted oracle a configuration error instead of UNSUPPORTED. The MSIL
triple's helper archive is no feature: lit notes where it is, or that it is
missing, and a test that calls a helper then fails to link with `msil-ld`'s
line (`M3/03-helpers/archive-contents.test` fails too).
`M3/08-atomics/barrier-spin.test` and `M3/09-threads/spill-race.test` also
need `msil-csc`.

## Directories

`M1/` holds the milestone-1 tests (Design.md section 12), one directory per
capability in the order the milestones added them, so the lowest-numbered
failing directory names the earliest broken capability:

| Directory | Since | Covers |
|---|---|---|
| `00-smoke/` | M3 | return values, `argc`, leaf methods |
| `01-int/` | M4 | integer arithmetic of every width, `__int128` (its division inline since M12), compares, select, direct calls |
| `02-fp/` | M5 | `float`/`double` arithmetic, NaN compares, conversions and their rounding (to and from `__int128` since M12, and since M24 through the constrained intrinsics of `#pragma STDC FENV_ACCESS ON`: `strict-i128.c`), min/max |
| `03-control/` | M6 | branches, loops, `switch` (dense, sparse, 64-bit), irreducible control flow, computed `goto`, traps |
| `04-frames/` | M7 | address-taken locals, local arrays, over-aligned frames, recursion with frames |
| `05-memory/` | M7 | loads and stores of every width, unaligned and volatile accesses, `memcpy`/`memset`/`memmove`, fences (since M24 each compiler barrier a call of `__msil_compiler_barrier`, D36 as amended), bit builtins |
| `06-output/` | M8 | `puts`, `putchar` and the C math library through P/Invoke |
| `07-globals/` | M8 | globals, string tables, relocations, constructors, BSS; aliases and undefined weak symbols (M12) |
| `08-fnptr/` | M9 | function pointers, dispatch tables, callbacks, pointers to imports |
| `09-structs/` | M9 | structs by value and returned, bit-fields, unions, nested aggregates |
| `10-calls/` | M9 | K&R calls, many arguments, mutual and deep recursion; shared byval slots, empty `asm` with operands (`black_box`) and a Rust-shaped IR module (M12) |
| `11-programs/` | M10 | the Design.md section 12 program corpus: 20 complete programs (fib, sieve, quicksort, a string table with relocations, a function-pointer VM, ...) |

`M1/` has 144 tests: 100 C programs, 43 IR files (40 of them use
`%{msil_ll}`; the three trap tests pin their levels) and one `.test` that
compiles a C program with `-g`. `02-fp/strict-i128.c` (M24) is a Phase 3
feature test outside `M3/`: `M2/08-semantics/matrix.txt` lists it on a
`#! p3-tests:` line, because its Linux oracle needs the `__int128` helpers
that a native build calls, which E7 takes from `libgcc_s.so.1` (E7h has
them only since M25, from native compiler-rt's builtins), and the legs that
run Phase 3's tests take it from there ("Running the tests").

`M2/` (Phase 2, from M14) holds programs of several files that `msil-ld`
links (`%{msil_prog}`), in the tiers of plan 5.12.5:

| Directory | Since | Covers |
|---|---|---|
| `00-link/` | M14 | two or more files: calls and data across them, `static` functions and variables of one name, weak and strong definitions, inline functions (COMDATs), common symbols, constructor priorities across files, structs by value and returned across files, K&R definitions across files, `main` in a later file, a file with data only; since M20 more than 32 data relocations, unaligned, 4-byte and to functions, through the relocation loop (`reloc-loop`, whose 4-byte sites come from IR in an archive), and 65,600 functions and 65,600 variables at `-O0` past the per-type limits, into spill classes (`spill-limits`, `REQUIRES: msil-scale-tests`; since M21 in two generated files of 32,800 each, because one CIL object cannot pass the limits, and with its own verification steps under a 1,200-second limit, because verifying the 6.8 MB image takes minutes) |
| `01-archive/` | M14 | archives: lazy members, members with data only, members of one name in two archives, two archives that need each other (no group needed, as in lld), members that define `puts` and `fdim` and win over the C library |
| `02-lto/` | M14 | stock-clang bitcode for the native triple, also inside an archive, and `msil-ld`'s once-per-link warning about it; since M20, with `-flto` forced, LTO images (`lto-pe`, which also checks that the link runs `msil-ld` alone and writes a PE32+ EXE), ThinLTO (`thinlto`), `--lto-partitions=2` (`lto-partitions`), CIL objects mixed with MSIL bitcode, positional and in one archive (`mixed-objects-bitcode`), signature mismatches inside one file (`intra-tu-mismatch`: a warning exactly once at `-O0` and `-O2` for an `int` argument of a `long long` parameter, which the compile step cannot fold, and the integer-versus-floating-point error of a file compiled at `-O0`; plan 5.9.8 as clarified for M20), calls of one definition with one IR call type, each decided by its own `signext`, `zeroext` or `byval` attribute in both link orders at `-O0` and `-O2` (`lto-call-attrs`, Linux triples: `unsigned char` 200 and `signed char` -56 reach an `int` parameter widened as natively, with no diagnostic, and a `byval` struct call and a call one argument short stop the link with the error and the adapter warning, each exactly once), and `sret` and `byval` mismatches whose IR call type equals the definition's, which stop the link with plan 5.9.8's errors, each exactly once, at `-O0` and `-O2`, as the object path does (`lto-same-type-mismatch`, the `byval` case on Linux triples only) |
| `03-native/` | M15 | native libraries: C library functions outside the standalone table (`strlen`, `strcmp`, `atoi`, `malloc`, ...) and a program without output, glibc's versioned libm functions and its IFUNCs (Linux triple), `kernel32.lib`, `htons` imported by ordinal, `strdup` through an oldnames alias and the functions of `--ucrtbase-imports` (Windows triple), a `native.dll` or `libnative.so` that the test builds and ships (`%{msil_native_libs}`, `%{msil_deps}`), `-Wl,--print-imports` and the linked text's P/Invokes, and the named errors for an undefined function and for `-Bstatic` (with `OBJ` lines for the object path since M20); since M20 native variables: those of a test-built library, read and written (`data-import-testlib`), glibc's `stderr`, `environ` and `optind` (`data-import-glibc`, Linux) and `msvcrt.dll`'s `_iob` (`data-import-msvcrt`, Windows) |
| `04-shared/` | M22 | library assemblies (`%{msil_shlibs}`) and what links against them: a library and its program, recon E7 (`lib-and-prog`: calls, exported and `extern` data, both kinds of cross-assembly relocation, pointer identity both ways, the library's constructor before `main`, a program function that the library calls), one address per library function on the .NET Framework too (`framework-identity`, recon E2), cycles of two and three libraries through interface libraries, with complete data in each (`cycle-pair`, recon E4b, and `cycle-three`), initialization before the program, dependencies first, an otherwise unused library included (`init-order`, recon E4c), the heap, a `FILE *` and `errno` shared by a library and its program (`c-state`), two libraries built from the same code keeping a copy each (`archive-in-two-libs`), a library missing at run time and one that lost a function, which stop with `System.IO.FileNotFoundException` before `main` and with `System.MissingMethodException` in the calling method (`missing-library`, `missing-member`: a transcript, then `not %msil_exec --expect` on the broken deployment), a C# program compiled by `%msil_csc` for .NET 8 and the .NET Framework 4.8 against a library with `--export-class=Contoso.Lib.Native` (`csharp-consumer`, FileCheck), `%{msil_det}` with libraries and an interface (`lib-det`), the ildasm and ilasm round trip of a library, after which a program links against the copy (`roundtrip-library`), a library found by `-L` and `-l`, and the static archive that `-l` prefers (`lsearch-managed`), and, since M23, a 40-byte struct returned through `sret` and passed by value across the assembly boundary and a K&R call that promotes a `float` to `double` (`struct-abi`). Sources use an `API` macro (`__declspec(dllexport)` on Windows, default visibility elsewhere) and import data with `__declspec(dllimport)` on Windows, as the native oracle needs |
| `05-refs/` | M21 | reference binding with the real reference packs: `mscorlib-safe` (`%msil_check_mscorlib_safe` on every runtime of the leg: the entries of `msil-ld --print-bcl-table`, 14 in M21, 24 since P-1a, 28 since M27 and 43 since MC-1, and a probe that `NativeLibrary::Load` through `[mscorlib]` fails), `p1prog` (the recon's program, which uses every BCL member of Phase 1, in every leg, with the AssemblyRef rows that leg must give), `rows-none`, `rows-net8` and `rows-net10` (the rows without references and with each .NET pack, in first-use order, checked by `Inputs/refrows.py`; with the scopes stripped the listings equal the link's without references; the runs on the pack's .NET, with ILVerify against the pack and PEVerify skipped, and the negative runs: `System.IO.FileNotFoundException` on the .NET Framework and, for the .NET 10 binding, `System.MissingMethodException` on .NET 8 (the .NET 8 host cannot load `<Module>`'s .NET 10 references and reports the entry point missing; the .NET 10 run of the same image is the positive control); a run on a given .NET goes through `Inputs/net<N>.runtimeconfig.json`), `net48-equals-none` (equal canonical listings), `positional-pack` (positional `.dll` references give images byte-identical to every `--reference` form), `facade-only` and `two-corlibs` (the core-library errors, through `%{msil_prog_fail_O2}`), `dataimport-nativelibrary` (`03-native/`'s data import through `NativeLibrary` with the .NET 8 pack, on .NET 8 and in WSL on .NET 10, and M20's helper with the .NET Framework's) `lto-text-mscorlib` (`-S` and `--lto-emit-asm` text keep `[mscorlib]`, an LTO image binds to the pack, and `--lto-emit-asm` still rejects a set without a core library) and, since M23, `netcore-dll-name` (a program bound to the .NET 8 pack, linked by the clang driver as `prog.dll` without a warning, verified against the pack, and run with the `prog.runtimeconfig.json` the test writes, on Windows also as `dotnet prog.dll`) |
| `06-det/` | M14 | determinism: `%{msil_det}` builds a program twice and compares every object, archive and output: `det-lto` (bitcode with `-flto` forced, also with `--lto-partitions=4`), and since M20 `det-obj` and `det-archive` (CIL objects, archives and `msil-ld`'s image) |
| `07-equiv/` | M20 | explicit equivalence checks with their own RUN lines (feature `msil-cil-dump` or `msil-mdcanon`): O3 on one C file (`o3-single`), above the relocation-loop threshold from C and from IR (`o3-reloc-loop`) and with named sections, `__start_`/`__stop_` and a constructor-table entry (`o3-sections`, whose `-S` image also runs), and O4 on the zoo (`o4-zoo`, without its weak undefined function and its alias, whose whole-program forms O4 cannot compare) and with sections and constructors (`o4-sections-ctors`); each also has a composite against its native transcript |
| `08-semantics/` | M14 | the link-semantics matrix of plan 5.9.16 (`llvm/docs/MSIL/Status.md` section 2), through LTO and, since M20, through CIL objects: native transcripts, or named diagnostics for duplicate, undefined and mismatched symbols, thread-local variables and destructors; since M15 a library named by `#pragma comment(lib)` (`pragma-comment-lib`) and `qsort` with a C comparator, a named error until C functions can be passed to native code in M28 (`native-callback`); since M19 a declaration without a prototype called with two argument lists (`knr-two-arities`); since M20 `__start_`/`__stop_` (`p3-start-stop` on Linux, `p3-start-stop-windows` as the named error), a constructor in `.init_array` or `.CRT$XCU` (`p8-section-ctor`, also through `clang -S` and ilasm) and its order against a constructor of equal key (`ctor-slot-order`), common symbols of different sizes (`common-largest`), unaligned pointers in data (`unaligned-reloc`), the call adapters and their warnings (`int-ptr-adapter`, `missing-arg-adapter`, `weak-def-sig-mismatch`), the signature error (`float-int-mismatch`), `--gc-sections` against `used` and `retain` data (`gc-used-retain`), entries of a named section between two markers that only pointer arithmetic reaches, which the default `--gc-sections` link keeps as a native link does (`section-bracket`; `obj` pipeline only, because under `-flto` LTO drops them first, as native LTO does), narrow unsigned results called through `int` prototypes, with no warning (`narrow-result-mismatch`), narrow arguments passed to wider parameters, with the adapter warning for the `long long` ones (`narrow-arg-mismatch`; since M21 it builds the program through objects and through LTO in every leg, on the leg's triple at `-O0` and `-O2`, checks each pipeline's warnings and requires the two transcripts to be equal), the import attributes against a test-built library (`import-attrs`), and `OBJ` checks of the object path on the existing diagnostic and adapter rows; since M22 the library rows (`%{msil_shlibs}`): a function that the program and its library both define, each calling its own, with `msil-ld`'s warning (`p2c-bsymbolic`), a cyclic pair with constructors (`p2c-cycle`) and weak library definitions against the program's strong ones (`p2c-weak-def`), and constructors that take glibc's `argc`, `argv` and `envp` (`initarray-args`: the program on Linux triples, the named error on Windows triples); since M23 the P3 rows, each pinning its Phase 2 diagnostic until phase 3 brings its transcript: a `.fini_array` slot (`fini-array`, Linux) and a `.CRT$XTU` slot (`crt-xt`, Windows), `global destructors are not supported yet: <s> in <file>`; `atexit` (`atexit-order`, `undefined symbol: atexit`); a variadic definition called from another object (`variadic-def-xtu`, the definition's error from `clang -c` under `obj` and from `msil-ld` under `lto`); and `matrix.txt`, one line per row and variant of plan 5.9.16 with its tests, native result, pipelines, triples and Phase 2 result, which `matrix-coverage.test` checks with `Inputs/check-matrix.py` (its self-test and the repository); since M24 (plan 5.17.12) the file also has the header lines `#! rows:` (the rows that need a line), `#! obj-lto:` (the rows whose lines list both pipelines) and `#! p3-tests:` (the Phase 3 feature tests outside `M3/`, which `check-matrix.py --p3-tests` prints for the legs), a native column may carry `; rule <triple>: <why>` clauses (`%{msil_expected_rule}`), and `check-matrix.py --legs`, which the phase gates give the output of `lit-legs.ps1 -Describe`, checks that the legs run every line on its pipelines and triples; since M27 it has the first row that Phase 3 adds (plan 5.17.12), `sjlj-xasm`, whose test is `M3/07-sjlj/sjlj-xasm.test` (a program and a `-shared` library that longjmps into it), with `transcript` in its Phase 2 column, listed in `#! rows:` and `#! obj-lto:` |
| `09-hosted/` | M15 | the optional hosted leg (plan Q16), compile-only: glibc's 38 C and POSIX headers and the UCRT's headers with `-fsyntax-only`, a hosted glibc program linked to text against glibc's real `libc.so` and `libm.so` scripts, `atexit`, which glibc defines only in `libc_nonshared.a`, as a named error, and the spellings that glibc's headers give functions of the callback list (`__sysv_signal`, `ftw64`, `nftw64`, `scandir64`) as named errors too. Its `lit.local.cfg` needs only clang with the MSIL target |

`M2/` has 127 tests (12, 5, 9, 15, 14, 12, 3, 5, 47 and 5); 96 compare a
transcript (`08-semantics/initarray-args` only on Linux triples, where
Windows triples pin its named error), 17 pin a named diagnostic, the three of
`06-det/` and `04-shared/lib-det` check determinism,
`08-semantics/matrix-coverage` checks `matrix.txt` against the tests,
`04-shared/csharp-consumer` FileChecks a C# program's output,
`03-native/print-imports.test` checks `msil-ld`'s
`--print-imports` and linked text, `05-refs/mscorlib-safe.test` runs the
probe of `check-mscorlib-safe.py`, `05-refs/lto-text-mscorlib.test` checks
text, rows and a diagnostic, and the five of `09-hosted/` only compile and
link (two of them to a named link error). `05-refs/netcore-dll-name` also
requires `dotnet-runtime-8` and `msil-cil-dump`; `08-semantics/fini-array`
requires a Linux triple and `crt-xt` a Windows one. In `04-shared/`,
`csharp-consumer` requires `msil-csc` (its .NET Framework half also
`msil-netfx` and a Windows triple), `roundtrip-library` `msil-roundtrip`
(so it runs with `msil_roundtrip=1`: in the `roundtrip` leg and M22's
gate) and `msil-cil-dump`, and `lsearch-managed` `msil-ar`. The tests of `05-refs/` other than
`p1prog` and `mscorlib-safe` require the packs they bind to
(`msil-refpack=<name>`), and `rows-none` the leg without references
(`msil-ref=none`). Every transcript but three is the same on
Windows and on the E7 Linux oracle; the exceptions are
`08-semantics/section-bracket.linux.expected` (without the `mysec` line,
exit status 82: only the Windows program also walks an MSVC `$` group),
`08-semantics/narrow-arg-mismatch.linux.expected` (with the `si(-56)` and
`sl(-56)` lines, exit status 32: only the Linux program makes the
`signed char` calls) and `08-semantics/initarray-args.linux.expected` (the
constructors got `argc`, `argv` and `envp`; its `.expected` file is the
native Windows build with both constructors compiled out, which no MSIL leg
compares against). The library tests whose data hold another assembly's
addresses keep one transcript for both oracles, although native MSVC code
cannot hold another DLL's address in a static initializer: their sources set
those pointers in a constructor only for the native Windows build
(`STATIC_XRELOCS=0`), and every MSIL build and the Linux oracle use the static
initializers, which `msil-ld` turns into cross-assembly relocations.
`08-semantics/p4-selectany` (`__declspec`) and `p3-start-stop-windows`,
and `03-native/kernel32`, `ordinal-import`, `oldnames-alias`,
`ucrtbase-imports` and `data-import-msvcrt` require a Windows triple;
`02-lto/lto-call-attrs` (Windows triples put no extension attribute on a
`char` argument and pass a 32-byte struct by reference, not `byval`),
`03-native/ifunc` and `data-import-glibc` and `08-semantics/p3-start-stop`
a Linux one, and `08-semantics/initarray-args` runs its program on Linux
triples only. Three tests have a part for one triple only:
`02-lto/lto-same-type-mismatch` defines and checks its `byval` case only
for a Linux triple, because Windows triples pass both structs by
reference, `08-semantics/section-bracket` links its `$` group (`b.c`) only
for a Windows triple, and `08-semantics/narrow-arg-mismatch` calls its
`signed char` functions and checks their adapter warning only for a Linux
one, because Win64 leaves the upper bits of a `char` argument undefined.

`M3/` (Phase 3, from M24) holds the execution tests of Phase 3's features
(plan 5.17.13), one directory per feature area, each created by the
milestone that implements its feature; the numbers are plan 5.17.13's
(`00-frames` M26, `01-tls` M31, `02-lifecycle` M29, `03-helpers` M24 and
M25, `04-switches` M33, `05-variadics` M26 and FX-5, `06-callbacks` M28,
`07-sjlj` M27, `08-atomics` M24 and M30, `09-threads` FX-1 and M28,
`10-hosted` M24, `11-byval` M34, `12-combined` M35; `13-managed-calls`,
MC-1's, which plan 5.20.11 MT3 adds; `14-references`, R-a's, which plan
5.21.14 RV28 adds; and `15-memory`, FX-2's, which section 12's row
'Contract rows (FX-2)' adds to plan 5.17.13). M24 created three, M25
added the helper tests of `03-helpers/`, M26 created `00-frames/` and
`05-variadics/`, M27 created `07-sjlj/`, MC-1 created
`13-managed-calls/`, R-a created `14-references/`, FX-2 created
`15-memory/`, FX-1 created `09-threads/`, and FX-5 added `msvcrt-ldfmt`
to `05-variadics/`:

| Directory | Since | Covers |
|---|---|---|
| `00-frames/` | M26 | dynamic allocas on no loop (plan 5.15.8 H0), each a `localloc` in the middle of its method with a native-int size: `vla.c` (one- and two-dimensional VLAs, of structures, over-aligned ones, several in one function, in nested blocks, passed to callees, `sizeof` at run time, in recursive functions, and their release when the function returns) and `alloca.c` (memory that outlives the block that allocated it, over-aligned `__builtin_alloca_with_align`, allocas beside address-taken locals, buffers handed to callees, and release at return, with 4000 calls of 32 KiB from a loop of the caller). Both are `%{msil_c}` programs, and every function with a VLA or `alloca` is `noinline` and has it outside its loops; an allocation in a loop is a compile error until M32, which `llvm/test/CodeGen/MSIL/dynamic-alloca-error.ll` pins |
| `03-helpers/` | M24, M25 | `_BitInt(N)` results and arguments across files for N = 7, 17, 33, 65 and 127 (`bitint-abi`, M24): IR checks pin both triples' signatures after upstream merge U2's x86-64 ABI changes (no result is extended, so the caller narrows it; arguments keep their rules), and the program's `noinline` callees return and take values whose upper bits would reach its output unless each side narrows and widens as natively, at `-O0` and `-O2`, through objects and LTO. Since M25 the compiler-runtime helpers of the helper archive `clang_rt.builtins`, against the hosted native oracles, which get compiler-rt's results too: `helpers` (Annex G complex products and quotients, `_Float16` arithmetic and rounding, `__bf16`, `_Float16` to and from `__int128`, `__builtin_powi` and `__int128` `__builtin_mul_overflow`), `f16-hashes` and `bf16-hashes` (the conversions on every `_Float16` or `__bf16` value, on rounding boundaries and on named cases, printed as hashes), `complex-matrix` (`__muldc3`, `__divdc3`, `__mulsc3` and `__divsc3` on named cases and on a 14^4 matrix of special operands), `powi` (`__powidf2` and `__powisf2` on the Linux triple, the UCRT's `pow` and `powf` on windows-msvc, as native code calls them, so `powi.linux.expected` holds the Linux transcript), `longdouble` (the archive's `long double` forwarders against native `long double` code, printed as `double` bits; `-fno-builtin` in `%{msil_copts}` keeps the calls), `longdouble-archive` (`REQUIRES: msil-triple-linux, msil-cil-dump`: `sqrtl`, `strtold`, `nexttoward`, `daddl`, `dsubl`, `dmull` and `ddivl` are methods of the image that call the C library's `sqrt`, `strtod`, `nextafter`, `f32xaddf64`, `f32xsubf64`, `f32xmulf64` and `f32xdivf64`, not P/Invokes of its `long double` functions, and the last four set `errno` as native `daddl` does after an overflow, an underflow to zero, a division by zero and an invalid operation, against E7h's transcript), `longdouble-coverage` (`Inputs/helper-archive.py table`, after the script's self-test: every name of `msil-ld`'s `long double` list has a forwarder in `msil/lib/builtins/msil_longdouble.c` or a line there saying it is not forwarded), `archive-contents` (`Inputs/helper-archive.py archive`, through `%msil_nm`: the archive at the path that clang names, for the leg's triple and the two default triples, holds plan 5.14.3's minimum and nothing that it keeps out) and `shared-private` (`REQUIRES: msil-cil-dump`: a `-shared` library and its program each link their own copies of the helpers they call, and the library exports none; `Inputs/cil-listing.py` reads the listings). M25's programs have no `-S` reference, and those that call helper-archive functions have no `--lto-emit-asm` text either (a helper that the program calls stops the text link at the archive's CIL member, and one that code generation creates is the runtime-helper error, plan 5.14.3 A9), so they say `UNSUPPORTED: msil-link-output=il`; `powi` and `longdouble` say `UNSUPPORTED: msil-link-output=il && msil-triple-linux`, because on windows-msvc they call only the UCRT and run with `msil_link_output=il` |
| `05-variadics/` | M26, FX-5 | variadic functions (plan 5.15.2), split-file `.test` programs: `va` (the recon's `va.c`, extended: definitions and calls, `va_list`, `va_copy`, structures and `__int128` in `...`, a variadic function returning a structure through `sret`, a call in a loop and through a structure field, `va_list`s handed to `vsnprintf`), `regs` (`REQUIRES` the Linux triple: a System V `va_list` with arguments in the register save area, built as native `va_start` leaves it, read by compiled `va_arg`), `natives` (fixed-arity calls of `open`, `fcntl` and `ioctl`, and `dprintf`, `sscanf`, `asprintf` and `syslog` through their `va_list` variants on Linux; the UCRT's inline functions on windows-msvc; `natives.linux.expected`), `winfp` (Windows triple only: `msvcrt.dll`'s `sprintf` as an explicit import, called with fixed arity per call site and each `double` as its 64-bit pattern), `ucrt-noinc` (the `printf` and `scanf` families declared without `<stdio.h>`: on windows-msvc each of the helper archive's 32 members of `msil_ucrt_stdio.c`, with outputs that tell the option words apart and `#pragma comment(lib, "legacy_stdio_definitions")` ignored; glibc's standard narrow functions through their `va_list` variants on Linux; since M27 `scanf` and `vscanf` read an integer and a string, and on Windows `wscanf` and `vwscanf` an integer and a wide `%s` (the legacy wide-specifier bit), from a split-file part given as stdin through `REDEFINE: %{msil_run_opts} = --stdin %t/stdin.txt`; `ucrt-noinc.linux.expected`), `ucrt-rounding` (the stdio option bits: `%.0f` of 0.5 and 2.5 and other exact halves through `printf`, `sprintf`, `snprintf` and `fprintf`, and the options words on windows-msvc; `ucrt-rounding.linux.expected`), `native-errors` (Linux: a `double` or a structure by value passed to a fixed-arity native, and the address of glibc's `printf`, each a named error at `-O0` and `-O2` on both pipelines, FileChecked, never `LLVM ERROR`) and `shared-variadic` (a `-shared` library, `valib` through `%{msil_shlibs}`, whose variadic exports `vsum` and `vfmt` the program calls directly on both triples: an `int`, a `double`, a 16-aligned structure and an `int` per group read by the library's `va_arg`, and a `va_list` passed on to the C library's `vsnprintf`; `UNSUPPORTED: msil-link-output=il`, and an O4 `skip` line like the other `-shared` tests), and since FX-5 `msvcrt-ldfmt` (Windows triple only: `msvcrt.dll`'s `vsprintf` and `sscanf` as explicit imports, the `vsprintf` with a `va_list` that the program builds and the `sscanf` called with fixed arity, and the UCRT's `snprintf` and `sscanf` of `<stdio.h>`, each with a format built at run time through a `volatile` copy: `%.3Lf\|%d` of 2.5 and 7 must print `2.500\|7`, and `%Lf %d` must store 2.5 and 7 into a `long double` between two 16-byte guards that stay intact, which shows that both C runtimes read and store `%L` as an 8-byte `double`, the reason why clang's `long double` format checks are off on x86_64 windows-gnu (plan section 6, FX-5; Status.md section 2); the native oracle calls the UCRT's `vsprintf` and `sscanf` in place of `msvcrt.dll`'s, since `msvcrt.dll` is no import library of a native MSVC link, and prints the same transcript). `ucrt-noinc` says `UNSUPPORTED: msil-link-output=il && msil-triple-windows`: on windows-msvc it links the helper archive's CIL member, so `msil-ld`'s `--lto-emit-asm` text stops with `--lto-emit-asm cannot link CIL objects` (plan 5.14.3 A9), and `equiv-allowed.txt` skips its O4 there; on the Linux triple it links no helper member and runs with `msil_link_output=il` and O4 |
| `07-sjlj/` | M27 | `setjmp` and `longjmp` (plan 5.15.4), split-file `%{msil_prog}` programs through the real `<setjmp.h>`, which print after a `longjmp` only what C17 7.13.2.1 defines (volatile locals, locals not modified after the `setjmp`, memory and `setjmp`'s result): `sjlj-semantics` (the sjlj recon's 14 cases c01-c14: a round trip, `longjmp(b, 0)` returning 1, locals, a frame with its own `setjmp` whose filter declines, recursion, a re-armed buffer, a `memcpy`'d buffer, two sites in one function, `longjmp` through a function pointer and out of an indirect call, `setjmp` as a `switch` condition, Lua's chained handlers, 1000 round trips from varying depth, and on Linux `sigsetjmp`/`siglongjmp` and `_setjmp`/`_longjmp`; and three more: c15 longjmps to its own buffer in the function that called `setjmp`, c16 takes `&longjmp` in a second translation unit, compares it with the first one's and longjmps through it, c17 passes and returns a 24-byte structure by value across a site; two sources, and `sjlj-semantics.linux.expected` because `sizeof(jmp_buf)` differs), `sjlj-xasm` (the matrix row: a `-shared` library, `sjlib` through `%{msil_shlibs}`, with direct calls only, longjmps to the program's buffer directly, from a recursion and below a program frame without a `setjmp`, to `memcpy`'d copies of it in a library local and in a library buffer, past a library frame with its own `setjmp` whose filter declines, and with `longjmp(b, 0)`, with round trips inside the library between the cases), `sjlj-xasm-callback` (library `cblib`: a program callback that the library calls through a pointer longjmps to the program's buffer, under a plain library frame and past a library `setjmp` frame, and to the library's own buffer with the values 4 and 0; it passes because a cross-assembly function pointer is still Phase 2's managed `calli`, and from M28 its Linux runs become the thunk filter's loud failure, R8), `sigsetjmp-mask` (`REQUIRES: msil-triple-linux`: `siglongjmp` and `longjmp` to `sigsetjmp(b, 1)` restore the saved mask, while mask 0, a variable mask read from volatile globals (1 and 0), `setjmp` and `_setjmp`/`_longjmp` leave it as it is, with SIGUSR1 blocked or unblocked after the site; the mask the runtime starts with is never printed), and two loud failures under `%{msil_prog_loud_O0}`/`%{msil_prog_loud_O2}`: `sjlj-loud-nobuf` (a `longjmp` to a `memset` `jmp_buf` inside a `setjmp` site ends on the unhandled `ExternalException` that `__msil_longjmp`'s refusal throws, never returning to the site) and `sjlj-loud-trap` (a trap inside a call wrapped after a site, below a second frame with its own site, ends on its own unhandled `NullReferenceException` because both wrapper filters decline it). The two `-shared` tests say `UNSUPPORTED: msil-link-output=il`, as the other `%{msil_shlibs}` tests do |
| `13-managed-calls/` | MC-1 | managed calls from C (plan 5.20), 31 split-file tests whose functions are declared with `msil_method` (and `msil_catch`) and call .NET members through the backend's stubs: 23 `%{msil_prog}` programs (`dead-call-binding` through `%{msil_prog_O2}`, with RUN lines of its own for its other link modes), and `text-stubs`, `static-same-file-name`, `mixed-link` and five tests of whole-program text's run-time checks (`text-checks`, `text-value-type-as-reference`, `text-reference-type-as-value`, `text-enum-param` and `text-enum-result`), which have RUN lines of their own. Five programs bind through `msil-ld`'s built-in table with no reference: `static-call` (`Buffer::MemoryCopy`, `Marshal::AllocHGlobal`, `BitConverter::GetBytes(int32)` and `Environment::GetCommandLineArgs()`, with each array handle freed once), `strings` (a UTF-8 round trip of non-ASCII text through `Marshal::StringToHGlobalUni(string)`, and invalid UTF-8 sequences mapped through `msil_catch` and `DecoderFallbackException` to the C library's `EILSEQ`), `wide-strings` (`char16_t *`, `char32_t *` and `wchar_t *` arguments, UTF-16 on Windows and UTF-32 on Linux), `handles` (a loud failure: `newobj`, `callvirt`, a property getter and `GCHandle::Free` exactly once per handle, then a new string handle, which the failing call ends the program with, passed as the `this` of `Exception::get_HResult` and failing `castclass` with `InvalidCastException`) and `shared` (a `-shared` library, `mclib` through `%{msil_shlibs}`, whose exported functions make managed calls of their own, and the program frees a handle the library returned; `UNSUPPORTED: msil-link-output=il`). `text-stubs` needs no reference either: at `-O0` and `-O2` it compiles `clang -S` text with `this-gch` stubs (`GCHandle::get_IsAllocated` and `Free`) and `this-val` stubs (`DateTime::get_Ticks`, and `GetHashCode`, `Equals`, `GetType` and `TimeSpan`'s `ToString` in `System.Object`'s form), FileChecks those final forms, assembles the text with `%ilasm -exe`, verifies it and runs it on the leg's runtimes and, with `msil_run_netfx`, on the .NET Framework, against its CHECK lines. The five text-check tests need no reference either (plan 5.20.6 MW2 as amended): at `-O0` and `-O2` each builds `clang -S` text and, from `clang -flto -c` bitcode, `msil-ld --lto-emit-asm` text without references (`REDEFINE: %{msil_ref_flags} =`), assembles both with `%ilasm -exe` and runs them on the leg's runtime, on it again with `DOTNET_TieredCompilation=0` and, with `msil_run_netfx`, on the .NET Framework. `text-checks` holds right declarations of every checked row (`this-val` and `this-obj` getters and instance fields, interface members through `this-obj` handles, the constructors of classes and of value types, `HandleRef`'s `.ctor(object, native int)` among them, `enum` parameters and results, two `enum` parameters before a `msil_catch` stub's `.try`) and of rows that keep their TypeRef (a `this-val` `Int64`, a `this-obj` `String`, `GCHandle::Free`), FileChecks the checks in both texts (the TypeSpec `castclass class`, `unbox valuetype` and `box valuetype` tokens, and the enum tests, `ldtoken`, `Type::GetTypeFromHandle`, `Type::get_IsEnum` and `sizeof`, with their labels and no local), verifies and force-JITs both images and runs them also on each `msil_also_run` runtime, against its CHECK lines; the other four hold wrong declarations, whose transcript is the status line alone and whose stderr report is FileChecked: `text-value-type-as-reference` (`DateTime::get_Year` and `DateTime`'s constructor on `System.DateTime`) and `text-reference-type-as-value` (`StringBuilder::get_Length` and `String::get_Length` on `valuetype` TYPEs, and `System.Action`'s `.ctor(object, native int)` on `valuetype System.Action`, given a C function's address) end with `[unhandled exception: System.TypeLoadException]` and the type loader's `... due to value type mismatch` (neither verified nor force-JITted: jitall reports the refused stub), and `text-enum-param` (64-bit integers for `TimeSpan` in `DateTime::Add`, for the `int32` enum `DateTimeKind` in `DateTime::SpecifyKind` and for `FileMode` in a `FileStream` stub whose `msil_catch` entries list `InvalidProgramException`, and an `int` for `valuetype System.Int32` in `Math::Abs`) and `text-enum-result` (`TimeSpan::FromTicks` and `DateTime::get_DayOfWeek` read as 64-bit integers) end with `[unhandled exception: System.InvalidProgramException]` and T-M7's text, are force-JITted and run also on each `msil_also_run` runtime, and are not verified (a struct passed or returned as an integer is unverifiable IL). Twenty say `REQUIRES: msil-refs-netfx` and link with `%{msil_refs_netfx}` ("What runs"): `value-types` (`DateTime`'s constructors as boxed handles, `this-val` getters and boxed results), `catch-map` (a loud failure: missing files and directories through `FileStream`'s constructor and `File` members mapped to their codes, the order of the entries, an invalid UTF-8 path, then the empty path's `ArgumentException`, which no entry lists, escaping), `enum-args` (`FileMode`, `FileAccess`, `FileShare` and `SeekOrigin` passed as integers), `field-read` (`Stopwatch.Frequency` with ASSEMBLY `"System"`, `String.Empty` and `DateTime.MinValue` through `ldsfld`), `console` (`Console::OpenStandardOutput()` and `Stream::Write`), `arrays` (`newarr` through an array TYPE, `Marshal::Copy` and `System.Array` members), `conversions` (the remaining conversion rows and member kinds: `GCHandle::Alloc` as a `gch` result and `GCHandle::ToIntPtr` as a `gch` parameter, `Char` members from `char16_t`, `Single::IsNaN` and `Math` members on `float32`, the 0.0 that `msil_catch`'s handler returns for a `float64` and a `float32` result (`Double::Parse` and `Single::Parse` with `msil_catch("System.FormatException", ...)`: `"x"` gives +0.0, printed as its bit pattern so that any other value shows, and the code, also in the .NET Framework run, and `"25"` gives 25 and leaves the code unwritten), and instance field reads through a `this-val` handle (`ComTypes.FILETIME`'s fields) and a `this-obj` handle (`StructLayoutAttribute`'s `CharSet` and `Size`)), `inherited` (also `REQUIRES: msil-ilverify, msil-peverify`: `GetHashCode`, `Equals`, `ToString` and `GetType`, which `ComTypes.FILETIME` only inherits, called through `this-val` handles as `constrained. V` and `callvirt` of the declaring type's member, with `Guid`'s own `GetHashCode` and `ToString` as the `call V::M` control, and the static methods `Enum::GetNames`, through the enum `DayOfWeek` with TYPE `valuetype System.DayOfWeek` and `System.DayOfWeek`, and `Object::ReferenceEquals`, through `valuetype System.Guid`, which those types only inherit, called as `call D::M` on their declaring type; the image passes ILVerify and PEVerify whether `msil-ld` rewrites the objects' sites after binding or LTO writes the final form), `interfaces` (members called through interface types: `ICollection::get_Count`, `IEnumerable::GetEnumerator` with `IEnumerator::MoveNext` and `get_Current`, `ICloneable::Clone` of an array, `IComparable::CompareTo` on strings, `IDisposable::Dispose` on a `MemoryStream`, and an array passed to `ArrayList`'s `ICollection` constructor), `narrow-values` (`int8`, `uint8`, `int16` and `uint16` values with the high bit set through `Math::Max` overloads, the sign-mismatched pairs that the `val` row allows, the `val` row's `uint32`, `uint64` and `native uint` cells with the high bit set and its `int64` cell below zero (`Math::Max`, `Math::Min` and `UIntPtr::Add`), `char` values at or above U+8000, `bool` arguments from 2, 256 and -1 and from `char`, `short` and `unsigned short` values narrowed from wider ones, a `_Bool` passed to `bool` and `uint8` parameters, and a `_Bool` result of `Convert::ToByte` and `ToSByte` that is 0 or 1), `null-handles` (a 0 `this-obj`, `this-val` or `boxed` handle is null, so `Exception::get_HResult`, `DateTime::get_Ticks` and `DateTime::Compare` throw `NullReferenceException`, and a 0 `this-gch` value makes `GCHandle::FromIntPtr` throw `InvalidOperationException`, each mapped by `msil_catch`; a 0 `obj` argument is null and the call succeeds), `static-units` (two files that each declare `static` managed calls `get` and `pick` for different `Math` members, `pick` with the same C prototype in both, each calling its own, through objects and LTO), `static-value-members` (`DateTime::get_Now` and the field `TimeSpan::Zero` with the TYPEs `valuetype System.DateTime` and `valuetype System.TimeSpan`, which objects carry as TypeSpec parents, and `get_Now` again with the TYPE `System.DateTime`, each boxed result read through `this-val` and freed once), `ctor-once` (an external constructor managed call of `Console::WriteLine()` declared in two files prints one blank line before `main`, and `main`'s direct call one more), `ctor-per-unit` (a `static` one in each of two files prints one blank line per file), `ctor-argc` (also `REQUIRES: msil-triple-linux`: a constructor managed call of `Console::WriteLine(int32)` prints the `argc` that the start-up code passes), `exported` (also `REQUIRES: msil-triple-windows`, `UNSUPPORTED: msil-link-output=il` and an O4 `skip` line: the `-shared` library `mclib` exports its `dllexport` managed call `f_exp`, `Math::Abs`, which the program calls directly and through a pointer, while the library's own calls go through its stub), `dead-call-binding` (two files bind one external managed call `f` to `Math::Abs` and `Math::Sign`, the second only in a call that is dead once its `static` caller is inlined: at `-O2`, where its optimizer deletes that call and the declaration, every link prints nothing and the program exits with 130, as CIL objects, as a mixed link, through full LTO, through ThinLTO and with two LTO partitions, and at `-O0` each of those links fails with one T-M17 line), `static-same-file-name` (two files named `u.c` in two directories, compiled with `-flto`, whose `static` managed calls `get` bind `Math::Abs` and `Math::Sign` and keep two IR names, while their equal declarations `twin` share one; linked through full LTO at `-O0` and `-O2` and through ThinLTO at `-O2`) and `mixed-link` (also `REQUIRES: msil-cil-dump`: one managed call with `constructor(300)`, and `dllexport` on Windows, declared by a CIL object and a bitcode file of one program, which links with no diagnostic and prints one blank line before `main`; on Windows the two files also link `-shared`, whose export class `llvm-cil-dump` shows). `static-call`, `enum-args`, `console`, `shared`, `static-units`, `static-value-members`, `ctor-once`, `ctor-per-unit`, `ctor-argc`, `exported` and `dead-call-binding` put each managed declaration under `#if defined(__MSIL__)` with a C fallback, so the native oracle builds them; `strings`, `wide-strings`, `value-types`, `field-read`, `arrays`, `conversions`, `inherited`, `interfaces`, `narrow-values` and `null-handles` have hand-written expected files ("Adding a test"); `text-stubs`, `static-same-file-name`, `mixed-link` and the five text-check tests have none. The directory runs in `p3-full` and `wsl-p3`, and MC-1's gate runs it under `msil_pipeline=lto` too, on Windows and through WSL on `x86_64-unknown-linux-gnu-msil`; under `msil_equiv=1` ten of its `%{msil_prog}` tests skip O4 (`msil/utils/equiv-allowed.txt`, below) |
| `14-references/` | R-a | real .NET references in C (plan 5.21), 18 split-file `%{msil_prog}` tests whose programs declare `CLI_TYPE` structs (`<cli/cli.h>`), hold objects as `T ^` references in locals and in the parameters and results of `static` functions, and pass them to managed calls with the conversions `ref` and `this-ref`: `identity-null` (a reference declared without an initializer is NULL at every level, also each time a loop body or a backward `goto` reaches its declaration again, and a function that sets its result on one path only returns NULL on the other, the 'pick' shape that `-O1` would fold without the NULL store; after a jump out of a reference's initializer to a label in its scope (a `goto` and a computed `goto` in a statement expression, also in a `?:` arm), and in the self-initialization `String ^s = s;`, the reference reads NULL at every level; every null pointer constant converts to NULL; `==` and `!=` compare identity, also a class against Object; `!r`, `if`, `while`, `&&`, `\|\|` and `?:` test for NULL; GNU `r ?: s`; the conversion to Object; and `used` `static` functions whose dead reference parameters the optimizer passes as `poison`, which becomes `ldnull`, as the `-O2` image's listing shows under `%if msil-cil-dump`), `string-table` (strings through the built-in table alone: `Encoding::GetString` on throwing UTF-8 and UTF-32 encoders through a checked cast to `Encoding`, `Marshal::StringToHGlobalUni` and `StringToHGlobalAnsi`, `String::.ctor(char*)`, equal texts as different objects, a NULL `String ^` as a null string, and a `String ^` beside MC-1's UTF-8 and UTF-16 C strings for one `string` parameter), `string-builder` (`StringBuilder` and `String` members through references: `Append`, `Insert` and `Clear` chained on one reference, `ToString`, `Concat`, `Substring`, `ToUpperInvariant`, `op_Equality`, `IsNullOrEmpty`, a NULL `String ^` as a null string), `instance-members` (`Object::ToString`, `Equals` and `GetHashCode` through `this-ref` run the overrides of `String`, `StringBuilder`, `Version` and `Exception`, so `ToString` of a string is the same object; virtual properties of `Exception`; `IComparable::CompareTo` through interface references that checked casts make; `GetType` with `Type::get_FullName`, and `Object::ReferenceEquals`), `constructors` (`newobj` of `Object`, `Version`, `StringBuilder`, `Exception` and `ArgumentException` with integer, C-string and reference arguments, NULL included, `get_InnerException` and `get_ParamName` returning the references they got, and array constructors of `string[]`, `object[]` and `class System.Version[]` whose elements `System.Array` members store and load after a checked cast to `System.Array`), `fields` (static fields read through `ref` results, `String.Empty`, `Type.EmptyTypes`, `EventArgs.Empty` and `Type.Missing` for `field string`, `field class System.Type[]`, `field class System.EventArgs` and `field object`, each the same object when read again, the instance fields `ProviderName` and `KeyContainerName` of a `CspParameters` read through `this-ref` and `ref` (the String reference and the NULL that its constructor got), and array references between members: `Type.EmptyTypes` passed to `Type::GetConstructor`, the `string[]` that `String::Split` returns for a NULL `char[]` passed to `String::Join`, `BitConverter::GetBytes`' `uint8[]` to `Convert::ToBase64String`, and `String::ToCharArray`'s `char[]` to `String::.ctor(char[])`, which also takes NULL), `casts` (casts up to a base class, back down, to Object and to the own class keep identity, NULL casts to NULL, Object references cast to array classes, whose two spellings are one type, exception classes cast to `System.Exception`, and casts unused, inside expressions and in returns, all through built-in table members), `cast-loud` and `cast-loud-unused` (loud failures: an Object reference that holds a `UTF8Encoding` cast to `String`, its value used at `-O0` and `-O2` and unused at `-O0` to `-O3`, ends with `[unhandled exception: System.InvalidCastException]`, so no optimizer deletes an unused cast), `falls-off` and `falls-off-unused` (loud failures: a `static` function whose result is a reference falls off its end, its result used and ignored, and clang's trap ends the program there at `-O0` to `-O3` with `[unhandled exception: System.NullReferenceException]` before the caller's next line; under `%if msil-cil-dump` the `-O2` image's listing shows the method with its `object` result and the trap's `ldnull; throw`), `tickets` (`GCHandle::Alloc` declared as `intptr_t f(Object ^)` and `get_Target` as `Object ^f(intptr_t)`: tickets in a static array, a struct and `malloc`'d memory after the references that made them are gone, two tickets of one object, a ticket of NULL, and `GCHandle::Free`), `gc-stress` (strings and builders held only in reference locals, parameters and results keep their identity and text across compacting collections, `GC::Collect(2, Forced, true, true)`, and in a recursion 40 frames deep, checked against tickets made before the collections), `catch-ref` (`msil_catch` with reference results: NULL and the entry's code for a caught exception, the reference and an unwritten code for a success, an array result, a `.ctor` result, and a NULL `this` reference mapped from `NullReferenceException`), `lto-units` (three files that exchange objects as tickets through external functions, each declaring the same managed calls and casts, with `static` functions of one name; then, under `%if msil-cil-dump`, the `-O2` image's listing holds exactly one `String` cast stub under LTO (prefix `ONESTUB`) and at least one through objects (`OBJSTUB`)), `frames-mixed` (references beside address-taken arrays, an over-aligned array and a VLA in one frame, a reference local among the frame's data NULL until set, and a recursion that keeps a frame buffer and references intact in every level), `forms` (a typedef of a reference type, `typeof`, `typeof_unqual`, `__auto_type` and C23 `auto`, a second struct naming `System.String`, `_Generic`, `__builtin_types_compatible_p`, a statement expression, the comma operator, `const` after the caret, `register` locals and C23 `nullptr`, with `-std=gnu23`, then again at `-O1` and `-O2` with `-fextend-variable-liveness=all`, which gives every local an `llvm.fake.use`) and `setjmp-refs` (`setjmp` and `longjmp` beside references, in the shapes that compile at every level and under LTO because LLVM's inliners keep to the setjmp fence: a setjmp caller without references, and a `flatten` one, call a `static` helper that holds `String` and `Object` references across a call that longjmps out of the helper's frame, and functions that hold references call a `static` function, and an `always_inline` one, that calls a hand-declared `_setjmp3`, to whose site a `longjmp` comes back while the caller's references are live; after each `longjmp` the references of the functions above the setjmp caller keep their identity, text and length, and the program counts its four `longjmp`s). Six say `REQUIRES: msil-refs-netfx` and link with `%{msil_refs_netfx}` ("What runs"): `string-builder`, `instance-members`, `constructors`, `fields`, `gc-stress` and `catch-ref`; the other twelve bind through the built-in table with no reference. Every expected file is hand-written for both OSes ("Adding a test"): fourteen under MC-1's reason `managed member, no native oracle`, and `cast-loud`, `cast-loud-unused`, `falls-off` and `falls-off-unused` as loud failures, through `%{msil_prog_loud_<L>}`. The directory runs in `p3-full` and `wsl-p3`, and R-a's gate also runs it through objects at `-O0` to `-O3`, on .NET 8, and under `msil_pipeline=lto` on Windows and, through WSL, on `x86_64-unknown-linux-gnu-msil`; under `msil_equiv=1` eight of its `%{msil_prog}` tests skip O4 (`msil/utils/equiv-allowed.txt`, below) |
| `15-memory/` | FX-2 | `memset` with a length known only at run time (D15 as plan section 12's row 'D15 amended (FX-2)' amends it: a guard on the length's bits 32 and up, a loop of 2 GiB `initblk`s while the rest does not fit 32 bits, then one `initblk` of the rest), two split-file `%{msil_prog}` tests: `memset-loop` (every length from 0 to 200 and the lengths 255, 256, 257, 1000 and 4096, at offsets 0 to 15 of a global buffer that a constant-length `memset` sets to the guard byte 0xEE before each fill, through `memset`, `__builtin_bzero` and a zeroing loop, which LoopIdiomRecognize turns into a `memset` at `-O1`, `-O2`, `-O3` and `-Os` and which stays a loop of byte stores at `-O0` and at `-Oz` (where LoopRotation copies no loop header, so the loop keeps its exit test at the top and its store does not dominate the loop's exits, which LoopIdiomRecognize requires); the lengths and the fill bytes come from `volatile` objects, so nothing folds at any level; `REDEFINE: %{msil_copts} = -mllvm -msil-memset-guard-bits=4` and, for the code generation of an LTO link, `REDEFINE: %{msil_libs} = -Wl,-mllvm,-msil-memset-guard-bits=4`, so lengths of 16 bytes and more run the guarded loop of 8-byte blocks; after each fill the program compares every byte of the buffer, prints the first bad ones and ends with one summary line, the number of fills and of bad bytes and a checksum of the buffer after every fill; the bytes alone cannot show that the option took effect (at these lengths the default guard takes its other way, one `initblk`, which fills every case just as well), so the `-O2` image's listing (`%msil_cil_dump`, under `%if msil-cil-dump`) is FileChecked for the option's 8-byte loop block (`ldc.i4.8`, `unaligned. 1` and `initblk`, matched as one pattern) once for each way of fill, three in all (written out three times with the two `LOOP-NOT` lines around each, not as `LOOP-COUNT-3`, because FileCheck checks the `LOOP-NOT` lines before a counted check only up to its first match), and for neither the default guard's constant (`ldc.i8 4294967295`) nor its 2 GiB block (`ldc.i4 -2147483648`) anywhere in the listing, a check that fails for a compile without `%{msil_copts}` on the `obj` pipeline (clang generates the code) and for a link without `%{msil_libs}` under `lto` (`msil-ld` generates it); last, `%{msil_prog_fail_O0}` runs once with `%{msil_copts}` redefined to `-mllvm -msil-memset-guard-bits=3` (prefix `clang (LLVM option parsing):`) and once with `%{msil_libs}` redefined to `-Wl,-mllvm,-msil-memset-guard-bits=33` (prefix `msil-ld (LLVM option parsing):`, after which the clang driver reports the failed link), and `not %msil_ld -mllvm -msil-memset-guard-bits=3` runs on a missing object (the same `msil-ld` prefix, and no `cannot open`, because the value is refused before any input is opened); each pins T-FX2-1 whole after its prefix, with `--implicit-check-not` for `LLVM ERROR` and `PLEASE submit`, and, unlike the named-diagnostic cases of "Adding a test", runs with no `msil-prog-pipeline=` guard, because both tools parse the option before they read any input, so both pipelines give the same text; the last `REDEFINE:` of `%{msil_copts}`, before the second of those runs, gives it `-mllvm -msil-memset-guard-bits=4` back, which `update-expected.py` reads for the native oracle) and `memset-4g` (a run-time length of 2^32 + 4,103 bytes, read from a `volatile` object, at a 1-aligned address of a `calloc` buffer: before FX-2 it filled 4,103 bytes, and now the loop fills one 2 GiB block and the last `initblk` the remaining 2^31 + 4,103 bytes; then the constant length 2^32 + 5 at the same address with another fill byte, which keeps the constant split; after each fill it counts the bad bytes region by region, eight at a time where the address is aligned: the guard bytes before, the filled bytes, the first fill's bytes beyond the second and the guard bytes after; a failed `calloc` prints its own line and exits 1; `REDEFINE: %{msil_limits} = --timeout 30 --mem-limit-mb 6144` for its buffer of 4 GiB and 4,231 bytes, "Adding a test"). Both expected files come from the DLL C runtime oracle, and E7h prints the same transcripts. A runtime that fails `memset-4g` while the native oracle passes is reported to the user before anything else changes (plan FX-2, 'Stop and report, the 2 GiB block'). The directory runs in `p3-full` and `wsl-p3`, and FX-2's gate also runs it under `msil_pipeline=lto` on Windows and, through WSL, on `x86_64-unknown-linux-gnu-msil`, through objects at `-O0` to `-O3` on .NET 10, with `DOTNET_TieredCompilation=0` and on the .NET Framework, and on .NET 8; neither test has an equivalence skip line |
| `08-atomics/` | M24 | D36's compiler barrier at run time (`barrier-spin`, `REQUIRES: msil-csc`): the two spin loops of a `-shared` library on a plain `int`, one with an empty `asm` memory clobber and one with `__atomic_signal_fence`, end when a C# thread of a host that `%msil_csc` compiles sets the flag (no C function reaches native code before M28, so the threads are C#'s), at `-O0` and `-O2`, on the leg's runtime, on each `msil_also_run` runtime (`%{msil_also_run_check}`) and, on Windows triples, on the .NET Framework; it FileChecks `spin() = 1`, `spin_signal_fence() = 1` and `[exit 0]` and has no `.expected` file. With the tools before M24 both loops gave up; M30 adds the atomics |
| `09-threads/` | FX-1 | the spilled-data race of `-shared` libraries (plan section 6, FX-1; Status.md section 2, "The fix steps and the temporary warning after R-a (FX-1 to FX-4)"): `spill-race` (`REQUIRES: msil-csc`), in `08-atomics/barrier-spin.test`'s form. Its library, the split-file part `spill.c`, has 64 `static volatile int` variables `v00` to `v63`, each with its own value (1000 + i), and three exports in the export class `Race.Native`: `sum_all`, which comes first and reads all 64 in order, so that none is dropped and the link sees `v00` first and `v63` last, `read_data`, which reads `v00`, and `read_spilled`, which reads `v63`; it is built at `-O0` and `-O2` (`-flto` under the `lto` pipeline) with `-shared -Wl,--export-class=Race.Native -Wl,--msil-type-member-limit=8`, verified and, with jitall, force-JITted. Before any run, `place.py` prints from `%msil_canon`'s listing of each library the class that holds the address fields of `v00` and `v63`, and FileCheck (`PLACE`) requires `'<msil>Data'` for `v00` and a `'<msil>Spill<N>'` class for `v63`, so that a change of placement fails the test instead of leaving it without a race, and in the same listing FileCheck (`TOUCH`) requires the library's `<Module>::.cctor` to start with the touch, `.maxstack 1`, `L0: ldsfld native int '<msil>Data'::'<msil>data'` and `L1: pop` (no M3 leg is portable, so no guard comes before it), so that a library that the clang driver or, under the `lto` pipeline, `msil-ld`'s LTO link writes without the touch fails the test every time. The host, `host.cs`, which `%msil_csc` compiles with the library inside it through `embed.py`, as for `barrier-spin`, runs 64 rounds: each loads a fresh copy with `Assembly.Load(byte[])` (a copy that an earlier round loaded stops the host with a line of its own and status 3), takes the `MethodInfo`s of `read_data` and `read_spilled`, which runs no module initializer of the copy, and starts two threads that wait at one `Barrier`; released, the thread of `read_spilled` first calls `Thread.SpinWait(1000 * r)` in round r, so that the rounds move the moment at which the two first uses meet, and each thread then makes its delegate, calls its function and stores the result, or a mark when the call throws. Only the main thread prints, after the last round, `spill race: 64 rounds, <n> wrong`, and the host exits 0 when n is 0, else 3. The host runs, when the library is bound to no reference pack or to the .NET Framework's or .NET 8's (features `msil-ref=none`, `net48` and `net8`), on the leg's runtime and on each `msil_also_run` runtime (`%{msil_also_run_check}`), and on Windows triples with the library bound to mscorlib also as a `net48` build on the .NET Framework; FileCheck requires `spill race: 64 rounds, 0 wrong` and `[exit 0]`, and there is no `.expected` file (a C# host has no native oracle, plan 5.17.4), so `update-expected.py` skips the test. A C program, the split-file part `main.c`, compiled as `spill.c` is and linked against each library with no member limit, calls `read_spilled`, `read_data` and `sum_all`, in that order, and exits 11, 12 or 13 when a value is not 1063, 1000 or 66016; it is verified and, with jitall, force-JITted with the library as a dependency (`--dep`), FileCheck (`INIT`) requires in its `%msil_canon` listing that its `<Module>::.cctor` hold the `ldtoken` of `[spill]Race.Native`, whose resolution runs the library's module initializer, and with it the touch and phase 1, before `main` (plan 5.9.10), and it runs (`PROG`: `[exit 0]`) on the leg's runtime in every reference mode (it needs no csc, but the test as a whole requires `msil-csc`) and, on Windows triples with the library bound to mscorlib, on the .NET Framework, but not on the `msil_also_run` runtimes, because `%{msil_also_run_check}` force-JITs and runs its image without the library and checks the transcript with the host's prefix. It keeps plan 5.17.13's thread rules 1-3 and 5; rule 4 cannot hold, because without FX-1's touch a run fails only when the two first uses meet inside a spill class's type initializer (the header gives the failure rates measured without the touch), so the `TOUCH` check of each library's listing, `lld/test/MSIL/shared-data-class.test`'s listings and `CLITrailerTest`'s cases are the checks that fail every time the touch is missing. The threads are C#'s because C's own thread functions are link errors until M28, which adds the C thread tests, as M30 adds the atomics and M31 TLS. The directory runs in `p3-full` and `wsl-p3`, and FX-1's gate also runs it on .NET 8 and under `msil_pipeline=lto` on Windows and, through WSL, on `x86_64-unknown-linux-gnu-msil`; `spill-race` has no equivalence skip line |
| `10-hosted/` | M24 | the real headers with the C library functions that bind natively today: `puts` (`puts.c`, the one `%{msil_c}` test, also `main`'s implicit `return 0`), `fputs`, `fputc` and `putc` to `stdout` and `stderr` (`fputs`, whose stderr lines a FileCheck reads through `msil-run.py --stderr-out`), the standard streams as glibc's data imports and as the UCRT's `__acrt_iob_func` calls (`stdio-streams`), `errno` after `strtoll`, `strtoull`, `fopen` and `remove` (`errno`), `getenv`, `setenv` or `_putenv_s` and `unsetenv` (`getenv`), `gmtime`, `strftime`, `time` and `difftime` of fixed times (`time`) and `FILE *` I/O in the private run directory (`file-io`). Since M26 the `printf` family (glibc's through its `va_list` variants on the Linux triple, the UCRT's inline functions on windows-msvc): `printf` (conversions, flags, widths, precisions, length modifiers, `*` arguments, many arguments and the result), `fprintf` (`fprintf` and `vfprintf` to `stdout`, to a file read back with `fgets`, and through the program's own variadic wrapper with a `va_copy`) and `sprintf` (`sprintf`, `snprintf` with truncation and `snprintf(NULL, 0, ...)`, `vsprintf`, `vsnprintf`, and the strings read back with `sscanf`) |

`M3/` has 91 tests: three C programs and 88 `.test` files. Their transcripts are
the same on Windows and under E7h except those of `03-helpers/powi`,
`05-variadics/natives`, `05-variadics/ucrt-noinc` and
`05-variadics/ucrt-rounding` and `07-sjlj/sjlj-semantics`, which have a
`.linux.expected` file (`07-sjlj/sigsetjmp-mask` and
`13-managed-calls/ctor-argc` run on the Linux triple only, so their `.expected`
files are E7h's transcripts, and `05-variadics/msvcrt-ldfmt` and
`13-managed-calls/exported` run on the Windows triple only); `archive-contents`,
`longdouble-coverage`,
`05-variadics/native-errors`, `08-atomics/barrier-spin`,
`09-threads/spill-race`, and
`13-managed-calls/`'s `text-stubs`, `static-same-file-name`, `mixed-link`,
`text-checks`, `text-value-type-as-reference`, `text-reference-type-as-value`,
`text-enum-param` and `text-enum-result` have no `.expected` file.
`13-managed-calls/` has no `.linux.expected` file:
`wide-strings` prints the same lines on both OSes although `wchar_t` differs.
Neither has `14-references/`, whose eighteen tests all have hand-written
expected files that hold for both OSes.

Every directory of `M3/` is hosted (plan 5.17.3): `M3/lit.local.cfg` ends
with the marker line

```text
config.msil_enable_hosted(config)
```

which `lit.cfg.py` defines and which `update-expected.py` looks for, as
that exact line, in the `lit.local.cfg` of a test's directory or of a
directory above it (`msil/utils/ci/gate-select.py harness` counts every
`lit.local.cfg` under `msil/test` as a harness file, so adding the line
selects gate step G3c). On the calling directory's configuration it sets
`%{msil_cflags}` to
`-std=gnu17 -Werror=return-type -I msil/test/Inputs %{msil_hosted_cflags}`
(no `-ffreestanding`: the tests include the real headers, `main` gets its
implicit `return 0`, and `msil_test.h` stays usable) and
`%{msil_oracle_flags}` to `--hosted`, the hosted native oracle ("What
runs"), and it makes the directory UNSUPPORTED without the feature
`msil-hosted`, or on a Linux triple under the WSL runner (whose native
oracle is E7) without `msil-linux-hosted-oracle` when
`msil_native_oracle=required` (each a configuration error under
`msil_require_hosted=1`); under a native oracle that is not required, such
a directory only loses the native oracle, with a note. A directory that is
UNSUPPORTED already gets only the substitutions, so `M3/lit.local.cfg`
checks the execution harness and
`msil-ld` first (UNSUPPORTED without them, a configuration error under
`msil_require_link=1`, as in `M2/`). A hosted directory elsewhere calls the
same line last in its own `lit.local.cfg`; `harness/hosted-mode.test` pins
what it does.

The rules of every `M3/` test (plan 5.17.13, also in the comment of
`M3/lit.local.cfg`; plan 5.5 holds otherwise): a split-file `.test` with
`%{msil_prog}`, or a single `.c` with `%{msil_c}` only when the program
calls no native function outside D14's standalone import table (`puts`,
`putchar` and the C math functions) and no helper-archive member, because
under `msil_equiv=1` (`p3-full`) a `%{msil_c}` test also builds O3's and
O6's standalone `-S` reference, which refuses any other native call; real
headers are expected; UB-free, with the same output at every level; exit
statuses 0..255 (D37); `.expected` from the Windows DLL C runtime oracle
and `.linux.expected` from E7h where it differs, with
`%{msil_expected_rule}` only where plan 5.17.4 allows it ("Adding a
test"); `-O0` and `-O2` on both triples, unless the test `REQUIRES:` one
triple with a comment; threads never print, results depend on the input
only and spins are bounded (`exit(3)`); `abort` on Linux only; never
XFAIL: a test of a feature that a later milestone implements pins today's
compile or link error, or its loud run-time failure. A test may use a
capability only from the milestone that provides it (plan 5.17.13's
table): in M24 the real headers with the functions that bind natively
today; `_Complex` multiplication and division, `_Float16` arithmetic and
`__bf16` arguments from M25; the `printf` and `scanf` families, every other
native variadic call, variadic definitions, VLAs and `alloca` outside loops
from M26; `setjmp` and `longjmp` from M27; C functions passed to native code
and threads with mutexes from M28; `atexit`, destructors and output after
`main` returns from M29; atomics of every size from M30; `thread_local`
from M31.

`Portable/` (P-1a; plan 5.18.10 PX3, PX4) holds the execution tests of the
portable triple `msil64-unknown-dotnet`, one directory per portable step:
`00-freestanding/` (P-1a; since FX-2 also the portable copy of
`M3/15-memory/memset-loop.test`), then P-1b's `01-libc/` and `90-loud/`, MC-1's
`02-managed-calls/` and `03-sjlj/`, R-a's `08-references/`, and P-2's
directories as they appear.
`Portable/lit.local.cfg` makes every test UNSUPPORTED unless lit's triple is
the portable one (feature `msil-triple-portable`), so the host legs that
take `msil/test` whole (`net8`, `lto`, `p3-full`, `wsl-p3`; `net-core` also
filters out `Portable/`) neither run nor count them. Under the portable
triple each test needs the execution harness, `msil-ld`, `llvm-ar`, the
portable toolchain (feature `msil-portable`) and its helper archive
(feature `msil-portable-builtins`); a missing part makes the tests
UNSUPPORTED, or, under `msil_require_portable=1`, `msil_require_link=1` or
`msil_require_exec=1` (the portable legs and the gate steps pass them), a
configuration error that names it. `00-freestanding/lit.local.cfg` puts
`%{msil_portable_cflags}` (`-nolibc -ffreestanding`) at the front of
`%{msil_ldflags}`, so every link of the directory, the program's, the
`-shared` libraries of `%{msil_shlibs}` and the links a test runs itself,
drops `-lc` and keeps the helper archive `clang_rt.builtins`.

Since P-1b, `01-libc/` and `90-loud/` use the C library, since MC-1
`02-managed-calls/` and `03-sjlj/` too, and since R-a `08-references/`,
whose `lit.local.cfg` is `02-managed-calls/`'s: each directory's
`lit.local.cfg` puts `%{msil_portable_libc_cflags}` (`--sysroot="<the
portable sysroot>"`, lit's `msil_portable_sysroot`, by default the build's
`lib/clang-runtimes/msil64-unknown-dotnet`, which
`msil/utils/build/build-libc.py` fills) at the front of `%{msil_cflags}`
(`01-libc/`, `02-managed-calls/`, `03-sjlj/` and `08-references/` put it at the end instead and drop `-ffreestanding`: their programs are hosted C) and at the front of
`%{msil_ldflags}`, so the programs include
the sysroot's generated headers and every link takes `c.dll` through the
driver's default `-lc`. Without the feature `msil-portable-sysroot` (the
sysroot holds `include/stdio.h` and `lib/msil64-unknown-dotnet/c.dll` and
`libm.a`) both directories are UNSUPPORTED, and under
`msil_require_portable=1`, `msil_require_link=1` or `msil_require_exec=1`
that is a configuration error naming `build-libc.py`. `01-libc/`
(and MC-1's two directories and R-a's)
sets `%{msil_deps}` to the sysroot's `c.dll`, so every run copies it
beside the image (deploying `c.dll` is the user's job, plan 5.19.7, so the
harness does it), and defines `%{libc_sysroot}`, `%{libc_libdir}`
(`<sysroot>/lib/msil64-unknown-dotnet`) and `%{libc_dll}`. `90-loud/`
defines `%{msil_portable_libc_archive}` and
`%{msil_portable_libc_archive_dir}`, the build tree's intermediate
`<build>/runtimes/msil64-unknown-dotnet/libc/lib/libc.a` (found from the
sysroot three directories up, or `--param
msil_portable_libc_archive=PATH`), and the feature
`msil-portable-libc-archive` (a missing archive is a configuration error
under the same three parameters). `01-libc/` finds the same archive the same way for `fnptr-identity`'s private C library and defines `%{msil_portable_libc_archive}` and the feature too (a missing archive makes those RUN lines UNSUPPORTED, and is a configuration error under the same three parameters). In both directories the tests that link `c.dll` are UNSUPPORTED
under `msil-link-output=il`, because `--lto-emit-asm` cannot import an
assembly.

| Directory | Since | Covers |
|---|---|---|
| `01-libc/` | P-1b | eighteen tests of the C library `c.dll` (plan 5.19.15), fourteen of them self-checking `%{msil_prog}` programs against the installed sysroot, one image per test and level on every runtime of the leg: `strto` (`strtod` with its end pointer, `strtof`, `strtold`, `strtol`, `strtoull`, `strtoimax`, the `ato*` functions, `ERANGE` on overflow and errno untouched by a successful conversion), `errno-xasm` (errno set in `c.dll`, in the program and in a second `-shared` assembly, read by the others: one cell), `qsort-calli` (`qsort`, `qsort_r`, `bsearch`, `lfind` and `lsearch` calling program comparators, and a comparator from a `-shared` library), `fnptr-identity` (`&strlen` equal in two translation units, in data of the program and of a library, and in that library's code, and equal to the addresses that `c.dll` itself takes in its code, its initialized data and a late function, through a private `c.dll` linked from the build tree's `libc.a` with a probe object when the feature `msil-portable-libc-archive` is present), `math-bits` (seventeen correctly rounded functions against fixed bit patterns, the exact functions, `math_errhandling == MATH_ERRNO`, `ERANGE`/`EDOM` from `log`, and two errno deviations from C17 inherited from upstream llvm-libc, pinned as built: `sqrt` and `sqrtf` of a negative argument return NaN and leave errno unchanged, and `pow(0, y<0)` sets `EDOM` instead of `ERANGE`), `snprintf` (P-0's formats, truncation, flags, widths, precisions, length modifiers, rounding, infinities and NaNs, `%a`, `%m`, `%#m`, `%n`, `%lc`, `%ls`, a `va_list` handed to `vsnprintf`), `snprintf-xasm` (variadic calls from a `-shared` library into `c.dll`), `string` (the string and strings families, `-fno-builtin`), `ctype-wchar` (all 256 bytes and `EOF` in the C locale, `WEOF` from `btowc(EOF)` and `wctob(WEOF)`, the wide classes and string functions, the multibyte round trip), `strerror` (each of the 80 numbers of plan 5.19.5 through `strerror`, `strerror_r`, `%m` and `%#m`, from llvm-libc's message tables), `datamodel-headers` (`_Static_assert`s on every errno number, among them `EOVERFLOW` 35, `EDEADLK` 75 and `ENOSYS` 38, `WEOF` and `wint_t`, the layouts of `struct tm`, `jmp_buf`, `mbstate_t`, `struct lconv`, `div_t` and its siblings, `struct timespec`, `FILE` incomplete, and `gmtime`'s `tm_gmtoff` and `tm_zone`), `libm-empty` (`-lm` against the empty `libm.a`, the math from `c.dll`), `probe-run` (P-0's `run/prog.c` re-run on msil64, and `div`, `ldiv`, `lldiv`, `imaxdiv` and `localeconv` through the portable ABI) and `families` (stdbit, complex by value across the boundary, the integer stdlib and inttypes functions, `a64l`, `strfromd`, `memalignment`, the `_l` functions, a `uselocale` round trip, `insque`, `remque`, `tfind`, `twalk`, `asctime`); and four that run no program: `absent` (nine cases, through `%{msil_prog_fail_O0}`, `%{msil_prog_fail_O2}` and `-fsyntax-only` compiles: (1) `malloc`, `exit`, `printf`, `rand`, `localtime`, `fetestexcept`, `strsignal` and the upstream stubs `swprintf` and `strptime` through the program's own prototypes, each an undefined symbol with N6's line naming `c.dll`; (2) the same names but `fetestexcept` through the headers, each an undeclared function in C; (3) the objects the headers declare but `c.dll` does not define (`stdin`, `stdout`, `stderr`, `daylight`, `timezone`, `tzname`, `program_invocation_name`, `program_invocation_short_name`), each an undefined symbol at link with no class line; (4) `malloc` through `<stdlib.h>` in C++17, an undeclared identifier; (5) `assert` with `NDEBUG` unset, whose `__assert_fail` fails at link with N6's line; (6) `<fenv.h>` not installed; (7) `iscanonical`, `issignaling` and `l64a` through the program's own prototypes, undefined symbols with no class line; (8) the same through the headers: `iscanonical` and `issignaling` expand to undeclared functions, `l64a` is undeclared in C17 and C23; (9) the missing C17 7.12.14 comparison macros, `isless` and `isunordered` undeclared functions in C17), `cdll-shape` (`c.dll` itself through `%msil_verify` and `%msil_jitall`, and its `llvm-cil-dump` listing: assembly `c` 1.0.0.0, only `mscorlib`, no `ImplMap` or `ModuleRef`, the export class `c`, no absent function and no OS stub), `header-decls` (every name of `msil/lib/libc/msil64-unknown-dotnet.exports` but `__llvm_libc_errno` declared by the installed headers: one translation unit that includes every top-level header and takes each name's address compiles as C17, C23 and C++17, and the same unit with `l64a` added fails naming it) and `other-targets` (P-1b's hooks in llvm-libc's public headers stay invisible to other targets: compiled from the repository's `libc/include` for `x86_64-unknown-none` and `riscv32-unknown-elf`, `struct tm` without `tm_gmtoff` or `tm_zone`, `math_errhandling` `MATH_ERRNO \| MATH_ERREXCEPT`, `MB_CUR_MAX` 1, the 36 original generic errno numbers unchanged and the appended POSIX names present; on `powerpc-unknown-elf` `fenv_t.h` and `__jmp_buf.h` still reach their `#error`; no sysroot needed). The expected constants come from C17, C23 and POSIX, llvm-libc's tables or a correctly rounded reference (mpmath), each named in a comment, never from a run |
| `02-managed-calls/` | MC-1 | five tests of managed calls (plan 5.20.11 MT3) with no reference, so every member they name is a built-in table entry. Four are `%{msil_prog}` programs against `c.dll`: `strings` (UTF-8, 32-bit `wchar_t`, `char32_t` and `char16_t` strings through `Marshal::StringToHGlobalUni(string)`, self-checking, `[exit 0]`), `handles` (`EntryPointNotFoundException`'s constructor, M27's `Exception::get_HResult` through a `this-obj` handle, `GCHandle::Free` once, then a handle of the wrong type that fails `castclass`: a loud failure ending in `[unhandled exception: System.InvalidCastException]`), `catch-map` (invalid UTF-8 and UTF-32 arguments mapped through `DecoderFallbackException` to `c.dll`'s `EILSEQ`, 84, then the same call without `msil_catch`: a loud failure ending in `[unhandled exception: System.Text.DecoderFallbackException]`) and `ctor` (an external and a `static` constructor managed call of `Interlocked::MemoryBarrier()` beside a C constructor whose flag `main` checks, self-checking, `[exit 0]`; `REQUIRES: msil-cil-dump`: the listing of the `-O2` object pins each forwarder, a call of its stub and `ret`). `mixed-link` has RUN lines of its own and no expected file: one `constructor(300)` managed call declared by a CIL object and a bitcode file, linked with `-nolibc` and no diagnostic, whose image keeps one forwarder and one call of it (`REQUIRES: msil-cil-dump`), and whose run checks that the forwarder and both units' stubs ran. They run only in the post-commit `Portable` legs (brief Q11 (a)) |
| `03-sjlj/` | MC-1 | the first portable `setjmp`/`longjmp` execution tests (P-1r R1, plan 5.15.4), self-checking `%{msil_prog}` programs over the sysroot's `<setjmp.h>` (the opaque 200-byte `jmp_buf`): `sjlj-self` (within one assembly: across translation units, through managed function pointers, through a copied buffer, two sites in one function, a site in a loop, `sigsetjmp(b, 0)`), `sjlj-xasm` (between a program and a `-shared` library, both ways; `UNSUPPORTED: msil-link-output=il`) and `sigsetjmp-mask` (a constant and a variable nonzero mask fail to link with `msil-ld`'s undefined-symbol report for `sigprocmask` and N6's line, FileChecked, and mask 0 links and runs). Every expected file is `[exit 0]`; post-commit `Portable` legs only |
| `08-references/` | R-a | three self-checking `%{msil_prog}` programs of real .NET references (plan 5.21.14 RV28) against `c.dll`, with no reference, so every member and class they name is a built-in table entry, as in `M3/14-references/`, which has the members that need references: `identity-null` (NULL at every declaration, also after a loop's last iteration set it, the 'pick' shape, the null pointer constants, identity through `==` and `!=`, a class against Object, the truth tests, `?:`, GNU `r ?: s` and the conversion to Object; `[exit 0]`), `string-table` (`Encoding::GetString` on throwing UTF-8 and UTF-32 encoders, the latter on 32-bit `wchar_t` text, through a `this-ref` Encoding reference that a checked cast makes, `Marshal::StringToHGlobalUni` compared with `c.dll`'s `memcmp`, `String::.ctor(char*)`, equal texts as different objects, a NULL `String ^`, and a `String ^` beside MC-1's UTF-8 C string for a constructor's `string` parameter; `[exit 0]`) and `casts` (casts up, down, to Object and to the own class keep identity, a cast of NULL is NULL, Object references cast to `string[]` and `uint8[]` and the two spellings of `string[]` as one type, an unused cast that succeeds, then an Object reference that holds a `UTF8Encoding` cast to `String`: a loud failure ending in `[unhandled exception: System.InvalidCastException]`, whose failed checks would end the program before it). Each says `UNSUPPORTED: msil-link-output=il`, since `--lto-emit-asm` cannot import `c.dll`. They run only in the post-commit `Portable` legs (brief Q11 (a), as plan 5.21.14 reads it for R-a) |
| `90-loud/` | P-1b | five `%{msil_prog_fail_O0}` tests of the portable link errors that stay until P-3, each line pinned whole with FileCheck (`{{^}}` and `{{$}}`, only paths and the referencing object as wildcards) and `--implicit-check-not` for `LLVM ERROR`, `PLEASE submit` and any other `msil-ld: error`: `static` (`-static` is T-P9, with no `msil-ld` run; `-Wl,-Bstatic -lc` and `-l:libc.a` find no `libc.a` in the sysroot), `libc-static` (T-P11 for the build tree's `libc.a` by path and through `-L`, for a member without state, one with a static of its own and the errno provider, against a positive control that links `c.dll`), `atomic-generic` (N2's portable line for a generic and an aligned 16-byte `__atomic_load` and a 24-byte `_Atomic` load), `pthread-create` (N6 naming `c.dll` for `pthread_create` and `thrd_create`; `<pthread.h>` not found) and `native-so` (T-P4 for an ELF `.so` that `ld.lld` writes, by path and as `-l:libnative.so`, and a plain `unable to find library -lnative` for `-lnative`; `REQUIRES: msil-ld-lld`). They run no program, so they have no expected files |
| `00-freestanding/` | P-1a | fourteen self-checking `%{msil_prog}` programs without a C library, compiled with `-ffreestanding` and linked with `-nolibc`: `datamodel` (plan 5.18.2 PC2's sizes, alignments, signedness, spellings and limits and 5.18.3's predefines, `int` `wint_t`, signed `char`, `max_align_t` 8 and the absent host macros, as `_Static_assert`s and again at run time), `int64-arith` (the guard recon's `wide.c` multiply and plan D2's `native int` shapes), `int128` (inline division, shifts, conversions, `__int128` parameters, results, globals and members), `bitint-wide` (`_BitInt(200)` and `unsigned _BitInt(129)` multiply, divide and remainder, expanded inline without a helper, as parameters and results of `noinline` functions, as initialized globals, through a function pointer, and read with `va_arg` from the `MSILPortable` indirect slots), `float-bits` (bit casts, signed zeros, infinities, NaNs, subnormals, `fabs`, `copysign`, conversions and correctly rounded arithmetic), `varargs` (variadic definitions and calls through the `MSILPortable` slots: every promoted type, `__int128` in 16-aligned slots, `long double`, structures by value as pointers, `va_copy`, a `va_list` handed on, a call through a pointer), `fnptr-calli` (managed function pointers: `calli` through locals, tables and structure fields, and the identity of `&f` within a file, across files and across a `-shared` library and its program, both ways), `shared-pair` (a `-shared` library that exports a hidden function only through `--export`, and its program, both guarded; with `llvm-cil-dump`, the guard first in each `<Module>::.cctor`, and the program's link without `--export` failing with `undefined symbol: sp_hidden`), `ctors-order` (`__attribute__((constructor))` entries with and without priorities and `.init_array` and `.init_array.N` slots in three objects, sorted stably by priority), `startstop` (`__start_`/`__stop_` of sections filled by two objects), `helpers` (the portable helper archive: `_Float16` conversions and arithmetic, `__muldc3`, `__divdc3`, `__mulsc3`, `__divsc3`, `__powidf2`, `__powisf2`, the `-ftrapv` helpers and `int_util.c`, with a FileCheck of the linked members), `cxx-freestanding` (C++17 sources without exceptions or RTTI, through a redefined `%{msil_cflags}`, and no C++ runtime: a global object with a non-trivial constructor and a trivial destructor initialized dynamically in the module initializer after the guard and the image relocations, a class template and a function template instantiated for several types, a virtual call through a base pointer across two translation units, and an `extern "C"` `main`), `guard-x86` (`REQUIRES: msil-dotnet-x86`: the `-O2` image of `wide.c` exits 0 on the leg's 64-bit runtime, then fails under the 32-bit .NET 8 and .NET 10 hosts and, as a `%msil_set_32bitreq` copy, on a .NET Framework direct start, each with an unhandled `TypeInitializationException` or `PlatformNotSupportedException` and stderr holding only T-P10's width message, never the byte-order one) and, since FX-2, `memset-loop` (the portable copy of `M3/15-memory/memset-loop.test`: the same lengths and offsets around guard bytes, filled through `__builtin_memset` and `__builtin_bzero` only, because a plain `memset` call needs the C library, which the directory does not link, and under `-ffreestanding` a zeroing loop stays a loop of stores; `-msil-memset-guard-bits=4` in `%{msil_copts}` and, for an LTO link's code generation, in `%{msil_libs}`, so the guarded loop runs at small lengths; the exit status has one bit per failed group: bits 0-2 a wrong byte inside a `__builtin_memset` fill of 0-15, of 16-200 and of 255 or more bytes, bits 3-5 the same for `__builtin_bzero`, bit 6 a guard byte changed before a fill and bit 7 one after it; the `-O2` image's listing is checked as in `M3/15-memory/memset-loop.test`, for the option's 8-byte loop block (`ldc.i4.8`, `unaligned. 1` and `initblk`) once for each builtin, two in all, and for no default guard). `helpers`, `fnptr-calli` and `shared-pair` say `UNSUPPORTED: msil-link-output=il` |

Every `Portable/` test follows these rules (plan 5.18.10 PX2 and plan 5.17.4's
portable allowance, also in the comment of `Portable/lit.local.cfg`): a
portable program has no native oracle and no output channel before P-2, so
it checks itself (each failed group of checks sets one bit of the exit
status, D37) and its expected file is hand-written, `[exit 0]`, under
`REDEFINE: %{msil_expected_rule} = windows,linux: portable: no stdout before
P-2; the program checks itself` ("Adding a test" lists the uses); UB-free
C, with the same status at every level; one image per test and level runs on
every runtime of the leg; never XFAIL. `gate-select.py expected-dirs`
leaves out `Portable/` (its `SKIPPED_DIRS`), so no gate's
`update-expected.py --check` step runs a native oracle over it, and
`msil-prog.py --mode native` and `update-expected.py` refuse a portable
triple loudly. From P-2 the oracle is a host-native transcript of the same
program, and the allowance ends for new tests.

`Programs/` (M23) is the Phase 2 exit corpus (plan 5.12.9). Its sources are
third-party code that the repository never holds: each test builds from the
trees that `msil/utils/corpus/fetch.py` put into the cache (`%{msil_corpus}`,
"Parameters and features" below), and its `lit.local.cfg` sets
`config.suffixes = [".test"]`, so the drivers, support files and shims are no
tests.

| Directory | Covers |
|---|---|
| `support/` | the support archive of every program (`sup_arena.c`, `sup_malloc.c`, `sup_memcmp.c`, `sup_memcpy.c`, `sup_memset.c`, `sup_strlen.c`, `sup_out.c`, with `sup.h` and `gen.h`): an arena allocator, the C library functions that a freestanding MSIL build lacks (defined only under `__MSIL__`; the native build uses the C library's) and output through `puts` |
| `shim/` | `assert.h`, `math.h`, `stdio.h`, `stdlib.h` and `string.h`, which both builds use instead of a C library's headers (`-isystem`) |
| `zlib/`, `tinf/`, `monocypher/`, `coremark/`, `lz4/`, `blake2/`, `tweetnacl/`, `kissfft/`, `jsmn/` | one program each: its driver(s) (CoreMark also `core_portme.{h,c}`), `<name>.test` and `<name>.expected`. The test `REQUIRES: msil-corpus-<name>` (tinf also `msil-corpus-zlib`), `REDEFINE`s `%{msil_srcs}` (the drivers), `%{msil_archives}` (one archive per library of the program, from `%{msil_corpus}/<name>-<ref>/...`, and `sup` from `support/`) and `%{msil_copts}` (the include directories, the program's defines, `-Werror=implicit-function-declaration -w`), and runs `%{msil_prog}`. Every path is written `%S/../<dir>/...`, so `det/` can repeat the lines verbatim. The drivers return their error count, clamped to 255 (jsmn's has no self-check and returns 0), so every transcript ends `[exit 0]`; there is no `.linux.expected` file, because the Windows and E7 oracles agree |
| `zlib-full/` | M26 (plan 5.17.15): zlib 1.3.2 in full as a hosted program, the first of the Phase 3 exit corpus. Its `lit.local.cfg` ends with `config.msil_enable_hosted(config)`, so the tests use the triple's real headers and C library instead of `shim/` and `support/` and the hosted native oracle. `libz.a` holds all 15 library files from `%{msil_corpus}/zlib-1.3.2` (gzip file I/O, `compress`, `uncompress` and the variadic `gzprintf` included), with the hosted-libc recon's flags per triple; `example.test` runs zlib's `test/example.c` through `%{msil_prog}` (`example.expected` and `example.linux.expected`, because `zlibCompileFlags()` prints the type sizes); `fortify.test` (Linux triple) adds glibc's `-D_FORTIFY_SOURCE=2`, whose `printf` family are variadic definitions in the header, and since M27 checks under `%if msil-cil-dump` that the `-O2` image has the P/Invokes of `__vprintf_chk`, `__vfprintf_chk` and `__vsnprintf_chk`, so the fortified header path cannot drop out unnoticed; `minigzip.test` runs `test/minigzip.c` at `-O0` and `-O2` on a 2 MiB input that `minigzip-data.py` generates into `%t` (its SHA-256 pinned), compares the gzip stream with the hosted native build's byte for byte, decompresses the native stream back to the input, and repeats both on the .NET Framework and on each runtime of the leg's `msil_also_run` (`%{minigzip_also_run_<L>}` of `zlib-full/lit.local.cfg`, built from `config.msil_also_run_cmds` of `msil/test/lit.cfg.py`); no binary data goes through a transcript. `contrib/` (M27, hosted by its own `lit.local.cfg`) builds zlib's `contrib/puff/puff.c` and `contrib/blast/blast.c` unmodified into archives, each with a driver, and compares their transcripts with the hosted native build's (one `.expected` for both OSes): `puff.test` (`puff_main.c` runs `puff()` as `pufftest.c` does on the 19 streams of `contrib/puff/Makefile`'s `cov` target, on `zeros.raw` from the corpus cache through `%{msil_run_opts}` and `%{msil_run_args}`, and on streams it builds: stored and fixed-Huffman blocks with literals and matches, stored blocks only, a match before the start of the output, and every proper prefix of them, which runs out of input) and `blast.test` (`blast_main.c` runs `blast()` on the example of `blast.c`'s header comment whole, in 1-byte chunks, through `left`/`in`, with trailing input and cut after each of its first 7 bytes, on two rejected headers, with an output function that fails and on 24 pseudo-random streams); running out of input is each library's `longjmp` to its `setjmp`. All five `REQUIRES: msil-corpus-zlib` |
| `lua/` | M27 (plan 5.17.15): Lua 5.4.9 as a hosted program (`config.msil_enable_hosted(config)`), the 32 core and library files of `%{msil_corpus}/lua-5.4.9/src` unmodified in `liblua.a`, with `-DLUA_COMPAT_5_3` and the forced-include `msil_lua_config.h`, which defines `LUA_USE_LINUX` under `__linux__`, so one `REDEFINE:` serves both triples and both builds; every Lua error and coroutine yield is a `longjmp` (`ldo.c`). `lua-embed.test` (`REQUIRES: msil-corpus-lua`, `%{msil_prog}`): `lua_embed.c` runs each script named on its command line in a fresh state, printing a failing script's error, then three chunks of its own through the C API (a top-level error under `lua_pcall` with a message handler, `luaL_error` from a C function, a coroutine that yields to C twice and fails); `prog1.lua` and `prog2.lua`, copied from the hosted-libc recon, come through `%{msil_run_opts}` (`--dep`) and `%{msil_run_args}`; the transcript is compared with native byte for byte (`lua-embed.linux.expected` differs only in the `%a` text of 1e-310). `lua-suite.test` (`REQUIRES: msil-corpus-lua, msil-corpus-lua-tests`) runs Lua's own `lua.c` with the test object `lua_nosignal.c` (`signal` and, on Linux, `sigaction` as no-ops with the headers' prototypes, until M28 lets a C function reach the C library) through Lua's test suite: explicit RUN lines build each level of the leg (the feature `lua-level=<L>`, which `lua/lit.local.cfg` sets from `msil_opt_levels`), verify, jitall, then run `-e_U=true all.lua` with `--dep-dir` of `%{msil_corpus}/lua-tests-5.4.9` on the leg's runtime, the .NET Framework and each `msil_also_run` runtime (`%{msil_also_run_check}`), each followed by a FileCheck of `final OK !!!` and `[exit 0]` (seeds and times vary, so no transcript and no native run; the native `lua.c` passes the same suite on both triples). It leaves out `-O0` on the Windows triples, where the suite's C-stack tests overflow `dotnet.exe`'s 1.5 MiB main-thread stack under `DOTNET_TieredCompilation=0` as the native `-O0` `lua.exe` overflows its 1 MiB one (the `-O0` image passes on .NET 8 and .NET 10 with tiered compilation and on the .NET Framework, whose main thread gets the image's 4 MiB reserve), and keeps the default `%{msil_limits}` (about 7 s per run on Windows, at most 12.3 s in WSL) |
| `det/` | `<name>.test` for each program: the program's `REQUIRES:` and `REDEFINE:` lines, `check-recipe.py`, which fails when they differ from the program's test (continuation lines joined as lit joins them), then `%{msil_det}`; `check-recipe.test` is its self-test. `zlib-full.test` (M26) builds `zlib-full/example.test`'s program twice and `lua.test` (M27) `lua/lua-embed.test`'s, whose run-input `REDEFINE:` lines it repeats too; since `det/` is not hosted, each sets hosted mode's `%{msil_cflags}` itself and `REQUIRES: msil-hosted`, and `check-recipe.py` accepts exactly that difference |
| `c-testsuite/` | c-testsuite's libc-free tests in a lit test format of the directory's own (`msil_ctest_format.py`, plan 5.12.9 and, since M24, 5.17.14): `libc-free.txt` lists them under the header lines `# rule:` (the recon's regular expression of C library calls) and `# count: 150`, and `libc.txt` (M26, required since: a missing file is a configuration error) the other 70 tests of the tree under the same rule and `# count: 70`. `lit.local.cfg` recomputes the lists from the cached tree and stops on a difference, a malformed line or a listed test without its `.c.expected`. Each entry is a lit test `MSIL :: Programs/c-testsuite/<name>` whose script is `ctest.template`: `%{msil_prog}` on `tests/single-exec/<name>.c` with `%{msil_cflags}` redefined to `%{msil_ctest_cflags}` (`-std=gnu17 -w`: no `-ffreestanding`, because several tests rely on `main`'s implicit `return 0`) and `%{msil_expect}` to `%t/<name>`, the expected file that the format writes from `<name>.c.expected` and `[exit 0]`. An entry is `<name>`; `<name> native <triple>  # <reason>` (on that triple the native oracle's transcript is the expected file); `<name> diag [<triple>] <text>  # M<n> <what>` (a construct that milestone `M<n>` implements: `%{msil_prog_fail_<L>}` at each level of `msil_opt_levels` into `FileCheck diag.check -DDIAG=<text>` with the `LLVM ERROR` and `PLEASE submit` implicit-check-nots, under `msil-prog-pipeline=obj` only, because an LTO link may delete the construct first); or `<name> exclude <triple> long-double\|not-portable  # <text>` (UNSUPPORTED on that triple). `<triple>` is `linux-gnu` or `windows-msvc`, and a modifier applies on that triple only. `libc.txt`'s tests run hosted, under a copy of the configuration that `config.msil_enable_hosted` makes hosted (`%{msil_cflags}` is `-std=gnu17 -w %{msil_hosted_cflags}`, `%{msil_oracle_flags}` `--hosted`), as `MSIL :: Programs/c-testsuite/libc/<name>`. M24's one `diag` entry, `00140` (a variadic definition), is a plain entry since M26, and no `diag` entry is left in `libc-free.txt`; `libc.txt`'s modifiers are `00212`, `00216` and `00218 native windows-msvc` (their `.c.expected` assumes LP64 or GCC's layouts), `00204 exclude linux-gnu long-double`, `00214 exclude windows-msvc not-portable` and `00189 diag linux-gnu` (the address of `fprintf`, called through the pointer: plan 5.15.2 rule 4's link-time error until M28's address adapter makes it a plain entry), so M26's target is 137 of its 140 (test, triple) pairs (Status.md section 1, "c-testsuite") |

`Programs/` has 248 lit tests: the nine programs, the five of `zlib-full/`
(two in `contrib/`), the two of `lua/`, the eleven `det` tests,
`det/check-recipe.test` and the 220 tests of c-testsuite (150 in
`libc-free.txt`, 70 in `libc.txt`). The corpus legs run
them (`programs`, `programs-lto`, `ctest` and `det`, and the WSL twins of
all four, `ctest-wsl` since M24; since M26 also `ctest-lto`, and the hosted
programs in `programs-hosted` and `programs-hosted-wsl`); `net8` filters
them out (`--filter-out=MSIL :: Programs/`).

`harness/` holds the self-tests of the runner, the verifier, jitall,
`update-expected.py`, `il-snapshot.py`, `%msil_canon`, the equivalence
oracles and lit's configuration: 160 tests, 87 at the top level, 16 in
`prog/`, 29 in `legs/`, 6 in `portable/`, 6 in `pipeline/`, 5 in
`pipeline-obj/` and 11 in `equiv/`.
R-a added `verify-object-locals.test` (plan 5.21.11; 5.21.14 RV28), D21 for
the object shapes of R-a that the plan's measurement (recon `references.md`,
`zinit.il`) left open, on hand-written IL in whole-program text's form
(`objlocals.il`): the D13 frame (`localloc` at entry into a `native int`
local, data stored through it) beside two `object` locals, which get NULL
first, as each reference declaration does, and one of them an object, with a
collection every 1,000th call; a managed-call stub with `msil_catch` and a
reference result (one `.try`, a filter that tests `isinst` and stores the
code, and a handler that returns `ldnull` through the `object` result local);
`ceq` on objects (`ldarg; ldarg; ceq` and `ldnull; ceq`), `beq`, `bne.un`,
`brtrue` and `brfalse` on objects, and the `brtrue` triangle of a select into
an argument and into a local; and three cast stubs, `ldarg.0; castclass
<TYPE>; ret`, through a kind-checking TypeSpec, `System.String`'s TypeRef and
the SZARRAY TypeSpec of `string[]`. `msil-verify.py` passes both passes with
the existing allow-list and no new message, jitall compiles every method, and
the module runs on the leg's runtime, with `DOTNET_TieredCompilation=0` and
on the .NET Framework 4.8 (not under WSL), with exit status 42 only when
every check holds. No method reads an `object` local before it writes it, as
R-a's IL never does: such a read need not give null on .NET 10 and .NET 11
under `DOTNET_TieredCompilation=0`, with or without a `localloc` frame
(Status.md section 5). It requires
`msil-ilverify`, `msil-peverify` and `msil-ildasm`.
M27 added `verify-eh-filter.test` and `verify-eh-filter-masked.test`, the
self-tests of D21's filter part (plan 5.17.16; "Verification policy"
below), and `run-inputs.test`. `verify-eh-filter.test` verifies
`Inputs/eh-filter.il`, an ilasm-written image with M27's whole-body `.try`
around a value-returning body that leaves once by `leave` and once by
`leave.s` for the `ldloc R; ret` tail, the fixed filter (`isinst
ExternalException`, `get_HResult` against the status argument through
`conv.i4`, then `ldind.i4` of the status block), the handler `pop; leave.s`
and the throw helper: `%msil_verify -v --keep-copy` passes both passes and
prints `1 x .try block kept`, and the neutralized copy keeps ildasm's
scoped `.try`, `filter` and handler blocks in order, with `endfilter` last
in the filter and its `ldind.i4` inside it, and no `leave.s` (both short
leaves become `leave`); the image then runs, under jitall where present,
and exits 73 because the filter catches the throw of an armed block.
`verify-eh-filter-masked.test` puts a `native int` + `int64` `add` behind
the filter's allowed `ldind.i4` inside the protected block of
`Inputs/eh-filter-masked.il`: with `--ildasm=` (no second pass) it passes,
and otherwise pass 2 names the mix (`peverify (neutralized copy): ...
[found Native Int][expected Long]`). `run-inputs.test` runs the nested
suite `Inputs/run-inputs/` (whose `lit.local.cfg` execs
`prog/lit.local.cfg`, so its tools are `prog/`'s stand-ins) with
`msil_also_run=10+tc0`: `%{msil_prog_O2}` with and without the input
`REDEFINE:` lines, `%{msil_prog_loud_O0}`, and explicit RUN lines with
`%{msil_also_run_check}` around `args-stdin.il`, a program whose exit
status is 10 times `argc` plus the digit on its stdin (9 without one); it
pins `--stdin <file>` after `--out` and before the `--` that precedes the
image in the main, also-run, native-oracle and .NET Framework runs, the
arguments `first --runner wsl` after the image, nothing between `--out`
and the image by default, and exit statuses 34 and 9 in both runs of the
explicit tests. M27 also extended `legs/lit-retry.test` (case (4): a
synthetic xunit failure whose nested lit output holds `# | # | +[timeout]`
is selected for the retry, and a nested failure that is no timeout makes
`select` exit 4) and `portable/lit-config.test` with
`Inputs/nested-portable/flags.test` (the default
`--sysroot="<build>/lib/clang-runtimes/msil64-unknown-dotnet"`, and case
(5): an explicit empty `msil_portable_sysroot` exits 2 with the fatal
`... lacks include/stdio.h, lib/msil64-unknown-dotnet/c.dll,
lib/msil64-unknown-dotnet/libm.a ...`, while a sysroot of three empty
stand-ins gives the feature `msil-portable-sysroot` and
`--sysroot="<that dir>"` with forward slashes).
P-1b added `build-libc.test` (`msil/utils/build/build-libc.py`, black-box,
building nothing: `--self-test` and the self-test lines that match plan
5.19.3 and 5.19.7, among them the export list without `errno` plus
`__llvm_libc_errno`, a stale list refused before the configure, the
configure variables, the `c.dll` link options, the empty `libm.a`, no
installed `libc.a`, the stamp's 1.0.0.0, the append-only cases, the build
lock (pinned on Windows only, the only system that has one) and
`--check-reproducible`'s refusals, each leaving everything in place (an OUT
that holds anything but the marker `.build-libc-relink` and the files the
relink writes, a `c.dll` without the marker, near-miss names such as
`c.dll.bak`, links, among them a file link named `c.dll`, links to the build
and a new directory below one, extended-length paths of the build, an
extended-length OUT with a name in its path that ends in a dot or a space
(Windows), an OUT that becomes a link during the lock wait, a mount point,
the place a link moved a build or repository directory to, and the directory
that really holds a file the relink reads or compares with, also from the
command line), the refusal of a relink that is the installed `c.dll` itself,
an earlier run's `c.dll` replaced beside the marker, a mount point that
appears in OUT after the last check stopping the run (exit 1), and
`empty_dir` removing links without what they reach; eleven usage errors,
each exit 2 with a `build-libc.py: error:` line and nothing written;
`--check` on an empty build directory, exit 1 naming `c.dll`, `libm.a`,
`include/stdio.h` and `c.dll.stamp`, with `$MSIL_BUILD_DIR` honoured, and on
a sysroot that lacks only the stamp; and `--check-reproducible` against a
stand-in build with empty tool files, exit 2 with its refusal before the
build lock for the stand-in's `lib/clang` as written, a junction or symbolic
link to it, a new directory below that link, such a link to the build, the
place such a link moved the libc tree (`runtimes/msil64-unknown-dotnet`) to,
a directory outside both that holds a stray file and one that holds only a
`c.dll` without the marker, its sentinels and those files left in place) and
`libc-exports.test` (`--check-append-only OLD NEW` on synthetic lists: equal
and appended lists pass, and a deleted middle or last name, a reordering, an
insertion, a rename and a shorter list fail with exit 1 naming the name and
`append-only`, neither file rewritten; `--check-exports` on the checked-in
list; and the checked-in list against the Goal: C identifiers and `#` lines
only, `__llvm_libc_errno` and samples of every shipped family present, and
`errno`, the `*_modular`, f16, bf16 and f128 functions, the heap, exit,
clock, environment, stdio stream, `rand`, `localtime`, fenv, signal,
`swprintf`, `strptime`, hash-table and `setjmp` names and
`__stack_chk_fail` absent, with each pattern's failure path on a synthetic
list; and the list's exact size, 530 names, with the counter checked on a synthetic list), and extended `legs/describe.test` and `legs/describe-sh.test` (the
portable legs' calls in order, `build-builtins.py --build-dir B --triple
msil64-unknown-dotnet`, then `build-libc.py --build-dir B`, then lit, both
outputs in one setup log, the row `setup failed: build-libc.py (exit 1;
<log>)` for a planted failure with no lit run, the real `build-libc.py` on
the stand-in build exiting 2 with nothing written, and a builtins failure
stopping before `build-libc.py`) and `legs/portable-tag.test` and
`legs/portable-tag-sh.test` (their passing rows set the libc stand-in
too). `legs/Inputs/ci-legs.py`'s stand-in Python plays `build-libc.py`
through `MSIL_FAKE_LIBC=ok|fail|real` (`real` runs the script, and only with
`--build-dir`); unset, it refuses with exit 2, so no test can start a real
llvm-libc build in the repository's build directory.
P-1a added `portable/lit-config.test` (nested lit runs of `lit.cfg.py` on
`Inputs/nested-portable` with `msil_triple=msil64-unknown-dotnet`: the
portable substitutions and features and the absent ones, the expected-file
OS, the configuration errors of a suffixed portable triple, of
`msil_native_oracle=required`, of `msil_require_portable=1` and of
`msil_require_x86=1` (each branched on the outer run's features, the WSL
runner's x86 error included) and the native-oracle warning, and a host-triple
run of `msil/test/Portable` that reports every test UNSUPPORTED; from P-1b, `msil_require_portable=1` also needs the portable sysroot, and its error without one names `build-libc.py`),
`portable/x86-runner.test` (an ilasm-built image in the portable PE32/I386
`ILONLY` envelope: exit 4 under the 32-bit .NET 8 and .NET 10 through
`%msil_dotnet_x86 --runtime-major 8|10` against 8 in a 64-bit process, the
guard's T-P10 text under x86 and exit 42 on x64, `--set-32bitreq` giving
CorFlags 0x3 and leaving its input unchanged, the Framework start of both
copies, and the error texts; `portable/lit.local.cfg` defines
`%{portable_ilasm}`, `Inputs/pe-flags.py` prints the header fields),
`mscorlib-safe.test` (`check-mscorlib-safe.py`'s accessibility probe: a
public table passes with `System.Attribute::.ctor()` accepted, the internal
`m_ChunkChars`, the private `ExpandByABlock` and the protected
`MemberwiseClone` fail with `MemberAccessException` and `not public` on every
runtime, and on the Framework only `get_TickCount64` and `JitHelpers` fail),
`legs/portable-tag.test` and `legs/portable-tag-sh.test` (the `Portable`
tag and list rows of both scripts, the rows of `-Portable`, `-Wsl
-Portable` and `-Exit`, the setup's failure with the real `build-builtins.py`
(exit 2), its PASS and FAIL through stand-ins with the lit invocation equal
to `-Describe`'s, and planted tag faults), and extended `build-builtins.test`
(the relaxed `--triple` rule and the portable `--list` case: `int_util.c`,
the ten `-ftrapv` helpers and `extendhfsf2` present, no `msil_longdouble.c`,
no Windows, atomic, `*ti*` or hosted member, no portable line in `--all`
or the default list, `msil32` accepted, `x86_64-unknown-dotnet` and a bare
`msil64` refused), `legs/describe.test` and `describe-sh.test` (the portable
rows and planted faults), `legs/gate-select.test` (case (2f): a changed
`msil/test/Portable/00-freestanding/x.c` gives no expected directory) and
`legs/exit-matrix-legs.test` (case (4): `Get-ExpectedLegs` with `-Portable`,
`-Exit` and `-NoWsl`), `portable/clibrary-names.test`
(`msil/utils/gen-clibrary-names.py --check` of `lld/MSIL/CLibraryNames.def`,
and its stale, extra and unsorted cases on copies), `portable/update-expected.test`
(`update-expected.py` on a portable test: the `%{msil_expected_rule}` line
accepted, its absence a failure, a `-msil` suffix a usage error),
`portable/skip-lines.test` (skip lines qualified by a portable triple in
`msil-equiv.py` and `msil-prog.py`) and `portable/corpus-o1.test`
(`cli-corpus-check.py`'s O1 envelope check on a portable object and its
`32BITREQUIRED` copy); `M2/05-refs/mscorlib-safe.test` pins the built-in
table's 24 entries since P-1a's four guard rows, its 28 entries since
M27's four `setjmp` rows, and its 43 entries since MC-1's fifteen
managed-call rows (`GCHandle`, the encodings, `DecoderFallbackException`
and `String::.ctor(char*)`).
M26 added `gtest-vsenv.test` (`msil-env.ps1` under lit trusts the x64
developer environment that lit passes on and writes no
`msil-vsenv-x64.json` into a fresh `TEMP`, while the same case with every
`cl.exe` directory removed from `PATH` enters the developer shell and
writes it; Windows, in a developer environment), `linux-syntax-check.test`
(`msil/utils/ci/linux-syntax-check.py`, the `-fsyntax-only` check with
Ubuntu 24.04's clang 18 and libstdc++ 14 that the Linux CI job builds with:
a TU with a nested class held in a `std::optional` fails as CI run
41257850076 did and its fix passes; `REQUIRES: msil-linux-syntax-check`,
the toolchain fetched beforehand with `--setup-only`) and
`legs/p3-tests-stop.test` (`lit-legs.ps1` stops, starting no lit, when
`check-matrix.py --p3-tests` fails or prints a line that is not a test path
under `msil/test`, while `-List` does not read it), and extended
`ctest-lists.test` (a missing `libc.txt` is a configuration error, `00140`
a plain entry, and case (4): the repository's lists as M26 leaves them,
with their failure paths) and `legs/describe.test`, `describe-sh.test`,
`exit-tag.test` and `exit-tag-sh.test` (M26's legs and `$checkMsil` paths
below, `-Leg` of each new leg passing exactly what `-Describe` shows, and a
planted fault for each).
M25 added `linux-rtlib.test` (E7h's link with `msil-prog.py --linux-rtlib
FILE` between `-lm` and `-lc`, for the program and for each `--shlibs`
library; E7 and a hosted Linux host's link; a FILE that does not exist as a
usage error; `update-expected.py --linux-rtlib auto|none|PATH`; and lit's
`msil_linux_rtlib` in nested lits, a configuration error under
`msil_native_oracle=required` and a note otherwise; with stand-in tools
whose archive member adds 64 to the exit status, and partly WSL only; and
the MSIL triple's helper archive in nested lits of `Inputs/rtlib/noarchive`,
whose clang is a link of the built one in a private toolchain under `%t`:
with no archive in its resource directory, lit prints its note `no helper
archive <path> for <triple>: ... build it with 'python
msil/utils/build/build-builtins.py' (plan 5.14.3)` and the test, whose
program calls `__divdc3`, is a FAIL with `msil-ld`'s undefined-symbol report
and N1's line (plan 5.14.2, `>>> a compiler runtime helper: link the
toolchain's helper archive clang_rt.builtins`), never UNSUPPORTED, while
with a file at plan 5.14.3 A1's place lit notes `helper archive: <path>` and
runs nothing (`--show-tests`); Windows only, with the built clang, `msil-ld`
and `llvm-ar`) and `build-builtins.test`
(`build-builtins.py --self-test`, `--list` and `--list --all` against plan
5.14.3's rules, `--check` against an empty `--out`, and its usage errors)
and, in its fix loop, `legs/ci-build-builtins.test` and
`legs/ci-build-builtins-sh.test`, which sit beside `ci-legs-corpus.test` and
`ci-legs-corpus-sh.test` (`msil/utils/ci/build.ps1` and `build.sh` run from
a scratch copy, with stand-ins for `msil-build.ps1` (for `build.sh`, ninja
on `PATH`), `build-builtins.py` and `build-jitall.py`: the `build builtins`
PASS and FAIL rows of `MSIL_CI_RESULTS`, the `--build-dir` argument that
`build-builtins.py` gets, the `jitall` row and exit status 1 after a FAIL
row, and neither a `builtins` row nor a `build-builtins.py` run after a
failed ninja; the first requires `msil-ci-pwsh`, the second `msil-ci-bash`),
and pinned its other changes in `det-manifest.test` (18 entries with the two
helper archives as `<triple>/builtins/<archive>`, an edited helper source that
changes only them, and a failed archive build that writes no manifest),
`equiv/skip.test` (case (9): the real file's per-test lines skip O4 for
`03-helpers/complex-matrix.test` on both default triples and for `powi.test`
on the Linux triple only, never for `bitint-abi.test`, and no line skips O3 or
O6 (O6 through `msil-verify.py`) for a `03-helpers` test, or O3, O4 or O6 for
a test of another `M3/` directory, which it checks on
`08-atomics/barrier-spin.test`; since M26 `05-variadics/ucrt-noinc.test` has
an O4 line for windows-msvc and `05-variadics/shared-variadic.test` one for
every triple, and since M27 `07-sjlj/sjlj-xasm.test` and
`07-sjlj/sjlj-xasm-callback.test` one each for every triple, and since MC-1
`13-managed-calls/shared.test` and `exported.test` one each for every triple,
and ten more `13-managed-calls` tests one each for every triple (`arrays`,
`console`, `conversions`, `enum-args`, `field-read`, `inherited`,
`interfaces`, `null-handles`, `static-value-members` and `value-types`,
whose `--lto-emit-asm` text's stubs check the declarations when they
run), and since R-a eight `14-references` tests one each for every triple
(`casts`, `catch-ref`, `constructors`, `fields`, `gc-stress`,
`instance-members`, `string-builder` and `string-table`, whose
`--lto-emit-asm` text's cast, `this-ref` and constructor stubs check the
classes of references when they run), below),
`linux-hosted-oracle.test` (E7h's link with the archive between `-lm` and
`-lc`; it now also requires `msil-linux-rtlib`) and
`prog/update-expected.test` (a path that does not exist is
`update-expected.py: error: <path>: no such file or directory`, status 2,
before anything is built or written).
M24 added `hosted-mode.test` (a directory that calls
`config.msil_enable_hosted(config)`: its `%{msil_cflags}` and
`%{msil_oracle_flags}`, UNSUPPORTED without `msil-hosted` and fatal under
`msil_require_hosted=1`), `linux-hosted-oracle.test` and
`windows-hosted-oracle.test` (the commands of E7h and of the DLL C runtime
oracle), `expected-rule.test` (`%{msil_expected_rule}`: the native oracle
skipped for a named OS while every MSIL run still compares, and
`update-expected.py`'s `rule:` lines), `loud-composite.test`
(`%{msil_prog_loud_<L>}` and its `LOUD:` checks), `loud-failfast.test`
(`Environment.FailFast` as `[failfast]` on every runtime of the host),
`netfx-skip.test` (`%{msil_netfx_skip}` and `msil-run.py --skip-netfx`),
`limits-redefine.test` (`%{msil_limits}` in every command that takes the
limits, and its `REDEFINE:`), `probe-cache.test` (the probe cache's hits,
misses and rewrites, in nested lits that only load the configuration),
`steps-equivalence.test` (each `msil-steps:` line, run by itself, gives its
step's output and exit status byte for byte, for levels that pass and fail
and for WSL steps that share one `wsl.exe`), `update-expected-levels.test`
(`update-expected.py --levels`: each level built and run in the order given,
one transcript written only when every level agrees, the level named in a
failure or a refusal, and its usage errors; Windows only),
`update-expected-walk.test` (`update-expected.py`'s walk, plan 5.17.5 as
extended by section 12's row of 2026-10-30: the source tree's harness
directories and the files named below them are reported as
`skip (harness self-test: stand-in tools): <path>`, the self-tests' copies
under the build tree are processed, and each test is processed once however
the arguments nest or repeat), and in `legs/`
`describe.test` and `describe-sh.test` (`-Describe` and `--describe`, and
`-Run`), `exit-tag.test` and `exit-tag-sh.test` (the `-Exit` tag),
`timeout-retry.test` and `timeout-retry-sh.test` (the retry after a tool
timeout in both scripts), `lit-retry.test`, `calibrate.test`,
`calibrate-label.test` and `gate-select.test` (the scripts of those names,
`msil/README.md`) and `exit-matrix-legs.test` (the `matrix-legs` row of
`run-m1-gate.ps1 -Exit`: `check-matrix.py --legs` with the gate rule on
`-Describe`'s JSON, a FAIL row for each failure path, and the legs that
`-Exit` expects); `ctest-lists.test` now also covers plan 5.17.14's entry
kinds, the expected files that the format writes and `libc.txt`. The `-sh`
tests of `legs/` (M23's `ci-legs-corpus-sh.test` too) run `lit-legs.sh`
(M25's `ci-build-builtins-sh.test` runs `build.sh`) with bash (the feature
`msil-ci-bash`): natively on Linux, and on Windows
inside the WSL distribution of `msil_wsl_distro` whenever bash runs there
(`wsl.exe -d <distribution> --exec bash -c true`), whatever `msil_runner`
is, so the harness leg runs them too; otherwise lit notes why and they are
UNSUPPORTED.
M23 added `default-pipeline.test` (with no `msil_pipeline` or
`msil_link_output`, the features `msil-pipeline=obj`,
`msil-prog-pipeline=obj` and `msil-link-output=pe`, and `%{msil_c}` as the
object route through `msil-prog.py --pipeline obj --link-output pe`, with no
ilasm; without `msil-ld` a note and UNSUPPORTED execution tests),
`also-run.test` (two entries add two jitall runs and two runs with the right
runtimeconfig and environment, a transcript that differs on one extra
runtime fails, an unknown or missing runtime is a configuration error, and
`%{msil_also_run_check}` expands to those runs with the parameter and to
nothing without it), `corpus-param.test` (fake caches from `Inputs/make-fake-corpus.py`: no
cache, a stale stamp, a valid stamp, a stamp without one entry, fatal under
`msil_require_corpus=1` unless `msil_corpus_skip` names it), `copts-expect.test`
(`%{msil_copts}` in every compile of both builds of `%{msil_prog}` and of
`%{msil_det}`, and a `%{msil_c}` test's flags under `obj` with
`msil_equiv=1`, the `asm` reference image of O3 and O6 included, and under
`asm`, in the `-S` compile and the native oracle; `%{msil_expect}` in every
run), `det-manifest.test` (`msil/utils/ci/det-manifest.py --self-test`),
`prog/update-expected-m23.test` (`update-expected.py --corpus-dir`, the
placeholders, and the walk that skips c-testsuite and the drivers of a
`.test`-only directory), and in its fix loop `ctest-lists.test` (the list
errors of c-testsuite's `libc-free.txt`, a `diag` entry without a P3 item, a
wrong count, a name listed twice, no rule, and the discovery: in nested lits
over a copy of the directory with a fake cache, one test per listed name,
while a non-empty `.c.expected`, a listed name the tree lacks and a
libc-free test the list lacks are configuration errors),
`legs/ci-legs-corpus.test` and `legs/ci-legs-corpus-sh.test` (the CI corpus
paths of `lit-legs.ps1` and `lit-legs.sh` against a stand-in build
directory: `ctest` under `MSIL_CORPUS_SKIP=coremark,c-testsuite` prints its
skip line, writes a SKIP row and runs no lit, a corpus leg passes
`msil_require_corpus=1`, `msil_corpus_skip` and `msil_corpus_dir`, and a
removed leg fails naming the leg that covers it) and `corpus-fetch.test`
(`msil/utils/corpus/fetch.py --self-test`). The tests that assumed the `asm` default
(`pipeline/prog.c`, `prog-o2.c`, `irprog.ll`, `jitall-runs`, `verify-runs`,
`wrong-expected`, `legs/roundtrip-composites` and runs of
`prog/lit-config.test` and `ref-flags.test`) now require
`msil-pipeline=asm` or pass `--param msil_pipeline=asm` to their nested lit
runs.
M22 added `shlibs.test` (a nested lit run of `prog/Inputs/nested/shlibs.test`
with stand-in tools that record the build order, the interfaces, the
libraries each link gets, `--dep-dir` on every run, jitall and verification,
and the native commands per OS), `prog/shlibs-commands.test` (every
`--shlibs` recipe of `msil-prog.py`, MSIL and native, `--det`, the usage
errors and `--equiv-skip` with libraries; `prog/deps.test` and
`prog/update-expected.test` cover `--dep-dir` and the native library builds of
`update-expected.py`), `csc.test` (`%msil_csc` compiles a two-line C# program
against an ilasm library for net8 and, under `msil-netfx`, net48, and both
run, while a C# error fails with csc's message) and `verify-data-cctor.test`
(pass 1 of `msil-verify.py` accepts the RVA image copy in a library's
`'<msil>Data'::.cctor` under the same listing check as in `<Module>::.cctor`,
and pass 2 neutralizes it, for the library alone and as a program's
`--dep-dir` with `--also-verify-deps`; a copy from another RVA field still
fails, naming the library, and a type error right after the copy fails in the
neutralized pass).
M21 added `ref-flags.test` (nested lit runs of the suite
`prog/Inputs/nested/refs/` with a stand-in clang and `msil-ld` that records
each link: `msil_references` reaches the MSIL link of `%{msil_prog}` and
`%{msil_c}` and never the native oracle's, its features and substitutions,
the runtimes of `%msil_check_mscorlib_safe`, which include the leg's own,
a path to a .NET pack, `System.Runtime.dll` or its directory, handled as
`net<N>`, and the configuration errors, `msil_equiv=1` under `lto` with a
.NET pack among them), `skip-peverify.test` (`msil-verify.py
--skip-peverify`: PEVerify runs in neither pass nor in O6, the reason is
printed, and an empty reason or `--roundtrip` with it is a usage error),
`prog/o6-skip.test` (a `skip O6` line that covers the test skips O6, and
lines for another oracle, test, triple or level leave it failing) and
`prog/roundtrip-snan.test` (`--roundtrip` accepts a quieted float32
signaling NaN `ldc.r4`, as bytes or as `float32(0x...)`, and rejects any
other change of the operand) and, since M22, `prog/roundtrip-moved-class.test`
(`--roundtrip` accepts a top-level class block that a `.custom` of the
`.assembly` block names, in practice a library's `'<msil>SymbolTable'`
class, at another position in the second listing, and rejects any other
moved class, a changed or missing block and a moved class of an EXE).
`canon-listing.test` (M16; from M17 it pins `llvm-cil-dump`, so it also needs
`msil-cil-dump`) assembles `Inputs/canon-listing.il` (an assembly
with a hash algorithm, a field with RVA data, a P/Invoke, methods with and
without `.locals`, a named and an `[opt]` parameter, a branch, a switch, a
non-ASCII `ldstr`, a try/catch and custom attributes) and checks every line of
three listings of `%msil_canon`: the default one, `--order=decl
--forms=canon`, and the five plan 5.12.6 normalizations that an ilasm image
exercises (`--assembly-hash=ignore --params=drop
--initlocals=ignore-without-locals --pinvoke-module=strip
--pinvoke-access=ignore`). Its second input, `coverage.il` (split from the
test, with a UTF-8 BOM prepended for ilasm), is an `-exe` with the rest of
the listing: the entry point, nested, interface and explicit-layout types, a
generic method, a literal field, a property, escaped and non-ASCII names in
UTF-8 order, general arrays, float and negative operands, MethodSpec, TypeSpec
and nested TypeRef tokens, an escaped `ldstr`, and filter and finally clauses.
Its default listing is checked line by line, `--scopes=strip` for `[*]` scopes
without `assemblyref` lines, and `--stats-only` for the table, heap and image
lines (their numbers as regexes), which `--stats` appends to the listing.
`%msil_canon --headers`, which `mdcanon` refuses (exit status 2), must print
the default listing and then the headers, so the expectations fail unless
`%msil_canon` is `llvm-cil-dump --canonical`. Last, `%msil_mdcanon --out-dir`
must write both default listings' bytes.
`canon-agree.test` (M17) assembles six inputs of `Inputs/` (`canon-listing.il`,
`calli-ok.il`, `cctor-puts-windows.il`, `d12-image.il`, `exit-42.il` and
`fp-special-constants.il`) and a seventh kept in the test (`canon-edges.il`,
split-file) with `%ilasm -dll` and requires the same bytes from `%msil_canon`
(`llvm-cil-dump`) and `%msil_mdcanon --out-dir` for each, with the default
options, with `--scopes=strip --order=decl --forms=canon --stats` and with the
six plan 5.12.6 normalizations; the same `--headers` check on `exit-42.dll`
comes first, so the comparisons never set `mdcanon` against itself.
`canon-edges.il` holds what plan section 12's row '5.7.10 clarified
(canonical listing v1 ...)' settles and ilasm can write, which the M1 corpus
lacks: two `.implements` and two nested `.try` clauses out of name and text
order, a field and a method each named `a` and `a$` (raw and quoted names sort
differently), a static property with a `.other` accessor, an event, a
MethodImpl, a DeclSecurity row, a custom attribute on a parameter and a
`switch` without targets; its default listing is also checked for that row's
orders and for the lines it leaves out.
`legs/roundtrip-data-labels.test` (M17) pins how `msil-verify.py
--roundtrip` (`%msil_roundtrip`) compares the two ildasm listings: it numbers
ildasm's RVA data labels (`.data cil I_<rva>`, `.field ... at I_<rva>`) in
order of first appearance, because where the data lies is layout (the PE
writer of `llvm/lib/CLI` puts it elsewhere than ilasm). A round trip whose
data moves passes, while a changed data byte, two fields that swap their data
labels, or a renamed member named like a label (`I_0000ABCD`) still fail.
`dep-local.test` and `dep-wsl.test` (M15) ship a
managed and a native dependency with a program through `--dep` to
`msil-verify.py`, `msil-jitall.py` and `msil-run.py`, and `--dep-dir` to
`msil-run.py` (local and .NET Framework runners, and WSL), and check that a
missing one fails. `il-snapshot.test` (M15) pins the comparison of
`msil/utils/il-snapshot.py --compare` on the fixture trees of
`Inputs/il-snapshot/`: exit status 1 naming a changed `.il`, a changed `.err`,
a missing and an extra file, and 2 for usage errors. It also checks the
input list (only files `HEAD` tracks, minus each `--exclude`), M18's
`--normalize forms` (an `.il` that differs only in those forms gives no
difference and is counted, not listed; an `.err` file is compared as it
is), M20's `--skip-changed` (the files of the skipped inputs are left out
and counted) and M20's `--llc-arg` (on the commands that `Snapshot.compile()`
builds, with nothing run: llc gets each argument and `clang -S` gets
`-mllvm <argument>`). Since FX-2 it also pins
`--expect-change REGEX` in twelve cases of `il-snapshot-selftest.py`, which
calls `compare()` as `main()` does (with the compiled pattern as its fifth
argument) on its own copies of the fixture: a differing `.il` whose baseline
matches is listed as `il-snapshot: expected change: <name>` with no diff,
counted on the `--expect-change:` summary line and left out of the result,
while the same trees without the option list it with its diff, and
`main()`, run end to end on them with the option (its input listing,
snapshot, git and repository root replaced, so nothing is compiled),
exits 0, prints the `expected change:` and `--expect-change:` lines but no
`differs:` line, and records the pattern in the `il-snapshot.json` stamp it
writes (`expect-change-accepted`); one whose baseline does not match still
fails, the match is case sensitive and the summary line is printed with 0
files too, and `main()` with `cpblk`, a pattern that no baseline holds,
exits 1, lists each differing file as `differs:` and records the pattern in
its stamp too (`expect-change-not-matched`); an `.il` whose baseline does
not match fails also when only its new text matches
(`expect-change-baseline-only`); a changed `.err`, a missing and an extra
`.il` fail although the pattern matches them
(`expect-change-err-missing-extra`); with `--normalize forms` the pattern
reads the baseline as written (`expect-change-normalize`); the inputs of
`--skip-changed` are neither accepted nor counted
(`expect-change-skip-changed`); a baseline that is not valid UTF-8 is still
searched (`expect-change-raw-bytes`); and `main()` exits 2 and creates no
`--out` for the option without `--compare`, given twice, empty, not a valid
regular expression and without a value (the five `usage expect-change-*`
cases). `harness/prog/` (M14)
pins the expansions of `%{msil_prog}`, `%{msil_c}` under each pipeline,
`%{msil_ldflags}` (unchanged by M21 under `msil_references=none`;
`ref-flags.test` pins it with references) and, since M15,
`%{msil_native_libs}` and `%{msil_deps}`
(`deps.test`), and the commands of `msil-prog.py` (every leg and level,
archive specifications, `--det` catching a planted difference, the usage and
configuration errors, `update-expected.py` on `%{msil_prog}` tests, one of
which builds its own native library) with stand-ins for clang, `msil-ld`,
`llvm-ar` and `ld.lld`, so it needs neither a compiler nor a linker; since
M20 it pins `%{msil_prog}` under `asm` as the `obj` pipeline's
(`--pipeline obj --link-output pe`), the feature `msil-prog-pipeline=obj`
under `asm` and `obj` and `=lto` under `lto`, and O4 under `lto` with `pe`
(`equiv-lto.test`). `harness/pipeline-obj/` (M20) pins every expansion of
`%{msil_c}` and `%{msil_ll}` under `obj`, with and without `msil_equiv=1`
and at other levels, and of `%{msil_prog}` there, with stand-in tools that
write CIL objects, text and a deterministic image. `harness/equiv/` (M20)
checks `msil-equiv.py` and `equiv-allowed.txt`: for each of the seven
entries a pair of images that differ only in what the entry removes, which
must compare unequal with every other entry allowed and equal with it too;
`no-gc-sections.test` (an unreferenced function and variable: the default
image differs from ilasm's, the `--no-gc-sections` image does not; it needs
the tree's `msil-ld`); `unknown-name.test` (an `--allow` that is not an
entry exits 2); and `skip.test` (O3, O4 and directory `skip` lines, lines
qualified by a triple, a level or both, which cover only that triple and
level, malformed qualifiers, which exit 2, and the real file's crc32.c line,
which covers the Windows triple at `-O2` only), and `o6-md-baseline.test`
(O6 itself: `msil-verify.py --md-baseline` passes an image whose PEVerify
`/md` messages are among the baseline's and fails one with a message the
baseline lacks).

## Running the tests

```text
pwsh -NoProfile -File msil/utils/build/msil-lit.ps1 -LitArgs "-sv --param msil_require_verify=1" msil/test/harness
python build/bin/llvm-lit.py -sv msil/test/M1/00-smoke
python build/bin/llvm-lit.py -sv msil/test/M3/10-hosted   (hosted: on Windows from a VS x64 developer prompt)
python msil/utils/build/build-builtins.py --triple msil64-unknown-dotnet   (once, then:)
python msil/utils/build/build-libc.py                                      (c.dll and the sysroot, P-1b; then:)
python build/bin/llvm-lit.py -sv --param msil_triple=msil64-unknown-dotnet --param msil_require_portable=1 msil/test/Portable
ninja -C build check-msil-exec       (this suite)
ninja -C build check-msil-m1-02-fp   (one directory; check-msil-m2-00-link, check-msil-m3-10-hosted, ...)
ninja -C build check-msil            (every MSIL test in the tree, lean dependencies)
python build/bin/llvm-lit.py -sv --param msil_pipeline=lto msil/test/M1/11-programs
python build/bin/llvm-lit.py -sv --param msil_equiv=1 --param msil_also_run=10 msil/test/M1/11-programs
python build/bin/llvm-lit.py -sv --param msil_pipeline=asm msil/test/M1/00-smoke   (the -S route)
python msil/utils/corpus/fetch.py && python build/bin/llvm-lit.py -sv msil/test/Programs/zlib
```

`check-msil` runs this suite and the MSIL lit tests outside `msil/`:
`llvm/test/CodeGen/MSIL` (with the CIL object tests `object-*.ll` of M19),
`clang/test/CodeGen/MSIL`, `clang/test/Preprocessor/init-msil.c`, the driver
tests `clang/test/Driver/msil-toolchain.c`, `msil-link.c`, `msil-lto.c`,
`msil-header-search.c`, `msil-object.c` (M19: `clang -c` writes CIL
objects) and `msil-shared.c` (M22: `-shared`, `/LD` and `/LDd` link
libraries), when lld is built `lld/test/MSIL` (the `msil-ld`
tests), `llvm/test/MC/MSIL` (M18: the encodings, fixups and operand
spellings of `llc -show-mc-encoding` and `-M object-form`), and
`llvm/test/tools/llvm-cil-dump` and `llvm/test/tools/llvm-cil-copy` (M17),
whose tools `check-msil` builds; `check-llvm` and
`check-llvm-tools-llvm-cil-dump` (or `-copy`) do not, so run those two
directories alone only after `ninja -C build llvm-cil-dump llvm-cil-copy`
(their `lit.local.cfg` reports the tests UNSUPPORTED while a tool is missing).
The CIL object tests `object-*.ll` of `llvm/test/CodeGen/MSIL` and
`clang/test/CodeGen/MSIL/emit-obj.c` (M19) read objects with `llvm-cil-dump`
too: they require the lit feature `llvm-cil-dump`, which
`llvm/test/CodeGen/MSIL/lit.local.cfg` sets when the tool is built, so
`check-llvm`, `check-clang` and `check-llvm-codegen-msil`, which do not build
it, report them UNSUPPORTED on a tree without it (under
`msil_require_verify=1` a missing tool is a configuration error).
This suite depends on `lld` (which makes `msil-ld`), `llvm-ar`,
`llvm-nm` (both also read the COFF view of CIL objects, M19), `llvm-cil-dump`
(`%msil_canon`), `llvm-cil-copy`, `yaml2obj`
(which makes the tools' test images) and, since M18, `llvm-mc` (which
`llvm/test/MC/MSIL` runs) besides clang, llc and the lit tools, and
`check-msil` also on `llvm-as`, `llvm-bcanalyzer`, `llvm-lib` and
`llvm-dlltool`, which build the inputs of `lld/test/MSIL`, and on
`llvm-readobj`, which with `yaml2obj` and `llvm-mc` makes and inspects the
native libraries of its native-library tests (M15). `llvm-lit` run directly
builds nothing: build the tools first (`msil-build.ps1 -Standard` builds
every tool the tests use). Since M25 the tests also need the helper
archives, which neither ninja nor a `check-msil*` target builds: run `python
msil/utils/build/build-builtins.py` after every build, or the tests of
`M3/03-helpers` fail to link (lit only notes a missing archive).

Source paths work because `llvm-lit` maps `msil/test/lit.cfg.py` to the
generated `build/tools/msil/test/lit.site.cfg.py`. At configuration time
`lit.cfg.py` runs `msil/utils/jitall/build-jitall.py`, which builds jitall into
`build/tools/msil/jitall` when it is missing or out of date, and
`msil/utils/mdtools/build-mdtools.py`, which builds `mdump` and `mdcanon` into
`build/tools/msil/mdtools` the same way (M16; both need a .NET SDK and the
`Microsoft.NETCore.App.Ref` 8.x targeting pack, and download nothing). The
`check-msil-m1-<dir>` targets are created by CMake, so a new directory gets
its target at the next configure.

`pwsh -File` reads an argument that starts with `-` and contains a `:` as
`-Name:value`, so `msil-lit.ps1 -LitArgs "-sv --param msil_ilasm=D:/..."`
fails with "Missing an argument for parameter 'LitArgs'". Bind the value
with a colon (`-LitArgs:"-sv --param msil_ilasm=D:/..."`) or start it with a
blank (`-LitArgs " -sv --param ..."`); msil-lit.ps1 splits it at blanks.

The phase gate, the post-commit run and the CI run this suite in several
legs, each one lit run or more with `--param msil_require_verify=1 --param
msil_require_exec=1 --param msil_require_link=1 --param
msil_require_hosted=1` (the last since M24) plus the parameters of its leg;
they are the leg set of the Phase 2 exit (plan 5.12.11) with Phase 3's
changes (plan 5.17.6), with CIL objects as the default pipeline. On Windows:
`net8` (every MSIL FileCheck directory and this suite but `Programs/`, `M3/`
included, through objects on .NET 8 and the .NET Framework 4.8 against the
native oracle, with `msil_equiv=1`, `msil_also_run=10,8+tc0`,
`msil_scale_tests=1` and `msil_require_csc=1`), `more-levels` (M1 at `O1`,
`O3`, `Os` and `Oz`), `asm-oracle` (M1 and `harness/pipeline` through
`clang -S` and the .NET Framework ilasm, with the native oracle and the
ildasm round trip), `modern-ilasm` (the .NET ilasm), `roundtrip` (`O2` on
`msil-ld`'s images: `M1/11-programs`, `M2/07-equiv` and
`M2/04-shared/roundtrip-library.test`), `lto` (`M1/11-programs`, `M2/` and,
since M24, `M3/` through LTO with O4 and `msil_also_run=10`), `det`
(`M2/06-det` and `Programs/det`), the reference legs `refs-net48`,
`refs-net8` (with `M2/04-shared` and the library rows of the matrix, and
`msil_also_run=10`) and `refs-net10`, and the corpus legs `programs`,
`programs-lto` (with O4; both with the hosted programs and
`msil_also_run=10,10+tc0` since M26) and `ctest` (on .NET 10 since M24, with
`msil_also_run=8`; since M26 with both of c-testsuite's lists); with `-Wsl`, for the Linux triple on
the private WSL
runtimes with the E7 oracle required (E7h, with `msil_glibc_sysroot`, for
the hosted tests): `wsl-net10` (M1, M2, M3 and the harness through objects,
with `msil_equiv=1` and `msil_also_run=8,10+tc0`), `wsl-ilasm` (the Linux
ilasm), `lto-wsl` (`M1/11-programs`, `M2/00-link`, `01-archive`, `02-lto`,
`03-native`, `04-shared`, `05-refs`, `07-equiv` and `08-semantics`, and
`M3/`, through LTO with `msil_also_run=8`, without O4, which `lto` runs over
these paths; M24 added `01-archive`, `03-native`, `04-shared`, `05-refs`,
`07-equiv` and `M3/`), `programs-wsl`, `programs-lto-wsl` (with O4; both
with the hosted programs and `msil_also_run=8,10+tc0` since M26),
`ctest-wsl` (M24: c-testsuite for the Linux triple, with
`msil_also_run=8`), `det-wsl` (since M26 with `msil_glibc_sysroot`, for the
hosted programs' `det` tests) and the optional `hosted` leg
(`M2/09-hosted` with `msil_glibc_sysroot` given, M15). The hosted programs
(`$hostedPrograms`, plan 5.17.15) are the directories of
`Programs/zlib-full` (M26), `lua` (M27) and `sqlite` (M30) that exist; the
`-Quick` legs `programs-hosted` (Windows: under objects at `-O2` on .NET 10,
`msil_also_run=10+tc0` and the .NET Framework, the native oracle required)
and `programs-hosted-wsl` (the Linux triple on WSL .NET 10 with E7h and
`msil_also_run=10+tc0`) run them alone, as an exit check of a milestone's
gate. Since M26 `net8` and `net-core` also run
`clang/test/Sema/msil-long-double-format.c` and
`llvm/test/Transforms/ExpandVariadics/msil-abi.ll` (`$checkMsil`), and
since MC-1 `clang/test/Sema/attr-msil-method.c` and
`clang/test/SemaCXX/attr-msil-method.cpp` (both also in `check-msil`), and
since R-a its ten clang tests outside `clang/test/CodeGen/MSIL`
(`clang/test/Sema/msil-cli-type.c` and the six `clang/test/Sema/msil-ref-*.c`,
`clang/test/SemaCXX/msil-ref-cxx.cpp`, `clang/test/Driver/msil-cli-header.c`
and `msil-ref-driver.c`; all also in `check-msil`).
`-Quick` legs run only when `-Leg` names them. The standard milestone gate of Phase 3 (plan
5.17.7; GettingStarted.md section 7) runs four of them: `net-core` (G3:
`net8`'s paths without `Programs/`, `harness/`, `M3/`, `spill-limits.test`
and the Phase 3 feature tests outside `M3/`, through objects on .NET 10 and
the .NET Framework with `msil_equiv=1` and `msil_require_csc=1`; no native
oracle, no `msil_also_run`), `p3-full` (G3b: `M3/` and those feature tests
on .NET 10, .NET 10 with `DOTNET_TieredCompilation=0` and the .NET
Framework, native oracle required, `msil_equiv=1`), `harness` (G3c, only
when `python msil/utils/ci/gate-select.py harness` prints `harness: run`)
and `wsl-p3` (G4, two runs for the Linux triple in WSL with E7h: `M3/` and
the feature tests with `msil_also_run=10+tc0`, then `M2/08-semantics` and
`M1/11-programs` without them; `-Leg wsl-p3 -Run 1` runs the first alone);
the gate of a milestone that changes the trailer, the spill classes or a
type's member limit adds `scale` (`spill-limits.test` at the real limits),
and `wsl-quick` is Phase 2's G4. The Phase 3 feature tests outside `M3/`
are the paths that `M2/08-semantics/Inputs/check-matrix.py --p3-tests`
prints from the `#! p3-tests:` lines of `matrix.txt` (M24:
`M1/02-fp/strict-i128.c`). `-Full` adds `all-levels`, `lto-m1` and
`encoder-parity`, and `-Exit` (M24) the legs of the post-commit run and the
Phase 3 exit gate: none in M24; M26 added the first, `ctest-lto`
(c-testsuite, both lists, through LTO on .NET 10 against the native
oracle), and M28 adds `gc-churn` and `gc-churn-wsl`, M30 `stress` and
`stress-wsl`. `-Portable` (P-1a; plan 5.18.10 PX4) adds the legs of the tag
`Portable`, which the post-commit runs run (`run-m1-gate.ps1 -Portable`)
and no M27-M35 gate names: `portable-smoke` (`Portable/` for
`msil64-unknown-dotnet` under objects on .NET 10 with
`msil_also_run=10+tc0`, `msil_run_netfx=1` for the .NET Framework direct
start, `msil_require_portable=1` and `msil_require_x86=1`, so `guard-x86`
is never silently UNSUPPORTED) and `portable-smoke-wsl` (with `-Wsl` too,
as for an `-Exit` leg named `*-wsl`: the WSL runtime parameters with the
portable triple in place of the Linux one, `msil_also_run=10+tc0` and
`msil_require_portable=1`; no native oracle, no E7h). Each first runs its
stamped setup steps, in order, `python msil/utils/build/build-builtins.py
--build-dir <build> --triple msil64-unknown-dotnet` and, since P-1b,
`python msil/utils/build/build-libc.py --build-dir <build>` (the C library
`c.dll` and the portable sysroot), both appended to the log
`build/lit-results/<leg>.setup.log`; the first step that fails ends the
setup and fails the row with `setup failed: <script>[ <arguments>] (exit
N; <log>)`, for example `setup failed: build-libc.py (exit 1; <log>)`, and
no lit runs. A portable leg is never tagged `-Exit`, so
`-Exit` alone selects neither, and the Phase 3 exit gate,
`check-matrix.py --legs` and the `matrix-legs` row never see them;
`run-m1-gate.ps1 -Portable -NoWsl` drops the `-wsl` one. `lit-legs.sh
--portable` has `portable-smoke` without the .NET Framework and the
32-bit starts. Portable legs run objects only until P-3 (no portable LTO).
Six legs are not lit runs:
`expected` (`update-expected.py --check --levels O0,O2` of `M1/`, `M2/` and
`M3/`, the Windows oracle, the DLL C runtime's in `M3/`), `expected-linux`
(the same with `--os linux`, the E7 oracle, E7h in `M3/`), `utc`,
`encoder-parity` (M18, above), and `obj-text` and `obj-text-wsl` (M19,
above). The legs `obj`, `obj-wsl`, `net10`, `net8-tc0` and `wsl-net10-tc0`
of earlier milestones are gone: objects are the default, and the other
runtimes are `msil_also_run` entries; `-Leg` of one of them fails naming
its successor. The corpus legs pass `msil_require_corpus=1`,
`msil_corpus_dir` from `$MSIL_CORPUS_CACHE` and `msil_corpus_skip` from
`$MSIL_CORPUS_SKIP`; while that names `c-testsuite`, `ctest` and
`ctest-wsl` print `<leg>: skipped (c-testsuite is in MSIL_CORPUS_SKIP)` and
are a SKIP row. `msil-ci.yml` sets the variable empty since M24 (plan
5.17.17), so the CI fetches and runs every entry; it stays for local
opt-outs. `llvm/docs/MSIL/GettingStarted.md` section 7 lists every leg with
its parameters and the old leg names with the legs that replaced them. A
lit run passes only when lit exits 0 and at least one test passed, and a
leg only when each of its runs passes. After a lit run that failed (M24,
plan 5.17.9), `msil/utils/ci/lit-retry.py select` reads its xunit file;
when every failed test is timeout-only (a tool timeout marker after the
last command that lit's shell ran; since M27 also one inside a nested lit
run's output, `# | # | +[timeout]`, because every level of lit's `# | `
prefix is stripped before the match), at most three are and lit exited 1
(failed tests only) after running every test, each is re-run once, alone,
with the run's parameters, `-j1` and `--filter`, into
`build/lit-results/<leg>-retry-<stem>.{log,xml}`. The row is then PASS with
a detail that starts `retried after timeout: <names> (<logs>)`, and it is
FAIL when a re-run fails, when more than three tests timed out, when a
failure is not timeout-only, when lit failed without an xunit file or
without a failed test in it, when `lit-retry.py` fails, or when the run's
one to three failures are all timeout-only but lit exited otherwise than 1
(`lit reported an error, so no retry`: after an error in tests, such as a
lost worker process, lit exits 2) or did not run every test (`lit did not
run <k> test(s), so no retry`: after `--max-failures` or `--max-time`, it
exits 1); either way lit writes the tests it had not run as skipped, and
nothing is re-run. lit's own retries (`ALLOW_RETRIES`) are never used, and
`msil_timeout` stays 60 s. `lit-legs.ps1` writes a run's lit arguments one
per line into `build/lit-results/<file>.params.rsp`, where `<file>` is the
leg's name or `<leg>-run<k>`, and passes `@<file>` to lit, so a parameter
value may contain blanks; `-Describe` (M24) prints every leg as JSON (its
tag, kind and runs, each with its paths, lit arguments and parameters) and
runs nothing, for `check-matrix.py --legs`. `pwsh -NoProfile -File
msil/utils/run-m1-gate.ps1 [-CorpusCache <dir>] [-FetchCorpus] [-Exit]` runs
every leg but the `-Quick` and `-Full` ones in order, with `-Exit` also the
`-Exit` legs and the `matrix-legs` row, through the same `msil/utils/ci/`
scripts as `msil-ci.yml`, after a `host-setup` step that installs the
private WSL runtimes, the E7 sysroot and the glibc sysroot of E7h and the
`hosted` leg (all idempotent, no root; since M25, after the build, it also
builds E7h's native compiler-rt archive with the build's clang,
`make-linux-sysroot.py --builtins --clang <build>/bin/clang.exe`, skipped
when its stamp is current, as a milestone gate's step G0 does) and a
`corpus` step (`fetch.py --check` of all twelve entries since M27's
`lua` and `lua-tests`, clearing
`MSIL_CORPUS_SKIP`), with a `determinism` step after the legs
(`msil/utils/ci/det-manifest.py` in two work directories, which since M25
also builds and lists the helper archives of both default triples), and
prints one summary row per step and leg; `msil/utils/ci/lit-legs.ps1 -List`
names the legs, and each run leaves its lit log and xunit file in
`build/lit-results/<file>.{log,xml}`.

## Adding a test

1. Put `<name>.c` (or `.ll`) in the right `M1/<NN-area>/` directory: the
   lowest-numbered failing directory names the earliest broken capability.
   The first comment line says what the test covers, the second is the RUN line:

   ```c
   // Recursion and output through puts. Exit status fib(10) = 55.
   // RUN: %{msil_c}
   #include "msil_test.h"
   ```

   Every C test uses `%{msil_c}` (since M7 added frames, plan D32). Use a
   per-level form (`%{msil_c_O2}`) only with a comment saying why; any other
   RUN line needs a comment too.
2. Generate the expected transcript from a native build with the just-built
   clang, review it, and run the directory:

   ```text
   python msil/utils/update-expected.py msil/test/M1/02-fp/<name>.c
   python msil/utils/update-expected.py --check msil/test/M1      (what CI checks)
   python msil/utils/update-expected.py --os linux msil/test/M1/02-fp/<name>.c
   python msil/utils/update-expected.py --check --os linux msil/test/M1
   ```

   On Windows run it from a VS x64 developer prompt (the native link needs
   `LIB`); its MSVC builds link the compiler-rt builtins (`--rtlib`, default
   `auto`, as `msil_native_rtlib`). `--os linux` is the E7 Linux oracle on a
   Windows host (it needs the host setup of GettingStarted.md section 7) and
   the host's own build on Linux. Written with `--os linux`,
   `<name>.linux.expected` appears only when the Linux transcript differs
   from `<name>.expected` (a stale one is removed); review it and say in the
   test why it differs. `-j N` sets the number of parallel native builds
   (default one per CPU). `.expected` files are never edited by hand; a
   `<name>.windows.expected` override is the only exception and carries a
   comment in the test explaining it.

Rules (plan 5.5, D14, D32, D37): UB-free GNU C17 (`%{msil_cflags}` pins
`-std=gnu17`, so a change of clang's default dialect cannot break the corpus)
that behaves the same natively at every level; `main` always returns
explicitly (`-ffreestanding` turns off its implicit `return 0` on Linux
triples, and `-Werror=return-type` makes falling off it an error there; MSVCRT
triples keep the implicit return); the exit status is 0..255 (bitmasks use at
most 8 bits, checksums are masked with `& 0xff`); no `long`, `long double`,
varargs, printing of addresses or of floating-point values; no library calls
other than the Phase-1 imports (D14: `puts`, `putchar` and the C math library;
`M1/06-output/` tests them), and output goes through `msil_test.h`. Every
Phase-1 capability exists since M9, so a new test may use all of them
(`MSIL_EXPECT(cond)`, the `put_*` helpers, frames, globals, function
pointers). The capability table of plan 5.5 only limited what each milestone's
tests could use; that is why tests in `01-int/` and `02-fp/` accumulate
results branch-free with `MSIL_CHECK(acc, bit, cond)` and `return acc;`.

A test of several files goes in `M2/<NN-area>/` as a `.test` file (plan
5.12.5): its sources are `split-file` parts, `REDEFINE:` lines name them, and
one RUN line is `%{msil_prog}`:

```text
# Archive members are linked only when they resolve an undefined symbol.
# REQUIRES: msil-ar
# RUN: rm -rf %t && split-file %s %t
# REDEFINE: %{msil_srcs} = %t/main.c
# REDEFINE: %{msil_archives} = help=%t/used.c,%t/unused.c
# RUN: %{msil_prog}
#--- main.c
#include "msil_test.h"
int helper(void);
int main(void) { put_i64(helper()); return 7; }
#--- used.c
int helper(void) { return 100; }
#--- unused.c
...
```

- `%{msil_srcs}` (default `%s`) are the MSIL sources, `%{msil_stock_srcs}` the
  stock-clang ones, `%{msil_archives}` the archives as
  `NAME=SRC[,SRC...][;NAME=...]` (each `lib<NAME>.a`, linked in that order
  after the objects as `-L<dir> -l<NAME>`; a `stock:SRC` member is compiled as
  a stock source) and `%{msil_libs}` further arguments of the MSIL link only.
  The values sit inside single quotes on the command line: no `'` in them,
  and no `,` or `;` in a path.
- A test that builds an archive says `REQUIRES: msil-ar`; one that needs a
  Windows triple (`__declspec`, a Win32 function) says
  `REQUIRES: msil-triple-windows`.
- Unlike `M1/`, whose tests also compile with `clang -S`, an `M2/` test may
  call any non-variadic native function that binds through the driver's
  default libraries (M15; `03-native/`), and `%{msil_native_libs}` adds
  libraries to both builds (`-lws2_32`, say). A test that needs a native
  library of its own builds it with RUN lines before its composite (plan
  5.12.5), and ships it with the program:

  ```text
  # RUN: rm -rf %t && split-file %s %t
  # RUN: %if msil-triple-windows %{ %clang_native -O2 -c %t/native.c -o %t/native.obj && %lld_link -dll -noentry -nodefaultlib %t/native.obj -out:%t/native.dll %} %else %{ %clang_native -O2 -fPIC -c %t/native.c -o %t/native.o && %ld_lld -shared -soname libnative.so %t/native.o -o %t/libnative.so %}
  # REDEFINE: %{msil_srcs} = %t/main.c
  # REDEFINE: %{msil_native_libs} = -L%t -lnative
  # REDEFINE: %{msil_deps} = %if msil-triple-windows %{%t/native.dll%} %else %{%t/libnative.so%}
  # RUN: %{msil_prog}
  ```

  `lld-link -dll` also writes the import library `native.lib`, which
  `-lnative` finds on Windows triples; `%{msil_deps}` may use `%if` and
  wildcards, and `update-expected.py` runs the RUN lines before the first
  composite (other than `rm -rf %t && split-file %s %t`) itself, with the
  oracle's tools (`03-native/native-lib.test`).
- Common symbols use `__attribute__((common))`, not `-fcommon`, which the
  native oracle would not get. A test that must use LTO on every pipeline
  (a ThinLTO or partition case) adds `-flto` (or `-flto=thin`) to a
  `REDEFINE:` of `%{msil_cflags}`, which the native oracle gets too; prebuilt
  objects or bitcode go in `%{msil_libs}`.
- A case that must stop with a named diagnostic runs
  `%if msil-prog-pipeline=obj %{ %{msil_prog_fail_O0} 2>&1 | FileCheck %s
  --check-prefix=OBJ --implicit-check-not="LLVM ERROR"
  --implicit-check-not="PLEASE submit" %}` and the same with `lto` and
  `--check-prefix=LTO` (and with `_O2`), because the object path reports
  `msil-ld`'s texts, which name the objects, and LTO the code generator's or
  the merged module's; it has no `.expected` file. A check of `msil-ld`'s own
  output (a warning, say) runs `%msil_prog_build` under the same guards.
  `msil-ld`'s LTO applies the call table before its optimizer as well as in
  code generation, so LTO's signature warnings and errors are the same at
  every level (`llvm/docs/MSIL/Status.md`, the matrix), and the matrix pins
  them, like the object path's, at `-O0` and `-O2`.
- `update-expected.py` writes the `.expected` file as for `M1/`
  (`python msil/utils/update-expected.py msil/test/M2/00-link/<name>.test`):
  it splits the test into a temporary directory, reads the `REDEFINE:` lines
  and builds the program natively with `msil-prog.py --mode native` (`--ar`
  and `--split-file` name the tools; by default the ones next to `--clang`),
  with `%{msil_native_libs}` and, for the run, the `%{msil_deps}` files next
  to the program. Tests whose only composites are `%{msil_prog_fail_<L>}` or
  `%{msil_det}` have no transcript and are skipped.
- A test of libraries (M22) goes in `M2/04-shared/` (a row of the matrix in
  `M2/08-semantics/`) and names them in `%{msil_shlibs}` ("What runs"):

  ```text
  # RUN: rm -rf %t && split-file %s %t
  # REDEFINE: %{msil_shlibs} = zl=%t/zl.c
  # REDEFINE: %{msil_srcs} = %t/main.c
  # RUN: %{msil_prog}
  ```

  Export with an `API` macro (`__declspec(dllexport)` on Windows,
  `__attribute__((visibility("default")))` elsewhere) and declare imported
  variables `__declspec(dllimport)` on Windows, as the native oracle needs
  (MSIL ignores it). Native MSVC code cannot put another DLL's address in a
  static initializer, so a test whose data hold such addresses sets them in a
  constructor for the native Windows build only (`#if defined(_WIN32) &&
  !defined(__MSIL__)`). A cycle names an interface first
  (`?b=b.c;a=a.c;b=b.c`). The order in which unrelated native libraries
  initialize differs between Windows and glibc, so a test of initialization
  order chains its libraries, and a constructor of a cycle records what it
  saw rather than printing it. `update-expected.py` builds the libraries
  natively too, and a test outside `04-shared/` that builds or links a
  library needs a `skip O4` line in `msil/utils/equiv-allowed.txt` (below),
  because a library has no `--lto-emit-asm` text.
- `update-expected.py` decides `%if` only in `REDEFINE:` values and in the RUN
  lines before the first composite, never around a composite: it builds and
  runs every `%{msil_prog}` test with each oracle. A test whose composite one
  triple guards (`%if msil-triple-linux %{ %{msil_prog} %}`, as
  `08-semantics/initarray-args` does) therefore needs a source that builds and
  runs natively on both operating systems, and gets an `.expected` file even
  when no MSIL leg compares against it. A test for one triple only says
  `REQUIRES:`, which `update-expected.py` honours.
- A test that ends in an unhandled exception (`04-shared/missing-member`)
  calls `fflush(0)` first: C `stdout` still in the C library's buffer is lost
  when the runtime ends the process.
- A program of the exit corpus (M23) goes in `Programs/<name>/` (above): its
  sources come from `%{msil_corpus}` (a new corpus entry needs a line in
  `msil/utils/corpus/manifest.json` with its hashes and licence, which
  `fetch.py` checks), its flags go in `%{msil_copts}`, it `REQUIRES:
  msil-corpus-<name>`, and `det/<name>.test` repeats its `REQUIRES:` and
  `REDEFINE:` lines exactly. Write its `.expected` file with
  `update-expected.py --corpus-dir <cache> msil/test/Programs/<name>`. A
  c-testsuite test that a construct of a later milestone stops gets a `diag`
  line in its list whose comment names that milestone (`# M28 ...`, plan
  5.17.14; none is left after M26); any other failure of one is a compiler or linker bug, never
  a reason to drop it from the list.

A test of a Phase 3 feature that runs a program goes in `M3/<NN-area>/`
(plan 5.17.13), unless it is a line of the link-semantics matrix, whose test
stays in `M2/08-semantics/`, or a path that a `#! p3-tests:` line of
`M2/08-semantics/matrix.txt` lists (`M1/02-fp/strict-i128.c`); a milestone
that adds a running Phase 3 test anywhere else adds its path to that line.
It follows the rules of `M3/` ("Directories"): real headers, the
capabilities of its milestone, a split-file `.test` with `%{msil_prog}` or,
within D14's table, a `.c` with `%{msil_c}`. A new `M3/` directory inherits
the hosted `M3/lit.local.cfg`. `update-expected.py` finds the marker line
itself and builds a hosted test with the hosted oracle: the DLL C runtime
for `.expected`, and E7h (`--os linux`, which needs the glibc sysroot of
`msil/utils/make-glibc-sysroot.sh`: `--glibc-sysroot <dir>`, else
`$MSIL_GLIBC_SYSROOT`, else `<repo>\..\llvm-msil-scratch\glibc-sysroot`) for a
`.linux.expected` file where the transcripts differ:

```text
python msil/utils/update-expected.py --levels O0,O2 msil/test/M3/10-hosted/<name>.test
python msil/utils/update-expected.py --levels O0,O2 --os linux msil/test/M3/10-hosted/<name>.test
python msil/utils/update-expected.py --check --levels O0,O2 msil/test/M3
```

`--levels O0,O2` (M24) builds and runs the native program at each level and
writes only a transcript that is the same at both; `--hosted` makes every
test named on the command line hosted.
Since M25 the hosted Linux oracle of `--os linux` links native compiler-rt's
builtins between `-lm` and `-lc`, as lit's `msil_linux_rtlib` does:
`--linux-rtlib auto` (the default) takes
`usr/lib/x86_64-linux-gnu/libclang_rt.builtins-x86_64.a` of
`--linux-sysroot` on Windows (`make-linux-sysroot.py --builtins` writes it)
and on Linux the file that clang names, `--linux-rtlib PATH` names one, and
`--linux-rtlib none` leaves it out. When `auto` finds none, each hosted test
of the Linux oracle fails (`FAIL (native compile)`) after a line that names
the files it tried, and the other tests are unaffected. A path on the
command line that does not exist is `update-expected.py: error: <path>: no
such file or directory`, status 2, before anything is built or written
(until M25 a missing `.test` path was a `skip` line).

Since M24 a test may also set these placeholders (plan 5.17.2-5.17.4,
5.17.9):

- `REDEFINE: %{msil_expected_rule} = <os>[,<os>]: <reason>` (`<os>` is
  `windows` or `linux`; no single quote in the reason): the expected file of
  each named OS, `<stem>.<os>.expected` when it exists, else
  `<stem>.expected`, is written by hand and must exist. For that OS the
  native-oracle commands of every composite print `msil-run: native oracle
  skipped (hand-written expected file): <reason>` (msil-prog.py skips the
  native build alike) and pass, every MSIL run still compares with the file,
  and `update-expected.py` neither builds nor writes it but logs `rule:
  <file> (<reason>)`. It is allowed only for R13's Windows destructor
  transcripts (`p6-dtors`, `crt-xt`, the destructor tails of
  `M3/02-lifecycle`), for 16- and 24-byte atomics on Windows, which no
  native windows-msvc build links, for loud failures (below), and since
  MC-1 for a managed call whose member has no native counterpart, with the
  reason `managed member, no native oracle` (plan 5.17.4 as amended by
  MC-1; a managed-call test whose calls a C fallback can stand in for keeps
  its native oracle instead), which R-a's reference tests use too (plan
  5.21.14 RV28). The reason
  names the rule the transcript follows (for example "R13: .CRT$XT after the
  handlers, ascending"), reviewers check each hand-written file against it,
  and the line of such a matrix test carries a `; rule <triple>: <why>`
  clause in its native column. Since P-1a it is also allowed for the
  portable tests before P-2, which have no output channel (plan 5.17.4's
  portable allowance, plan 5.18.10 PX2), with the reason `portable: no
  stdout before P-2; the program checks itself`. Every use is listed here
  (besides the harness self-tests `harness/expected-rule.test` and
  `harness/loud-composite.test`, M24, and `harness/portable/update-expected.test`,
  P-1a, whose copies of `00-freestanding/datamodel.test` keep its portable
  rule):

  | Test | OSes | Expected file | Reason |
  |---|---|---|---|
  | `Portable/01-libc/strto.test`, `errno-xasm.test`, `qsort-calli.test`, `fnptr-identity.test`, `math-bits.test`, `snprintf.test`, `snprintf-xasm.test`, `string.test`, `ctype-wchar.test`, `strerror.test`, `datamodel-headers.test`, `libm-empty.test`, `probe-run.test`, `families.test` (P-1b) | `windows,linux` | `<stem>.expected`, `[exit 0]`, for both OSes | `portable: no stdout before P-2; the program checks itself`: each program sets one bit of its exit status per failed group of checks, so `[exit 0]` is the only correct transcript. `absent.test`, `cdll-shape.test`, `header-decls.test` and `other-targets.test` run no program and have no expected file, nor do the tests of `Portable/90-loud` |
  | `Portable/00-freestanding/datamodel.test`, `int64-arith.test`, `int128.test`, `bitint-wide.test`, `float-bits.test`, `varargs.test`, `fnptr-calli.test`, `shared-pair.test`, `ctors-order.test`, `startstop.test`, `helpers.test`, `cxx-freestanding.test`, `guard-x86.test` (P-1a) | `windows,linux` | `<stem>.expected`, `[exit 0]`, for both OSes | `portable: no stdout before P-2; the program checks itself`: each program sets one bit of its exit status per failed check, so `[exit 0]` is the only correct transcript; `guard-x86`'s 32-bit runs are checked by their own `LOUD:` and status lines, not by the expected file |
  | `M3/07-sjlj/sjlj-loud-nobuf.test`, `sjlj-loud-trap.test` (M27) | `windows,linux` | `<stem>.expected` for both OSes | `a loud failure (plan 5.17.4)`: the lines printed before the bad jump or the trap, then `[unhandled exception: System.Runtime.InteropServices.ExternalException]` (a `longjmp` to a buffer that no `setjmp` filled; `__msil_longjmp` throws with a null status) or `[unhandled exception: System.NullReferenceException]` (a trap inside a wrapped call; the wrapper filters decline it). The `LOUD:` lines match the program's own stderr line, because neither throw carries a toolchain message |
  | `M3/13-managed-calls/strings.test`, `wide-strings.test`, `value-types.test`, `field-read.test`, `arrays.test`, `conversions.test`, `inherited.test`, `interfaces.test`, `narrow-values.test`, `null-handles.test` (MC-1) | `windows,linux` | `<stem>.expected` for both OSes | `managed member, no native oracle`: what the program prints comes from .NET members (`Marshal::StringToHGlobalUni`, `DateTime`, `Stopwatch.Frequency`, `String.Empty`, `System.Array`, `Char`, `Math`, `ComTypes.FILETIME`, `StructLayoutAttribute`, `Guid`, `System.ValueType`, `ICollection`, `IEnumerable`, `IEnumerator`, `ICloneable`, `IComparable`, `IDisposable`, `MemoryStream`, `Stream`, `ArrayList`, `Convert`, `UIntPtr`, `Exception::get_HResult`, `Double::Parse`, `Single::Parse`, `System.Enum::GetNames`, `System.Object::ReferenceEquals`, `GCHandle`), and each line states a fact that the program checks or a value fixed by the member's documented behaviour, never a value that only a run gives |
  | `M3/13-managed-calls/handles.test`, `catch-map.test` (MC-1) | `windows,linux` | `<stem>.expected` for both OSes | `a loud failure (plan 5.17.4)`: the lines printed before the bad call, then `[unhandled exception: System.InvalidCastException]` (a string handle as the `this` of `Exception::get_HResult`) or `[unhandled exception: System.ArgumentException]` (the empty path, which no `msil_catch` entry lists). The `LOUD:` lines match the program's own stderr line, because the runtime's exception carries no toolchain message |
  | `Portable/02-managed-calls/strings.test`, `ctor.test`, `Portable/03-sjlj/sjlj-self.test`, `sjlj-xasm.test`, `sigsetjmp-mask.test` (MC-1) | `windows,linux` | `<stem>.expected`, `[exit 0]`, for both OSes | `portable: no stdout before P-2; the program checks itself`, as for P-1a's and P-1b's directories; `Portable/02-managed-calls/mixed-link.test` has RUN lines of its own and no expected file |
  | `Portable/02-managed-calls/handles.test`, `catch-map.test` (MC-1) | `windows,linux` | `<stem>.expected` for both OSes | `portable: no stdout before P-2; the program checks itself`, and loud: the expected file is the one line `[unhandled exception: System.InvalidCastException]` or `[unhandled exception: System.Text.DecoderFallbackException]`, and, with no output channel for a marker line, the `LOUD:` line matches `<msil>Main(`, the toolchain's entry-point name, which both runtimes' stack traces print (.NET as `<msil>Main(String[])` and the Framework as `<msil>Main(String[] )`, neither with a `<Module>.` prefix, so the pattern stops at the parenthesis) |
  | `M3/14-references/string-table.test`, `identity-null.test`, `string-builder.test`, `instance-members.test`, `constructors.test`, `fields.test`, `casts.test`, `tickets.test`, `gc-stress.test`, `catch-ref.test`, `lto-units.test`, `frames-mixed.test`, `forms.test`, `setjmp-refs.test` (R-a) | `windows,linux` | `<stem>.expected` for both OSes | `managed member, no native oracle`: what the program prints comes from .NET members reached through references (`String`, `StringBuilder`, `Encoding`, `Marshal`, `GCHandle`, `Object`, `Version`, `Exception` and its derived classes, `Convert`, `Int32::Parse`, `GC::Collect`, `System.Array`, `IComparable`, `Type`, `EventArgs`, `ConstructorInfo`, `BitConverter`), and each line states a fact that the program checks, such as an identity, a NULL or a count, or a value fixed by the member's documented behaviour, never a value that only a run gives |
  | `M3/14-references/cast-loud.test`, `cast-loud-unused.test` (R-a) | `windows,linux` | `<stem>.expected` for both OSes | `a loud failure (plan 5.17.4)`: the lines printed before the failed cast, then `[unhandled exception: System.InvalidCastException]` (an Object reference that holds a `UTF8Encoding`, cast to `String`). The `LOUD:` lines match the program's own stderr line written before the cast, because the runtime's exception carries no toolchain message, and a `LOUD-NOT:` line the program's line after it, which a deleted cast would print |
  | `M3/14-references/falls-off.test`, `falls-off-unused.test` (R-a) | `windows,linux` | `<stem>.expected` for both OSes | `a loud failure (plan 5.17.4)`: the lines printed before the call of a `static` function whose result is a reference and that falls off its end (plan 5.21.5 RG12), then `[unhandled exception: System.NullReferenceException]` (clang's trap, `ldnull; throw`), the call's result used (`falls-off`) or ignored (`falls-off-unused`). The `LOUD:` lines match the program's own stderr line written before the call, because the trap carries no message of its own, and a `LOUD-NOT:` line the program's line after it, which a call that returned would print |
  | `Portable/08-references/identity-null.test`, `string-table.test` (R-a) | `windows,linux` | `<stem>.expected`, `[exit 0]`, for both OSes | `portable: no stdout before P-2; the program checks itself`, as for MC-1's portable directories |
  | `Portable/08-references/casts.test` (R-a) | `windows,linux` | `<stem>.expected` for both OSes | `portable: no stdout before P-2; the program checks itself`, and loud: the expected file is the one line `[unhandled exception: System.InvalidCastException]`, and the `LOUD:` line matches `<msil>Main(`, as in `Portable/02-managed-calls/handles.test` |
  | `Portable/00-freestanding/memset-loop.test` (FX-2) | `windows,linux` | `<stem>.expected`, `[exit 0]`, for both OSes | `portable: no stdout before P-2; the program checks itself`, as for P-1a's tests of the directory: each failed group of checks sets one bit of the exit status |
- A loud failure, a construct that the toolchain cannot see before its
  feature's milestone, throws or fails fast at run time, and its test runs
  `%{msil_prog_loud_<L>}` for each level it checks (`O0` .. `Oz`): the build
  of `%{msil_prog}` (without equivalence outputs), `%msil_verify`,
  `%msil_jitall`, then each run of the leg (main, every `msil_also_run`
  entry, the .NET Framework run) with `msil-run.py --stderr-out <file>
  --expect %{msil_expect}`, each followed by `FileCheck %s
  --check-prefix=LOUD --input-file <file>` on the program's stderr; no
  native oracle and no O3, O4 or O6. Its expected files are hand-written for
  both OSes under `%{msil_expected_rule}` (a transcript that ends in
  `[unhandled exception: <type>]` or `[failfast]`), and its `LOUD:` lines
  match only the toolchain's own message, never a runtime's wording (or,
  when the failure carries no toolchain message, as in
  `M3/07-sjlj/sjlj-loud-*.test`, `M3/13-managed-calls/handles.test` and
  `catch-map.test` and `M3/14-references/cast-loud*.test` and
  `falls-off*.test`, a line the program
  writes to stderr before it; for a portable program, which has no output
  channel before P-2, as in `Portable/02-managed-calls/handles.test` and
  `catch-map.test` and `Portable/08-references/casts.test`, the text
  `<msil>Main(` of the runtime's stack trace, the toolchain's own
  entry-point name, which .NET prints as `<msil>Main(String[])` and the
  Framework as `<msil>Main(String[] )`, neither with a `<Module>.` prefix).
  A construct that the toolchain can see is a compile or link error instead
  (`%{msil_prog_fail_<L>}`, above).
- `REDEFINE: %{msil_netfx_skip} = --skip-netfx '<reason>'` skips the .NET
  Framework run of every composite of the test, which prints `msil-run:
  netfx run skipped: <reason>` and passes, for a program that needs what
  the Framework lacks (M28's `--uco-thunks` variants); a loud composite's
  Framework check is skipped with it.
- `REDEFINE: %{msil_limits} = --timeout <S> --mem-limit-mb <N>` gives a
  test of a large program other limits for all of its commands (its builds
  ten times the timeout). The line carries a comment with the slowest
  command's measured quiet time, and the new timeout is at most five times
  that; `update-expected.py` honours it. Every leg keeps `msil_timeout` at
  60 s. Since FX-2 `M3/15-memory/memset-4g.test` redefines it for its
  buffer of more than 4 GiB, `--timeout 30 --mem-limit-mb 6144`; its comment
  gives the slowest command, the `-O0` run on WSL .NET 10, at 5.5-8.4 s in
  five runs (median 6.8 s), measured while other work kept the host busy.

## Parameters and features

| `--param` | Default | Meaning |
|---|---|---|
| `msil_triple` | host: `x86_64-pc-windows-msvc-msil` or `x86_64-unknown-linux-gnu-msil`; `x86_64-unknown-linux-gnu-msil` with `msil_runner=wsl` | triple of `%clang_msil` and `%llc_msil`. A host triple ends in `-msil`; since P-1a (plan 5.18.10 PX1) it may also be the portable triple `msil64-unknown-dotnet` (an msil arch, no suffix; `msil64-unknown-dotnet-msil` is the configuration error `a portable triple takes no -msil suffix`), with the features `msil-triple=msil64-unknown-dotnet`, `msil-triple-portable` and `msil-triple-msil64`. A portable triple has no native triple (`%clang_native` is `no-native-triple-of-<triple>`), so no native oracle (a configuration error under `msil_native_oracle=required`, else a warning) and no hosted mode; the expected-file OS of a portable run is `linux` under `msil_runner=wsl`, else the host's |
| `msil_opt_levels` | `O0,O2` | levels `%{msil_c}` / `%{msil_ll}` run (`O0,O1,O2,O3,Os,Oz`; `%{msil_ll}` skips `Os` and `Oz`); the `more-levels` leg passes `O1,O3,Os,Oz` |
| `msil_dotnet_runtime` | `10` (since M24; with the local runner `8` before), else the newest | Microsoft.NETCore.App major the programs run on; a missing one is an error |
| `msil_dotnet_env` | empty | `VAR=VALUE[;VAR=VALUE...]` for programs and jitall, e.g. `DOTNET_TieredCompilation=0` (D38) |
| `msil_native_oracle` | `0` | `1`: also build natively and compare when possible; `required`: an error when it is not possible (CI). With `msil_runner=wsl` it is the E7 Linux oracle (feature `msil-linux-oracle`), for `x86_64-unknown-linux-gnu-msil` only |
| `msil_native_rtlib` | `auto` | the compiler-rt builtins the Windows native oracle links for MSVC triples (`__udivti3`, `__fixdfti`, ...): `auto` takes the newest `clang_rt.builtins-<arch>.lib` of the Visual Studio LLVM (`%VCINSTALLDIR%Tools\Llvm\x64\lib\clang\*\lib\windows`), else of the LLVM whose `clang-cl` or `lld-link` is on `PATH`; a path names one; empty or `none` disables it. Missing under `msil_native_oracle=required`, it is a configuration error |
| `msil_linux_sysroot` | `$MSIL_LINUX_SYSROOT`, else `<repo>\..\llvm-msil-scratch\linux-sysroot` if it exists (Windows), else `/` (Linux) | the Linux libraries of the E7 oracle, in the layout of `msil/utils/make-linux-sysroot.py`; a named directory without `usr/lib/x86_64-linux-gnu/libc.so.6` and `libm.so.6` is a configuration error; empty disables it |
| `msil_linux_rtlib` | `auto` | M25 (plan 5.17.2, 5.17.3), feature `msil-linux-rtlib`, substitution `%{msil_linux_rtlib}`: native compiler-rt's builtins archive, which the hosted Linux oracle (E7h, or a Linux host's hosted link) links after the program's inputs and `-lm` and before `-lc` (`msil-prog.py --linux-rtlib`), so that a hosted program that calls a runtime helper gets compiler-rt's results natively, as its MSIL build gets them from the helper archive. `auto` is, on Windows, `<msil_linux_sysroot>/usr/lib/x86_64-linux-gnu/libclang_rt.builtins-x86_64.a`, which `python msil/utils/make-linux-sysroot.py --builtins` writes, and on Linux the file that `clang --target=<native triple> -rtlib=compiler-rt -print-libgcc-file-name` names, for the tree's clang and then the clang on `PATH`, the first that exists; `none` or empty disables it; a named path that does not exist is a configuration error. A hosted directory of a Linux triple whose native oracle runs needs it: without it that directory is a configuration error under `msil_native_oracle=required` and otherwise loses its native oracle, with a note. E7 keeps `libgcc_s.so.1` |
| `msil_run_netfx` | `0` | `1`: also `ilasm -exe` and run on .NET Framework 4.8 (Windows, local runner) |
| `msil_runner` | `local` | `wsl`: run programs in WSL (`wsl.exe -d Ubuntu`), on .NET 10 by default |
| `msil_wsl_dotnet` | the private runtime if installed, else the distribution's `dotnet` (with a note) | with `msil_runner=wsl`: the dotnet host inside WSL that runs the programs and jitall. `private` is `$HOME/.dotnet-msil/dotnet`, which `msil/utils/msil-wsl-dotnet.sh` installs; when it is not installed that is a configuration error naming the script. An absolute WSL path names another host. Every WSL gate leg passes `private` |
| `msil_require_verify` | `0` | `1` (every gate): a missing ILVerify, ildasm, jitall, mdcanon, `llvm-cil-dump` (M17), (Windows) PEVerify, ilasm or .NET runtime of the runner is a configuration error, even when an empty override disabled it; so is a failed `build-mdtools.py` run |
| `msil_require_exec` | `0` | `1` (every gate leg): `M1/` without the feature `msil-exec` is a configuration error, not UNSUPPORTED |
| `msil_roundtrip` | `0` | `1`: `%{msil_c}` and `%{msil_ll}` also round-trip every assembly through the .NET ildasm and ilasm at the version msil/utils/tools/msil-tools.proj pins (MsilILAsmVersion) from the NuGet global-packages folder (a missing one is a configuration error naming the version) (`msil-verify.py --roundtrip`; the listings must match) and run the reassembled image against the same `.expected` (Design.md 5.5; not the Framework ildasm, which prints infinite constants as `inf`) |
| `msil_wsl_ilasm` | unset | with `msil_runner=wsl`: `%ilasm` runs this Linux ilasm (a Windows path) inside WSL through `msil-run.py --tool --runner wsl`, which stages an executable copy; `nuget` picks the newest NuGet `runtime.linux-x64.Microsoft.NETCore.ILAsm` |
| `msil_ilasm`, `msil_ildasm`, `msil_dotnet`, `msil_ilverify`, `msil_peverify` | auto | tool path; empty disables the tool; `msil_ilasm=nuget` picks the newest NuGet `runtime.<rid>.Microsoft.NETCore.ILAsm` |
| `msil_jitall` | `<build>/tools/msil/jitall` | jitall directory; empty disables jitall |
| `msil_mdcanon` | `<build>/tools/msil/mdtools`, which lit builds on configuration with `msil/utils/mdtools/build-mdtools.py` (only when a source changed; a failed build is a warning, and a configuration error under `msil_require_verify=1`) | the directory of `mdcanon.dll` and `mdcanon.runtimeconfig.json` (M16, plan 5.12.2): a named one is used as it is, and one without those files is a configuration error; empty disables mdcanon. The host's dotnet runs it, also with `msil_runner=wsl` (feature `msil-mdcanon`; `%msil_mdcanon`, `%msil_canon`) |
| `msil_timeout`, `msil_mem_limit_mb` | `60`, `4096` | limits for every child process, the value of `%{msil_limits}` since M24 (a test REDEFINEs that, and every leg keeps these defaults) |
| `msil_wsl_distro` | `Ubuntu` | WSL distribution of `msil_runner=wsl` |
| `msil_pipeline` | `obj` (since M23; `asm` before) | how `%{msil_c}` and `%{msil_ll}` build (feature `msil-pipeline=<p>`): `obj` (M20) as a one-source `%{msil_prog}` through `clang -c` (`llc -filetype=obj`) and `msil-ld`'s image; `asm` with `clang -S` (llc) and `ilasm -dll`, the oracle route; `lto` as a one-source `%{msil_prog}` through `clang -flto -c` and `msil-ld` (M14), `%{msil_ll}` on llc text. `%{msil_prog}` uses `obj` under `asm` and `obj`, `lto` under `lto` (feature `msil-prog-pipeline=<p>`) |
| `msil_link_output` | `pe` | what `msil-ld` writes for `%{msil_prog}` (feature `msil-link-output=<x>`): `pe`, the program image (M20); `il`, ILAsm text (`--lto-emit-asm`) that `ilasm -exe` assembles, only under `lto` (a configuration error under `asm` and `obj`; the default in M14-M19) |
| `msil_equiv` | `0` | `1` (M20, feature `msil-equiv`): the composites also run the equivalence oracles, O3 and O6 under `obj`, O4 under `lto` with `pe` ("What runs" above; `%msil_equiv`); a configuration error under `asm` and under `lto` with `il`, and when neither `llvm-cil-dump` nor `mdcanon` is there |
| `msil_scale_tests` | `0` | `1` (M20, feature `msil-scale-tests`): the tests at the CLR's per-type limits run (`M2/00-link/spill-limits.test`); `lit-legs.ps1`'s `net8` leg sets it (its `obj` leg before M23), and since M24 its `-Quick` leg `scale` |
| `msil_references` | `none` | M21, feature `msil-ref=<none\|net48\|net8\|net10\|path>`: the reference assemblies of every MSIL link, `%{msil_ref_flags}` (`-Wl,--reference=<dir>`; "What runs" above has the packs, `$MSIL_REF_NET48`, `$MSIL_REF_NET8` and `$MSIL_REF_NET10`, and the configuration errors); `none` binds through `msil-ld`'s built-in `[mscorlib]` table. With references, O3 and O4 allow `scopes`; with `net8`, `net10` or a path to a .NET pack (handled as `net<N>`), `%msil_verify` verifies against the pack and skips PEVerify, and `msil_pipeline=lto` with `msil_equiv=1` is a configuration error |
| `msil_ld`, `msil_ar`, `msil_nm` | `<build>/bin/msil-ld`, `llvm-ar`, `llvm-nm` | the tree's linker, archiver and symbol lister (also `$MSIL_LD`, `$MSIL_AR`, `$MSIL_NM`), never ones from `PATH`: the Visual Studio `llvm-ar` cannot index this LLVM's bitcode. A named path that does not exist is a configuration error; empty disables the tool |
| `msil_cil_dump` | `<build>/bin/llvm-cil-dump` | the tree's ECMA-335 dumper (M17, plan 5.12.2; also `$MSIL_CIL_DUMP`), never one from `PATH`: feature `msil-cil-dump`, `%msil_cil_dump`, and `%msil_canon` is `llvm-cil-dump --canonical` when it is found (else the `mdcanon` command). A named path that does not exist is a configuration error; empty disables it. Under `msil_require_verify=1` a missing `llvm-cil-dump` (the tree's never built, or a named path that does not exist) and a disabled one (`--param msil_cil_dump=` or an empty `$MSIL_CIL_DUMP`) are configuration errors that name `llvm-cil-dump` and `msil_require_verify=1`; without it `%msil_canon` falls back to `mdcanon` |
| `msil_require_link` | `0` | `1` (every gate leg): a missing `msil-ld` or `llvm-ar` is a configuration error, and so is an `M2/` that cannot run; `msil_pipeline=lto` requires both as well |
| `msil_require_hosted` | `0` | `1` (M24; every lit leg): a hosted directory without the triple's C headers (feature `msil-hosted`), or on a Linux triple under `msil_native_oracle=required` without E7h (feature `msil-linux-hosted-oracle`), is a configuration error naming what is missing instead of UNSUPPORTED |
| `msil_require_csc` | `0` | `1` (M22; `lit-legs.ps1`'s `net8` passes it since M23): a missing csc of the newest .NET SDK (`%msil_csc`, feature `msil-csc`) is a configuration error instead of an UNSUPPORTED `csharp-consumer` |
| `msil_also_run` | empty | M23, feature `msil-also-run`: `<major>[+tc0][,...]`, more runtimes for jitall and the run of every composite's verified image ("What runs" above); a malformed or repeated entry, and under `msil_require_exec=1` a runtime the runner lacks, is a configuration error |
| `msil_corpus_dir` | `$MSIL_CORPUS_CACHE`, else `<repo>\..\llvm-msil-scratch\corpus-cache` (Windows) or `~/.cache/msil-corpus` | M23: the cache of `msil/utils/corpus/fetch.py` (features `msil-corpus`, `msil-corpus-<name>`, substitution `%{msil_corpus}`); empty disables the corpus |
| `msil_require_corpus` | `0` | `1` (M23, the corpus legs): a missing or stale stamp, or an entry the stamp lacks and `msil_corpus_skip` does not name, is a configuration error naming `fetch.py --cache <dir>` |
| `msil_corpus_skip` | empty | M23: comma list of manifest names left out on purpose (the legs pass `$MSIL_CORPUS_SKIP`); their tests are UNSUPPORTED with a note, and a name the manifest lacks is a configuration error |
| `msil_glibc_sysroot` | `$MSIL_GLIBC_SYSROOT`, else `<repo>\..\llvm-msil-scratch\glibc-sysroot` on Windows when it holds `usr/include/stdio.h`; empty disables it | a glibc sysroot with headers, as `msil/utils/make-glibc-sysroot.sh` makes it, for the hosted tests of `M2/09-hosted/` (feature `msil-glibc-sysroot`, substitution `%{msil_glibc_sysroot}`; M15) and, since M24, for hosted directories on the Linux triple: their headers (`%{msil_hosted_cflags}`, feature `msil-hosted`) and the E7h oracle, which also needs the sysroot's `usr/lib/x86_64-linux-gnu/crt1.o`, `crti.o`, `crtn.o`, `libc_nonshared.a` and `libc.so` (feature `msil-linux-hosted-oracle`). A value given explicitly, as the `hosted` leg and the legs that run `M3/` for the Linux triple give it, without `usr/include/stdio.h` is a configuration error |
| `msil_require_portable` | `0` | `1` (P-1a; the portable legs and the P-steps' gate steps): a missing portable toolchain (feature `msil-portable`) or portable helper archive (feature `msil-portable-builtins`) is the configuration error `msil_require_portable=1, but ...` instead of UNSUPPORTED, and since P-1b so is a missing portable sysroot (feature `msil-portable-sysroot`) |
| `msil_portable_sysroot` | `<the build>/lib/clang-runtimes/msil64-unknown-dotnet` (beside the `bin/` that holds clang) | P-1b, plan 5.19.3: the portable sysroot that `msil/utils/build/build-libc.py` installs; feature `msil-portable-sysroot` when it holds `include/stdio.h`, `lib/msil64-unknown-dotnet/c.dll` and `lib/msil64-unknown-dotnet/libm.a`, and substitution `%{msil_portable_libc_cflags}`. A missing default is UNSUPPORTED for the tests that need it (a configuration error under `msil_require_portable=1`); a value given explicitly that lacks those files is always a configuration error |
| `msil_require_x86` | `0` | `1` (P-1a; `portable-smoke`): missing 32-bit starts (feature `msil-dotnet-x86`) are the configuration error `msil_require_x86=1, but ...`, so `guard-x86` is never silently UNSUPPORTED |
| `msil_probe_cache` | `<build>/tools/msil/test/probe-cache.json` | M24, plan 5.17.10: the file in which the probes that start a process keep their results (clang's `-print-file-name=include`, `dotnet --list-runtimes`, the NuGet global-packages folder, `dotnet --list-sdks` for `%msil_csc`, `ilverify --version`, the WSL dotnet and `msil_wsl_ilasm` probes, the compile of E7's `start.o`), each under a key of the path, size and mtime of every file it depends on, the parameters that select it and the environment variables it reads, with the SHA-256 of `lit.cfg.py` for the whole file; a probe whose key differs runs again and the file is rewritten atomically. lit notes `probe cache: hit` or `probe cache: miss (<reason>)`; empty disables the cache |

Tool search order: `--param msil_<tool>=PATH`, `$MSIL_<TOOL>`, the value CMake
found, well-known places (the .NET Framework ilasm, and the ildasm of the
Windows SDK's NETFX 4.x Tools next to PEVerify, on Windows), `PATH`, then the
NuGet global-packages folder (`dotnet nuget locals global-packages --list`)
for ilasm and ildasm (`runtime.<rid>.Microsoft.NETCore.ILAsm` / `.ILDAsm`),
`~/.dotnet/tools` for ILVerify and the Windows SDK for PEVerify.

Features: `msil-exec`, `msil-ilasm`, `msil-dotnet`, `dotnet-runtime-<N>` (of
the runner), `msil-ld` and `msil-ar` (the tree's `msil-ld` and `llvm-ar` were
found), `msil-pipeline=<asm|lto|obj>`, `msil-prog-pipeline=<obj|lto>` (the
pipeline `%{msil_prog}` uses: `obj` under `asm` and `obj` since M20, `lto`
under `lto`; see "What runs"), `msil-link-output=<pe|il>`, `msil-equiv` and
`msil-scale-tests` (M20), `msil-ref=<none|net48|net8|net10|path>` (the
value of `msil_references`) and `msil-refpack=<net48|net8|net10>` (that
reference pack was found; M21), `msil-refs-netfx` (a Windows host has the
.NET Framework 4.8 implementation assemblies `mscorlib.dll` and `System.dll`
for `%{msil_refs_netfx}`; MC-1), `msil-csc` (the newest .NET SDK's csc was
found, for `%msil_csc`; M22), `msil-also-run` (`msil_also_run` names a
runtime; M23), `msil-corpus` and `msil-corpus-<name>` (the corpus cache's
stamp matches the manifest, and the tree `<name>` is in it; M23),
`msil-ilverify`, `msil-peverify`, `msil-ildasm`
(msil-verify.py runs its neutralized pass), `msil-jitall` (jitall.dll is
built and the runner has a runtime), `msil-mdcanon` (mdcanon.dll is built and
the host's dotnet has a runtime for it; M16), `msil-cil-dump` (the tree's
`llvm-cil-dump` was found, so `%msil_canon` is `llvm-cil-dump --canonical`;
M17), `msil-netfx`,
`msil-run-netfx`, `msil-wsl`, `msil-wsl-ilasm`, `msil-roundtrip`,
`msil-native-oracle`, `msil-native-rtlib` (the compiler-rt builtins were
found), `msil-linux-sysroot` (a complete `msil_linux_sysroot`),
`msil-linux-oracle` (E7 can run: the sysroot with `libgcc_s.so.1`,
`ld.lld`, clang with the X86 target and a compiled `start.o`),
`msil-registered-target`, `msil-ld-lld` and `msil-lld-link` (`%ld_lld` and
`%lld_link` were found, for tests that build native libraries; M15),
`msil-glibc-sysroot` (a glibc sysroot with headers, `msil_glibc_sysroot`;
M15), `msil-ucrt-headers` (a directory of `INCLUDE` holds `corecrt.h`; M15),
`msil-hosted` (the triple's C headers for hosted directories: the glibc
sysroot on the Linux triple, `msil-ucrt-headers` on a Windows one; M24),
`msil-linux-hosted-oracle` (E7h can run: the glibc sysroot also holds its
start files and libraries, and `ld.lld` was found; M24),
`msil-linux-rtlib` (native compiler-rt's builtins for the hosted Linux
oracle were found, `msil_linux_rtlib`; M25),
`msil-portable` (in every lit run, whatever the triple: the build's clang
and `msil-ld` link a `-nostdlib -ffreestanding` program for
`msil64-unknown-dotnet`; the probe cache keeps both answers while clang and
`msil-ld` are unchanged; P-1a), `msil-portable-builtins` (the portable
helper archive `<resource dir>/lib/msil64-unknown-dotnet/libclang_rt.builtins.a`
exists and `-print-libgcc-file-name` names it; P-1a),
`msil-portable-sysroot` (the portable sysroot `msil_portable_sysroot` holds
`include/stdio.h`, `c.dll` and `libm.a`; P-1b), `msil-dotnet-x86`
(Windows with the local runner: `%ProgramFiles(x86)%\dotnet\dotnet.exe`
with Microsoft.NETCore.App 8.x and 10.x, and the 32-bit .NET Framework
`clr.dll`; the 32-bit starts of `Portable/00-freestanding/guard-x86`; P-1a),
`msil-triple-portable` and `msil-triple-msil64` (`msil_triple` is the
portable triple; P-1a),
`msil-triple=<triple>`, and `msil-triple-windows` / `msil-triple-linux`. The
last two follow the effective triple, not the host: the WSL runner executes a
linux triple from Windows, so a Windows-only P/Invoke test says
`REQUIRES: msil-triple-windows`, not `system-windows`.

Substitutions: `%msil_triple`, `%clang_msil`, `%llc_msil`, `%clang_native`,
`%ilasm` (ilasm with `-nologo -quiet -pe64 -x64` under the limits; callers add
`-dll` or `-exe` and `-output=`), `%dotnet`, `%msil_exec` (msil-run.py),
`%msil_verify` (msil-verify.py, with `--ildasm`/`--ilasm` when ildasm was
found), `%msil_jitall` (msil-jitall.py, with `--runner wsl` under
`msil_runner=wsl`), `%msil_roundtrip` (`msil-verify.py --roundtrip` with the
.NET ildasm and ilasm), `%msil_mdcanon` (M16: `mdcanon` on the host's dotnet,
under the limits of `msil-run.py --tool`; add the options and files),
`%msil_cil_dump` (M17: the tree's `llvm-cil-dump` on the host under the same
limits), `%msil_canon` (the canonical listing a test compares:
`%msil_cil_dump --canonical` when the feature `msil-cil-dump` is present, from
M17, else the `%msil_mdcanon` command; a missing tool is a placeholder, so a
test that runs them needs `REQUIRES: msil-cil-dump` or `msil-mdcanon`),
`%msil_inputs`, `%{msil_cflags}` (`-std=gnu17 -ffreestanding
-Werror=return-type -I msil/test/Inputs`; in a hosted directory, since M24,
`-std=gnu17 -Werror=return-type -I msil/test/Inputs %{msil_hosted_cflags}`),
`%{msil_native_ldflags}` (`-lm`
when the native triple is not Windows: glibc keeps the C math library out of
libc and clang does not add `-lm` for C; `"-l<path>.lib"` of the compiler-rt
builtins for MSVC triples when `msil_native_rtlib` found them; else empty;
the native-oracle legs put it after the source, and `update-expected.py`
follows the same rule), the E7 pieces `%{msil_linux_cc}` (clang
`--target=x86_64-unknown-linux-gnu -fno-pic`), `%{msil_linux_ld}` (`ld.lld
-dynamic-linker /lib64/ld-linux-x86-64.so.2 --as-needed <start.o>`),
`%{msil_linux_libs}` (the sysroot's `libm.so.6`, `libc.so.6` and
`libgcc_s.so.1`), `%{msil_linux_exec}` (`%msil_exec --native --runner wsl
--wsl-distro <distro> --expect-os linux`) and `%{msil_e7_args}` (`--clang
<clang> --linux-sysroot <sysroot> --wsl-distro <distro> --ld-lld <ld.lld>`:
lit's own E7 configuration as `update-expected.py --os linux` options, so a
test that runs `update-expected.py` uses the clang, sysroot, WSL distribution
and ld.lld that enabled `msil-linux-oracle` and not the script's defaults; an
absent sysroot or ld.lld is a `*-not-found` placeholder), `%ld_lld` and
`%lld_link` (the tree's linkers, else `PATH`, else the Visual Studio LLVM's),
`%{msil_c}`, `%{msil_ll}`,
`%{msil_c_O0}` .. `%{msil_c_Oz}` and `%{msil_ll_O0}` .. `%{msil_ll_O3}`.
Since P-1a (plan 5.18.10 PX1): `%msil_portable_triple`
(`msil64-unknown-dotnet`), `%clang_portable` and `%llc_portable` (the tree's
clang with `--target=msil64-unknown-dotnet`, llc with
`-mtriple=msil64-unknown-dotnet`), `%{msil_portable_cflags}` (`-nolibc
-ffreestanding`: the link drops `-lc` and keeps the helper archive; the
links of `Portable/00-freestanding`), `%msil_dotnet_x86` (`msil-run.py
--expect-os windows %{msil_limits} --dotnet <the 32-bit dotnet.exe>`, or
`dotnet-x86-not-found`; the test adds `--runtime-major 8` or `10`, which
writes a runtimeconfig for that major with `rollForward` `LatestPatch`) and
`%msil_set_32bitreq` (`msil-run.py --set-32bitreq IN OUT`, a copy of an
image with the CorFlags bit `32BITREQUIRED` set, for the 32-bit .NET
Framework start of `%msil_exec --netfx`). Since P-1b (plan 5.19.3):
`%{msil_portable_libc_cflags}` (`--sysroot="<msil_portable_sysroot>"`,
quoted, forward slashes: the sysroot's headers, `c.dll` through the default
`-lc` and the empty `libm.a`; the flags of `Portable/01-libc` and
`Portable/90-loud`), while `%{msil_portable_cflags}` keeps the freestanding
flags.
For programs of several files (M14): `%msil_ld` (`msil-ld` under
`msil-run.py --tool` limits), `%msil_ar` and `%msil_nm` (the tree's `llvm-ar`
and `llvm-nm`), `%msil_prog_build` (`msil-prog.py` with the tools, the triple,
`%{msil_cflags}`, `%{msil_ldflags}` and `%{msil_native_ldflags}`; add
`--level`, `--workdir` and the inputs), the placeholders `%{msil_srcs}`
(default `%s`), `%{msil_stock_srcs}`, `%{msil_archives}` and `%{msil_libs}`
(default empty), `%{msil_native_libs}` (default empty: link arguments of
both builds, `msil-prog.py --native-lib`; M15) and `%{msil_deps}` (default
empty: files that verification, the force-JIT and every run get next to the
program, passed as `--dep %{msil_deps} --`; M15), `%{msil_ldflags}` (the
MSIL link's flags: empty on Windows triples and
`--sysroot=<msil_linux_sysroot>` on Linux triples since M15,
`-nodefaultlibs` in M14; since M21 followed by `%{msil_ref_flags}`), the
placeholder `%{msil_ref_flags}` (M21: `-Wl,--reference=<dir>` under
`msil_references`, else empty; a test with references of its own
`REDEFINE`s it), `%{msil_ref_dir_net48}`, `%{msil_ref_dir_net8}` and
`%{msil_ref_dir_net10}` (M21: the quoted pack directory, else the
placeholder `msil-ref-dir-<name>-not-found`, so a test that uses one says
`REQUIRES: msil-refpack=<name>`), `%{msil_refs_netfx}` (MC-1:
`-Wl,--reference=` for the .NET Framework 4.8's `mscorlib.dll` and
`System.dll` of `%WINDIR%/Microsoft.NET/Framework64/v4.0.30319`, else the
placeholder `msil-refs-netfx-not-found`; a test uses it as `REDEFINE:
%{msil_ref_flags} = %{msil_refs_netfx}` with `REQUIRES: msil-refs-netfx`),
the composites `%{msil_prog}` (every level of
`msil_opt_levels`) and `%{msil_prog_O0}` .. `%{msil_prog_Oz}`,
`%{msil_prog_fail_O0}` .. `%{msil_prog_fail_Oz}` (`not` and the build of
that level only, for named diagnostics) and `%{msil_det}` (`msil-prog.py
--det` at `-O2` in `%t.det.d`), and `%{msil_glibc_sysroot}` (the quoted
glibc sysroot of the hosted tests, else `glibc-sysroot-not-found`; M15).
Since M20: `%msil_equiv` (`msil/utils/msil-equiv.py --canon '<%msil_canon>'
--allowed msil/utils/equiv-allowed.txt`; add `--oracle O3|O4`, `--test %s`,
the `--allow <name>` options of the comparison and the two images, and
`--ilasm '%ilasm'` when an operand is `--lto-emit-asm` text) and
`%{msil_llc}` (the tree's llc, which `%{msil_ll}` runs under `obj`).
Since M21: `%msil_check_mscorlib_safe` (`msil/utils/check-mscorlib-safe.py
--msil-ld <msil-ld> --ilasm <ilasm> --runtimes <runtimes>` with the limits
and the dotnet and WSL options of the run; the runtimes are, with the local
runner, `netfx` where the .NET Framework is installed, `net8` and `net10`
where installed, and always the leg's own runtime `net<N>`
(`msil_dotnet_runtime`, or the default one), so the list is never empty
where `msil-exec` holds (a host with only .NET 9 runs the probe on
`net9`), and with the WSL runner `wsl-net<major>` of the programs' runtime;
callers add `--out DIR` and optionally `--table FILE`).
Since M22: the placeholder `%{msil_shlibs}` (default empty; "What runs"),
which `%msil_prog_build` passes as `--shlibs='%{msil_shlibs}'` (an explicit
`--shlibs=` later on a command line overrides it), and `%msil_csc`
(`msil/utils/jitall/build-jitall.py --dotnet <dotnet> --csharp`; add `SRC
--out EXE`, `--reference DLL`, `--refs net8|net48` and `--unsafe`).
Since M23: `%{msil_corpus}` (the corpus cache with `/` separators and no
quotes, for `%{msil_srcs}` and `%{msil_archives}`; `msil-corpus-not-found`
without a cache), the placeholder `%{msil_copts}` (default empty; extra
compile flags of both builds of `%{msil_prog}` and `%{msil_det}` and of every
build of `%{msil_c}` on every pipeline, never of `%{msil_ll}`),
`%{msil_expect}` (the expected-file stem of every composite's runs, default
`%S/%{s:stem}`), and `%{msil_also_run_check}` with the placeholder
`%{msil_also_run_image}` (default `msil-also-run-image-not-set`) for tests
with explicit RUN lines: such a test REDEFINEs `%{msil_also_run_image}` to its
image and appends `%{msil_also_run_check}` after its main FileCheck, which
adds one jitall, one run and one `FileCheck --match-full-lines` per
`msil_also_run` entry and nothing without the parameter ("What runs"; the
three trap tests of `M1/` use it).
Since M24: `%{msil_limits}` (`--timeout <msil_timeout> --mem-limit-mb
<msil_mem_limit_mb>`, inside every command that takes the limits; "What
runs"), `%{msil_hosted_cflags}` (`--sysroot=<msil_glibc_sysroot>` on Linux
triples, else empty; the end of a hosted directory's `%{msil_cflags}`), the
placeholders `%{msil_oracle_flags}` (default empty, `--hosted` in a hosted
directory: the native oracle's options), `%{msil_expected_rule}` and
`%{msil_netfx_skip}` (default empty; "Adding a test"), the loud
composites `%{msil_prog_loud_O0}` .. `%{msil_prog_loud_Oz}`, and
`%msil_steps` (`msil/utils/msil-steps.py %{msil_limits}`; each
`--step=NAME` is followed by its command line).
Since M25: `%{msil_linux_rtlib}` (the quoted archive of `msil_linux_rtlib`,
else `linux-rtlib-not-found`, so a test that uses it says
`REQUIRES: msil-linux-rtlib`); `%{msil_e7_args}` ends with `--linux-rtlib`
and that archive, or `auto` or `none` when lit found none, so
`update-expected.py --os linux` in a test uses the same archive; and on a
Linux triple with the archive `%msil_prog_build` passes
`--linux-rtlib=<archive>`, which `msil-prog.py` uses only in a hosted
native build.
Since M27: the placeholders `%{msil_run_opts}` (default empty;
`msil-run.py` options of every run of a composite's program and of
`%{msil_also_run_check}`, after `--out` and before the run's dependency
options and the image) and `%{msil_run_args}` (default empty; the
program's arguments after the image), "What runs". No placeholder name is
a substring of another (lit's `REDEFINE:` rule).
Everything works in lit's internal shell.

## Transcripts

`msil-run.py` writes the program's stdout, then one status line. Every run of
CRs before an LF (`\r+\n`) becomes a single LF, in program output on every
runner (local, `--native`, `--netfx`, WSL) and in `.expected` files alike,
both in `msil-run.py` (`--out`, `--expect`) and in `update-expected.py`
(written files and `--check`). The rule is idempotent, so `puts("a\r")`
gives the transcript `a\n` on Windows (text-mode stdout writes `a\r\r\n`)
and on Linux (`a\r\n`), and the `.expected` file survives being committed
with `eol=lf` (`msil/.gitattributes`). The status lines are:

| Status | Meaning |
|---|---|
| `[exit N]` | exit status N with 0 <= N <= 255 |
| `[exit N: outside 0..255]` | any other exit status: Linux would truncate it, so it never matches (D37); Windows exception codes print as `0xC0000005` |
| `[unhandled exception: T]` | the CLR reported an unhandled exception of type T (same on every OS) |
| `[failfast]` | a managed program ended in `Environment.FailFast` (M24): exit status 0x80131623 on Windows (the .NET Framework, .NET 8 and .NET 10), signal 6 after a stderr line that starts with `Process terminated.` on POSIX and in WSL; a `--native` program's `abort()` stays `[signal 6]` |
| `[signal N]` | killed by signal N (POSIX) |
| `[timeout]` | still running after the timeout |
| `[memory limit]` | hit the memory cap |

`[no newline at end of output]` precedes the status when stdout does not end
in a newline. `<stem>.<os>.expected` wins over `<stem>.expected`; `<os>` comes
from the target triple, because the triple decides `sizeof(long)` and the
import libraries (lit passes it as `--expect-os`; msil-run.py's own default
is `linux` under `--runner wsl`, else the host's OS). `msil-run.py
--stderr-out FILE` (M24) also writes the program's stderr, under the same
newline rule, to FILE whenever the program ran, for the FileCheck of a loud
failure's message.

A program that the dotnet host or CoreCLR does not start at all (a missing
framework, an invalid runtimeconfig.json, 'Failed to create CoreCLR') is a
configuration error (exit status 2) on every OS, never a status line: Linux
keeps only 8 bits of the host's HRESULT (150 for a missing framework) and
CoreCLR exits with 137 there. An out-of-memory start-up failure is
`[memory limit]`.

## Verification policy (plan D21)

`msil-verify.py` runs two passes, and an error in either fails the test.

1. The assembly itself. An ILVerify error passes only when an entry of
   `msil/utils/ilverify-allowed.txt` matches its code and its message (`CODE:
   MESSAGE`, both full-match regular expressions): `Unverifiable` (localloc,
   cpblk, initblk), `InitLocals` (`.locals` without init), `StackByRef` only
   as `[found Native Int] Expected ByRef on the stack.` (an int32, int64 or
   float64 address fails, also on Linux without PEVerify) and
   `UnmanagedPointer` (ldarg/ldloc of an argument or local declared `void*`;
   no Phase-1 construct produces it, D2, but D21 lists it for phase-3 typed
   signatures). On Windows PEVerify fails on any message except the
   unverifiable-by-design ones and exactly `[found Native Int][expected
   unmanaged pointer] Unexpected type on the stack.` (the native int addresses
   of `System.Buffer::MemoryCopy` for MEMMOVE, D15). ILVerify cannot verify
   `calli` ('ImportCalli not implemented' is a note). Two PEVerify reports
   come from shapes that D12 and D2 always produce, and both need the ildasm
   listing of pass 2 (plan section 12, 'D21 and M0.b item (7) refined'):
   `Cannot modify an imaged based (RVA) static` passes only where the listing
   shows `ldsflda valuetype '<msil>image_t' '<msil>image'` or, since M20,
   `ldsflda valuetype '<msil>relocs_t' '<msil>relocs'` at the reported offset
   (the image copy and the relocation table of the loop in `<Module>::.cctor`,
   and since M22 the image copy in `'<msil>Data'::.cctor`, the first phase of a
   library; any other RVA field fails), and every PEVerify error in a method that
   contains `ldftn` (a function address used as a native int, which PEVerify
   types as a method pointer) is a note, because pass 2 verifies that method
   again. Without ildasm both fail.
2. A neutralized copy. ILVerify does not follow control flow out of a block
   with an error, and PEVerify stops at the first error of most kinds, so in
   pass 1 an allowed construct hides the errors behind it (a type error after
   the localloc frame or after the image ldsflda, say). msil-verify.py
   disassembles the assembly with ildasm, rewrites it so that nothing allowed
   is left (`.locals init`; localloc becomes a pop and a zero; `ldftn` and the
   `ldsflda` of the image and of the relocation table become `ldc.i4.0;
   conv.i`, a native int as the code uses them; cpblk, initblk, ldind, stind
   and calli become calls of `'<msil-verify>...'` stubs that take every
   address as native int and check the sizes, values and arguments too, for
   example `cpblk(native int, native int, int32)`; short branches become
   long), reassembles it with ilasm in a private directory and runs ILVerify
   and PEVerify on it with no allowance except PEVerify's MemoryCopy message.
   Offsets in its messages refer to the copy: `--keep-copy DIR` keeps it.

Exception clauses (M27, plan 5.17.16, the filter half of D21's Phase 3
part; M32 adds fault clauses): the setjmp wrappers' whole-body `.try` with
its `filter` and handler blocks, left by `leave` or `leave.s`, adds nothing
to pass 1, which accepts no new ILVerify code or PEVerify message for it,
and `ilverify-allowed.txt` has no entry for it (only a comment that names
the part). In pass 2 every clause stays as ildasm prints it (the scoped
`.try { } filter { } { }` lines), `leave.s` becomes `leave` like every
short branch, `endfilter` stays, and no replaced instruction or pending
prefix moves across a `.try`, `filter`, `fault`, `finally`, `catch` or
brace line; `-v` counts `.try block kept`. A verifier message on such a
method is a defect, or a new D21 question for the user, never an
allowance. `harness/verify-eh-filter.test` and
`verify-eh-filter-masked.test` pin both passes.

MSILStackCheck (in the backend) and jitall check stack depths, `.maxstack`
and what the JIT rejects, but not stack types, which the JIT mostly accepts
silently (plan section 9); only the verifiers check those, and native
int/int64 mixing only PEVerify, so that check exists on Windows only.
`--param msil_require_verify=1` (every gate) turns a missing ILVerify, ildasm
or (Windows) PEVerify into a configuration error.

Libraries (M22): `--dep-dir DIR` (repeatable) treats every file directly in
DIR as a `--dep` file, ILVerify references and copies next to the assembly
for PEVerify; a missing or empty directory adds nothing. `--also-verify-deps`
runs both passes on each managed file of those directories too, with the
other files and the `--dep` files as its dependencies, prefixes its messages
with the file name and prints `msil-verify: also verified <files>`; it is a
usage error with `--roundtrip`. The composites pass both with the build's
`shlib/` directory, so every library of `%{msil_shlibs}` is verified with its
program.

## The equivalence allow-list (`msil/utils/equiv-allowed.txt`)

The equivalence oracles of "What runs" (M20, plan 5.12.6) compare canonical
listings exactly, except for what an entry of `msil/utils/equiv-allowed.txt`
lets them ignore. Each entry is one line, `<name> <option>... #
<justification>`, whose options are `%msil_canon`'s (`llvm-cil-dump` and
`mdcanon` implement them alike); a comparison passes the names it allows
(`%msil_equiv --allow <name>`), and `msil-equiv.py` takes the options from the
file. A `skip <oracle>[@<triple>][:<level>] <test path> <reason>` line, whose
oracle is `O3` or `O4` (or, since M21, `O6`), names a test whose difference no
entry removes (a repository-relative path; one that ends in `/` covers a
directory): for O3 and O4 that test builds no equivalence image and
`%msil_equiv` prints `<oracle> skipped: <reason>`; for O6 `msil-verify.py
--md-baseline ... --equiv-skip <file> --test <path>`, which reads the line
with `msil-equiv.py`'s parser, prints `O6 skipped: <reason>` and compares no
PEVerify messages. Every other check of the test still runs, and a line
covers its own oracle only. A line that names an MSIL triple
(`@<triple>`) or a level (`:<level>`, one of `O0`, `O1`, `O2`, `O3`, `Os` and
`Oz`) covers the test only when the build has that triple and level: the
composites pass the test's `--triple` and `--level` to `msil-equiv.py` and
`msil-prog.py --equiv-skip`, which match alike. A line that names neither
covers every triple and level; a triple that does not end in `-msil`, another
level or another oracle is a usage error (exit 2; plan section 12, 'Plan
5.12.6 amended (`skip` lines)'). Lines that start with `#` are comments. A
new entry or `skip` line needs a justification here and in the file, and a
self-test in `harness/equiv/` for an entry.

Every line of the file:

| Line | Option | Allowed in | Why |
|---|---|---|---|
| `assembly-hash` | `--assembly-hash=ignore` | O3, O4 | `msil-ld` writes the Assembly row's hash algorithm as SHA1 (0x8004), as the C# compiler does; ilasm writes 0 without a `.hash algorithm` directive, which `-S` and `--lto-emit-asm` text never print |
| `ilasm-params` | `--params=drop` | O3, O4 | ilasm adds a Param row per parameter (`A_<n>` when unnamed, `args` on the entry point, `A_0` on P/Invoke stubs); the compiler and `msil-ld` write none, and the dropped rows have flags 0 and no marshalling or constant |
| `ilasm-initlocals` | `--initlocals=ignore-without-locals` | O3, O4 | both ilasms keep an explicit `.maxstack` below 8 on a small body without `.locals` and exception clauses by writing a fat header with `InitLocals` set; the compiler and `msil-ld` never set it (D13), and bodies with locals compare as they are |
| `snan-quiet` | `--snan=quiet` | O3, O4 | both ilasms quiet float32 signaling-NaN constants (`ldc.r4`), while the encoder and `msil-ld` keep their bits; float64 operands, constants and data bytes compare as they are |
| `pinvoke-module` | `--pinvoke-module=strip` | O3 | `-S` binds P/Invokes through the frozen D14 table, `msil-ld` through the native libraries with their own module names (Q13), so ImplMap scopes and ModuleRef rows differ; entry names, flags and signatures compare as they are |
| `pinvoke-access` | `--pinvoke-access=ignore` | O3 | `-S` prints standalone P/Invokes `public`, `msil-ld` writes its stubs `assembly`; only the member access of methods with `PinvokeImpl` is ignored |
| `scopes` | `--scopes=strip` | O3, O4, only when `msil_references` is not `none` (M21) | `-S` and `--lto-emit-asm` text print `[mscorlib]`, while the reference legs bind the base class library to the reference packs |
| `skip O3 msil/test/M1/07-globals/alias.c` | | | aliases: `-S` gives the function aliases `chain_alias`, `pub_alias` and `weak_alias` forwarding methods and replaces the data aliases by their aliasees, while the object's ALIAS symbols share the aliasee's method and give `counter_alias` and `table_alias` address fields of their own (plan 5.8.10) |
| `skip O3 msil/test/M1/07-globals/weak-undefined.c` | | | `extern_weak`: `-S` folds the `extern_weak` declarations to null with no field, while `msil-ld` gives the object's UNDEFINED WEAK symbols zero fields (`'<msil>fn_maybe'`, `weak_data`) and zero bytes in the image, which the code then loads (plan 5.8.10, 5.9.6 step 3) |
| `skip O6 msil/test/M1/07-globals/alias.c` | | | aliases: `msil-ld`'s image has the address fields `counter_alias` and `table_alias` of the object's ALIAS symbols, which the `-S` build replaces by their aliasees (plan 5.8.10), so PEVerify `/md` reports them (`0x8013129D` on `'<Module>'::'counter_alias'` and `'table_alias'`, at `-O0` and `-O2`) and not for the baseline, on a host where it reports every `<Module>` field of both images (M21; M20's post-commit `obj` leg) |
| `skip O6 msil/test/M1/07-globals/weak-undefined.c` | | | `extern_weak`: `msil-ld`'s image has the zero fields `'<msil>fn_maybe'` and `weak_data` of the object's UNDEFINED WEAK symbols, which the `-S` build folds to null with no field (plan 5.8.10, 5.9.6 step 3), so PEVerify `/md` reports them (`0x8013129D`, at `-O0` and `-O2`) and not for the baseline, on a host where it reports every `<Module>` field of both images (M21) |
| `skip O3 msil/test/M1/10-calls/rust-shaped.ll` | | | aliases: `llc`'s text gives the `unnamed_addr` alias `sum_b` a forwarding method that calls `sum_a`, while the object's ALIAS symbol shares `sum_a`'s method (plan 5.8.10) |
| `skip O3@x86_64-pc-windows-msvc-msil:O2 msil/test/M1/11-programs/crc32.c` | | | `unnamed_addr` C strings: at `-O2` on the Windows triple, `msil-ld` shares the equal STRINGS segments of the comdat string literal `'??_C@_0BB@JCEFLFJE@0123456789abcdef?$AA@'` and `put_hex.digits` (plan 5.9.9 rule 6), while `-S` keeps Phase 1's layout with one copy of each (plan 5.8.10), so the image's `.data` is 32 bytes smaller (1776 bytes against 1808) and every later field offset differs; at `-O0` `put_hex.digits` is not `unnamed_addr`, and on the Linux triple ConstantMerge folds the private literal into `put_hex.digits`, so there both sides are equal and O3 runs |
| `skip O4 msil/test/M1/07-globals/alias.c` | | | aliases: the LTO object keeps the data aliases `counter_alias` and `table_alias` as ALIAS symbols with address fields of their own, which the image stores and loads, while the `--lto-emit-asm` text replaces them by their aliasees (plan 5.8.10) |
| `skip O4 msil/test/M1/07-globals/weak-undefined.c` | | | `extern_weak`: `msil-ld` gives the LTO object's UNDEFINED WEAK symbols zero fields (`'<msil>fn_maybe'`, `weak_data`) and zero bytes in the image, which the code then loads, while the `--lto-emit-asm` text folds them to null with no field (plan 5.8.10, 5.9.6 step 3) |
| `skip O4 msil/test/M2/08-semantics/p1-weak-alias.test` | | | aliases: the LTO object keeps the data alias `arr_alias` as an ALIAS symbol with an address field of its own, which the image stores and loads, while the `--lto-emit-asm` text replaces it by its aliasee `base_arr` (plan 5.8.10) |
| `skip O4 msil/test/M2/08-semantics/p1-weak-alias-kept.test` | | | aliases: the LTO object keeps the data alias `arr_alias` as an ALIAS symbol with an address field of its own, which the image stores and loads, while the `--lto-emit-asm` text replaces it by its aliasee `base_arr` (plan 5.8.10) |
| `skip O4 msil/test/M2/08-semantics/p1-weak-alias-main.test` | | | aliases: the LTO object keeps the data alias `arr_alias` as an ALIAS symbol with an address field of its own, which the image stores and loads, while the `--lto-emit-asm` text replaces it by its aliasee `base_arr` (plan 5.8.10) |
| `skip O4 msil/test/M2/08-semantics/p1-weak-alias-main-kept.test` | | | aliases: the LTO object keeps the data alias `arr_alias` as an ALIAS symbol with an address field of its own, which the image stores and loads, while the `--lto-emit-asm` text replaces it by its aliasee `base_arr` (plan 5.8.10) |
| `skip O4 msil/test/M2/08-semantics/p1-weak-alias-reversed.test` | | | aliases: the LTO object keeps the data alias `arr_alias` as an ALIAS symbol with an address field of its own, which the image stores and loads, while the `--lto-emit-asm` text replaces it by its aliasee `base_arr` (plan 5.8.10) |
| `skip O4 msil/test/M2/08-semantics/weak-undef-guarded.test` | | | `extern_weak`: `msil-ld` gives the LTO object's UNDEFINED WEAK symbols zero fields (`'<msil>fn_hook'`, `'<msil>fn_other_fn'`, `weak_data`) that the guards load, while the `--lto-emit-asm` text folds them to null with no field and the guards to constants (plan 5.8.10, 5.9.6 step 3) |
| `skip O4 msil/test/M2/08-semantics/zoo.test` | | | `extern_weak`: `msil-ld` gives the LTO object's UNDEFINED WEAK symbol `maybe` the zero field `'<msil>fn_maybe'`, while the `--lto-emit-asm` text folds it to null with no field (plan 5.8.10, 5.9.6 step 3) |
| `skip O4 msil/test/M2/08-semantics/zoo-archive.test` | | | `extern_weak`: `msil-ld` gives the LTO object's UNDEFINED WEAK symbol `maybe` the zero field `'<msil>fn_maybe'`, while the `--lto-emit-asm` text folds it to null with no field (plan 5.8.10, 5.9.6 step 3) |
| `skip O4 msil/test/M2/00-link/spill-limits.test` | | | spill classes: `--lto-emit-asm` text has no per-type limit, so `msil-ld`'s image moves members into `'<msil>Spill<N>'` classes that the text does not have (plan 5.9.12) |
| `skip O4 msil/test/M2/00-link/reloc-loop.test` | | | prebuilt CIL objects: the composite links the CIL object `r4.o` in `libr4.a`, so its `--also-il` link stops with `'--lto-emit-asm cannot link CIL objects'` and there is no text to compare (plan 5.9.13) |
| `skip O4 msil/test/M2/02-lto/mixed-objects-bitcode.test` | | | prebuilt CIL objects: the composite links CIL objects (`objpart.o`, and `arobj.o` in `libmixedpre.a`) beside bitcode, so its `--also-il` link stops with `'--lto-emit-asm cannot link CIL objects'` and there is no text to compare (plan 5.9.13) |
| `skip O4 msil/test/M2/02-lto/lto-partitions.test` | | | `--lto-partitions=2`: the composite's link writes two partitions, so its `--also-il` link stops with `'ThinLTO and --lto-partitions cannot write ILAsm text'` and there is no text to compare (plan 5.9.13) |
| `skip O4 msil/test/M2/04-shared/` | | | library links (M22): `-shared libraries and links against them have no --lto-emit-asm text`; `msil-ld` stops with `--lto-emit-asm cannot write a -shared library` and, for a link with a library input, `--lto-emit-asm cannot import from a .NET library`, so `msil-prog.py --equiv-skip` builds neither the equivalence link nor the `--also-il` text |
| `skip O4 msil/test/M2/08-semantics/p2c-bsymbolic.test` | | | library links (M22), with the same reason |
| `skip O4 msil/test/M2/08-semantics/p2c-cycle.test` | | | library links (M22), with the same reason |
| `skip O4 msil/test/M2/08-semantics/p2c-weak-def.test` | | | library links (M22), with the same reason |
| `skip O4 msil/test/M3/05-variadics/shared-variadic.test` | | | library links (M22), with the same reason: M26's program against a `-shared` library with variadic exports |
| `skip O4 msil/test/M3/07-sjlj/sjlj-xasm.test` | | | library links (M22), with the same reason: M27's cross-assembly `longjmp` program against the `-shared` library `sjlib` |
| `skip O4 msil/test/M3/07-sjlj/sjlj-xasm-callback.test` | | | library links (M22), with the same reason: M27's cross-assembly `longjmp` program against the `-shared` library `cblib` |
| `skip O4 msil/test/M3/13-managed-calls/shared.test` | | | library links (M22), with the same reason: MC-1's managed-call program against the `-shared` library `mclib` |
| `skip O4 msil/test/M3/13-managed-calls/exported.test` | | | library links (M22), with the same reason: MC-1's program that calls the `dllexport` managed call of the `-shared` library `mclib` |
| `skip O4 msil/test/M3/03-helpers/bf16-hashes.test` | | | helper-archive programs (M25, plan 5.14.3 A9): `--lto-emit-asm` resolves the program's own references before code generation, as an image link does, so a helper that the program calls itself (a `_Complex` helper, a `long double` forwarder) makes `msil-ld` extract the helper archive's member, a CIL object, and stop with `<archive>(<member>): --lto-emit-asm cannot link CIL objects; link without --lto-emit-asm`, while a helper call that code generation creates after LTO (a `_Float16` or `__bf16` conversion, `__powidf2`) is `runtime helper '<name>' needs the helper archive clang_rt.builtins, which only msil-ld links`, as in `-S` and llc text; either way there is no text to compare: `programs that call helper-archive functions have no -S or --lto-emit-asm text (5.14.3 A9)`. This test: the code generator's `__truncsfbf2` and `__truncdfbf2` |
| `skip O4 msil/test/M3/03-helpers/complex-matrix.test` | | | helper-archive programs (M25), with the same reason: the program's own `__mulsc3`, `__muldc3`, `__divsc3` and `__divdc3` |
| `skip O4 msil/test/M3/03-helpers/f16-hashes.test` | | | helper-archive programs (M25), with the same reason: the code generator's `__extendhfsf2`, `__truncsfhf2` and `__truncdfhf2` |
| `skip O4 msil/test/M3/03-helpers/helpers.test` | | | helper-archive programs (M25), with the same reason: both kinds (the program's `_Complex` helpers, the code generator's `_Float16` and `__bf16` conversions) |
| `skip O4 msil/test/M3/03-helpers/longdouble-archive.test` | | | helper-archive programs (M25), with the same reason: the program's `sqrtl`, `strtold`, `nexttoward`, `daddl`, `dsubl`, `dmull` and `ddivl`, the archive's forwarders on the Linux triple, the only one that runs the test |
| `skip O4 msil/test/M3/03-helpers/shared-private.test` | | | helper-archive programs (M25), with the same reason: the program's `__muldc3` and `__divdc3` and the code generator's `_Float16` conversions; its link against a `-shared` library has no text either (`--lto-emit-asm cannot import from a .NET library`) |
| `skip O4@x86_64-unknown-linux-gnu-msil msil/test/M3/03-helpers/longdouble.test` | | | helper-archive programs (M25), with the same reason, on the Linux triple only: there the program's `long double` calls are the archive's forwarders, while on windows-msvc it calls only the UCRT, as native code does, so O4 runs there (and the test runs with `msil_link_output=il`) |
| `skip O4@x86_64-unknown-linux-gnu-msil msil/test/M3/03-helpers/powi.test` | | | helper-archive programs (M25), with the same reason, on the Linux triple only: there `__builtin_powi` is the code generator's `__powidf2` and `__powisf2`, while on windows-msvc it is the UCRT's `pow` and `powf`, as in native code, so O4 runs there (and the test runs with `msil_link_output=il`) |
| `skip O4@x86_64-pc-windows-msvc-msil msil/test/M3/05-variadics/ucrt-noinc.test` | | | the UCRT's `printf` family as helper-archive members (M26, plan 5.15.2): the `printf` and `scanf` families, declared without `<stdio.h>`, come from the helper archive's 32 CIL members built from `msil_ucrt_stdio.c`, so the composite's `--also-il` link stops with `'--lto-emit-asm cannot link CIL objects'` and there is no text to compare (plan 5.14.3 A9); on the Linux triple the test links no helper member and runs O4 |
| `skip O4 msil/test/M3/13-managed-calls/arrays.test` | | | managed-call checks of whole-program text (MC-1, plan 5.20.6 MW2 as amended): `clang -S`, llc and `--lto-emit-asm` text bind no managed call, so each stub there checks its declaration when it runs, where `msil-ld` checks it at link time (5.20.7 MK2, MK3): its `this-obj` `castclass`, its `this-val` `unbox` and a constructor's `castclass` (a class) or `box` (a value type) name TYPE as a TypeSpec of its declared kind (except `System.String` and `System.Object` and the primitive value types), and a stub with an `enum` parameter or result first tests that E is an enum of the C integer's width (`typeof(E).IsEnum` and `sizeof E`); objects, object-form text and images carry neither, so the image of the test's `--lto-emit-asm` text differs from its LTO image in those stubs: `whole-program text checks managed-call declarations when it runs and an image does not: ...` |
| `skip O4 msil/test/M3/13-managed-calls/console.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/conversions.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/enum-args.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/field-read.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/inherited.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/interfaces.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/null-handles.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/static-value-members.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/13-managed-calls/value-types.test` | | | managed-call checks of whole-program text (MC-1), with the same reason |
| `skip O4 msil/test/M3/14-references/casts.test` | | | reference checks of whole-program text (R-a, plan 5.21.8 RO2 and 5.21.9 RM7 and RM8, with 5.20.6 MW2 as amended for MC-1 and R-a): `msil-ld`'s `--lto-emit-asm` text binds no managed call, so each cast stub, `this-ref` stub and constructor stub there names a class TYPE as a TypeSpec of its declared kind in its `castclass` (`castclass class [mscorlib]T`), and a constructor stub casts the new object to TYPE, where the stubs of the LTO image name TYPE through a TypeRef and add no cast, because `msil-ld` checks the declarations at link time (5.20.7 MK2 and MK3, 5.21.10 RL2); `System.String` and `System.Object` take no check. So the image of the test's `--lto-emit-asm` text differs from its LTO image in those stubs: `whole-program text checks the classes of references when it runs and an image does not: ...` |
| `skip O4 msil/test/M3/14-references/catch-ref.test` | | | reference checks of whole-program text (R-a), with the same reason |
| `skip O4 msil/test/M3/14-references/constructors.test` | | | reference checks of whole-program text (R-a), with the same reason |
| `skip O4 msil/test/M3/14-references/fields.test` | | | reference checks of whole-program text (R-a), with the same reason |
| `skip O4 msil/test/M3/14-references/gc-stress.test` | | | reference checks of whole-program text (R-a), with the same reason and a clause of its own: its `enum` parameter (`GCCollectionMode`, in `GC::Collect`) is tested with `typeof(E).IsEnum`, `sizeof E` and a throw in the text too (MC-1's enum check) |
| `skip O4 msil/test/M3/14-references/instance-members.test` | | | reference checks of whole-program text (R-a), with the same reason |
| `skip O4 msil/test/M3/14-references/string-builder.test` | | | reference checks of whole-program text (R-a), with the same reason |
| `skip O4 msil/test/M3/14-references/string-table.test` | | | reference checks of whole-program text (R-a), with the same reason |

The `skip` lines are of six kinds (plan 5.12.6): 5.8.10's whole-program
differences (under O6 too, since M21, for the two tests whose image has
fields that the `-S` build lacks), where `-S`, llc and `--lto-emit-asm` text keep M12's alias
forwarding methods and data aliases replaced by their aliasees, fold
`extern_weak` declarations to null and keep Phase 1's layout of
`unnamed_addr` C strings, one copy each, while an object has ALIAS and
UNDEFINED WEAK symbols and `msil-ld` shares live STRINGS segments with equal
bytes inside one object too, by plan 5.9.9 rule 6 (O3 against `-S` or llc
text, O4 against `--lto-emit-asm` text); spill classes under O4; and O4 for
links that `--lto-emit-asm` cannot write as one text module (prebuilt CIL
objects or archives of them, ThinLTO and `--lto-partitions`); and, since M22,
O4 for the tests that build `-shared` libraries or link against them, which
have no `--lto-emit-asm` text at all (`04-shared/` as a directory, the
three library rows of the matrix, since M26 `M3/05-variadics/shared-variadic.test` and, since M27, `M3/07-sjlj/sjlj-xasm.test` and `sjlj-xasm-callback.test`, and, since MC-1, `M3/13-managed-calls/shared.test` and `exported.test`); and, since M25, O4 for each test of
`M3/03-helpers/` that calls helper-archive functions, one line per test,
because such a program has no `--lto-emit-asm` text (plan 5.14.3 A9: a
helper that the program calls stops the text link at the archive's CIL
member, and one that code generation creates is the runtime-helper error);
and, since M26, O4 on windows-msvc for `M3/05-variadics/ucrt-noinc.test`,
whose `printf` family, declared without `<stdio.h>`, comes from the helper
archive's CIL member `msil_ucrt_stdio.c` (plan 5.15.2), for the same reason.
`bitint-abi`, which calls no helper, has no line, and no line skips O3 or O6
there: every `03-helpers` test is a `%{msil_prog}`, and O3 and O6 run only
for `%{msil_c}` and `%{msil_ll}` under `obj`. Under `lto` with
`msil_equiv=1` these tests print `O4 skipped: <reason>` and run every other
check (M22's gate shows it on `04-shared/lib-and-prog` and
`08-semantics/p2c-cycle`). Only crc32.c's line names a triple and a level,
because its difference exists only in the Windows triple's `-O2` build, and
only the lines of `03-helpers/powi.test` and `longdouble.test` name a triple
alone, the Linux one, because on windows-msvc these two call the UCRT, as
native code does, and pass O4, and `05-variadics/ucrt-noinc.test`'s the
Windows one, where the helper archive defines the `printf` family; every
other line covers every triple and level. The sixth kind, since MC-1, is O4
for ten `M3/13-managed-calls/` tests, one line each on every triple and level
(`arrays`, `console`, `conversions`, `enum-args`, `field-read`, `inherited`,
`interfaces`, `null-handles`, `static-value-members` and `value-types`): the
managed-call stubs of their `--lto-emit-asm` text check the declarations when
they run, which the stubs of their LTO image, checked by `msil-ld` at link
time, do not (plan 5.20.6 MW2 as amended). The directory's other
`%{msil_prog}` tests keep O4, but for the library lines of `shared` and
`exported`, and no line skips O3 or O6 for a managed-call test, since O3 and
O6 run only for `%{msil_c}` and `%{msil_ll}`, which no managed-call test uses.
Since R-a the sixth kind also covers eight `M3/14-references/` tests, one
line each on every triple and level (`casts`, `catch-ref`, `constructors`,
`fields`, `gc-stress`, `instance-members`, `string-builder` and
`string-table`): the cast, `this-ref` and constructor stubs of their
`--lto-emit-asm` text name a class TYPE as a TypeSpec of its declared kind in
their `castclass`, and a constructor stub casts its new object to TYPE, so the
text checks the classes of references when it runs, while the stubs of their
LTO image name TYPE through a TypeRef and add no cast, because `msil-ld`
checks the declarations at link time (plan 5.21.8 RO2, with 5.20.6 MW2 as
amended); `gc-stress`'s text also tests its `enum` parameter with MC-1's enum
check. The directory's other `%{msil_prog}` tests keep O4 (`identity-null`,
`tickets`, `frames-mixed`, `forms`, `lto-units` and `setjmp-refs`): no stub of
theirs names a class as a TypeSpec, since their casts and constructors name
only `System.String` and `System.Object`, which take no check, and their other
managed calls are `Marshal`'s `StringToHGlobalUni` and `GCHandle`'s `Alloc`,
`get_Target` and `Free`, whose types stay TypeRefs;
`cast-loud`, `cast-loud-unused`, `falls-off` and `falls-off-unused` are loud
failures, which build no equivalence output, and no line skips O3 or O6 for a
reference test, for the reason that holds for the managed-call tests.

O3 allows `assembly-hash`, `ilasm-params`, `ilasm-initlocals`, `snan-quiet`,
`pinvoke-module` and `pinvoke-access`; O4 the first four (linked text and
`msil-ld` bind P/Invokes alike); both add `scopes` in the reference legs. The
object oracle of M19 (`cli-corpus-check.py --mode object`,
`llvm/test/CodeGen/MSIL/object-form-text.ll`) uses the options of
`ilasm-params`, `ilasm-initlocals` and `snan-quiet` directly.

## Reproducing a failure

`lit -v` prints every command it ran with the substitutions expanded. The
intermediate files are next to the test in the build tree:
`build/tools/msil/test/<dir>/Output/<name>.c.tmp.<L>.{il,dll,out}`, and the
native oracle's next to them (`.native.exe` and `.native.out`; under the E7
oracle `.native.o`, `.native.elf` and `.native.out`). Re-run one step by
copying its command line, for example `python msil/utils/msil-run.py
--show-stderr --dotnet ... --runtimeconfig
build/tools/msil/test/msil-net8.runtimeconfig.json <dll>` to see the program's
stderr, `python msil/utils/msil-jitall.py <dll>` to find the method the JIT
rejects, or `python msil/utils/msil-verify.py ... --keep-copy <dir> <dll>` to
see the neutralized copy that pass 2 of msil-verify.py verified.

Since M24 the log of a composite level shows its build, then one
`%msil_steps` command, whose output holds `msil-steps: <step>: <command
line>` before each step's own output and, for the step that failed,
`msil-steps: <step> failed (exit status <n>)`. Each printed command line
runs by itself, with the output and exit status it had inside
`msil-steps.py`, so copy the failing step's line to re-run it. lit's
configuration notes `probe cache: hit` or `probe cache: miss (<reason>)`;
`--param msil_probe_cache=` (empty) makes every probe run again.

A `%{msil_prog}` test builds each level in its own directory,
`build/tools/msil/test/M2/<dir>/Output/<name>.test.tmp.<L>.d/`: `obj/` holds
the CIL objects (bitcode under `lto`) and `stock/` the stock-clang bitcode,
`ar/<NAME>/` each archive and its members, `shlib/` the libraries of
`%{msil_shlibs}` (`shlib/<NAME>.dll`; their objects in `shlib-obj/<NAME>/`,
interfaces in `shlib-iface/` and `shlib-iface-obj/<NAME>/`; natively DLLs and
import libraries, or `lib<NAME>.so`), and `prog.exe` is `msil-ld`'s image
(with `msil_link_output=il`, `prog.il` is its text and `prog.exe` ilasm's
image); with `msil_equiv=1`, `equiv/` holds the `--no-gc-sections` image (and
under `lto` its text), and a one-file test under `obj` (in
`Output/<name>.c.tmp.<L>.d/`) keeps the reference `asm/prog.il` and ilasm's
`asm/prog.exe`, so `%msil_equiv` can be re-run on them; the transcripts are
`<name>.test.tmp.<L>.out` (and `.native.out`, `.netfx.out`, `.rt.out`, and
under `msil_also_run` `.also-net<major>[-tc0].out`), and
the native build is in `<name>.test.tmp.<L>.native.d/`. `msil-prog.py` prints
every command it runs (`msil-prog: <command>`), with the sources relative to
that directory, so a step can be re-run from there; `clang -###` on the link
line shows the `msil-ld` command, and `-Wl,-Map=<file>` (with the image's
layout, methods, fields and P/Invokes since M20), `-Wl,--why-extract=<file>`,
`-Wl,--print-gc-sections` or `-Wl,--trace` added to it show what `msil-ld`
linked and why; `-Wl,--print-imports` shows which native library each P/Invoke
binds to (M15). A run that needs `%{msil_deps}` copies them into the private
directory of that run, so re-run it with the same `--dep FILE... --` options
before the program (`msil-run.py --dep-dir DIR` copies every file of a
directory, as the composites do with `shlib/`). `llvm-cil-dump --link-info
shlib/<NAME>.dll` prints a library's symbol table, and `-Wl,--trace-symbol=<s>`
on the program's link shows which library binds `<s>`. `python
msil/utils/msil-prog.py --help` describes every option.
