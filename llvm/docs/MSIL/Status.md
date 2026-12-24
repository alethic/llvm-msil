# MSIL backend: status of Phase 2

State after the step FX-4 (2026-12-24, branch `msil`, with upstream llvm-project main at
`1838cefa99c0` merged): Phase 2 (milestones M12-M23) is complete, and of Phase 3's milestones
M24-M35, M24 laid the foundations of Phase 3, M25 built the helper archive
`clang_rt.builtins`, compiler-rt's builtins as CIL objects for each MSIL triple, and M26 made
variadic functions and the dynamic allocas outside loops work (section 2, "Phase 3 foundations
(M24)", "The helper archive (M25)" and "Variadic functions and acyclic dynamic allocas
(M26)"). P-1a, the first step of the portable work inserted after M26, added the portable
triple `msil64-unknown-dotnet`, whose assemblies name no CPU, operating system or native
library and run on every 64-bit little-endian .NET (section 2, "The portable target
msil64-unknown-dotnet (P-1a)"), and P-1b gave it its C library: the freestanding part of
LLVM's libc as the shared library assembly `c.dll`, 529 functions without an operating
system layer (section 2, "The managed C library c.dll (P-1b)"). M27 then made `setjmp` and
`longjmp` work on the host triples, through IL exception clauses that the backend now emits,
within one assembly and across library assemblies; Lua 5.4.9 passes its own test suite, and
zlib's `puff` and `blast` match their native builds (section 2, "setjmp and longjmp (M27)").
`clang -c` compiles C to CIL objects, and `msil-ld`, an lld flavor, links them, archives of them, LLVM bitcode, native
libraries and library assemblies into IL-only .NET images that it writes itself, binding the
base class library against the reference assemblies it is given; `clang -S` plus `ilasm`, the
Phase 1 route, stays as a test oracle. The nine programs of the Phase 2 exit corpus, the
link-semantics matrix and every Phase 1 test pass through CIL objects on both x86_64 MSIL
triples and every runtime of each, the programs and the matrix through LTO too, and
c-testsuite's 150 libc-free tests pass through objects on .NET 8 (section 1, "Phase 2 exit
criteria"); what Phase 2 does not do, and what Phase 3 brings, is in section 3.

How it got there. Phase 1 (milestones M0-M10) is the "first milestone" of
[Design.md](Design.md) section 12: one C file compiled with `clang -S` to ILAsm text,
assembled with `ilasm`, run on .NET. M11 followed up the first upstream merge. M12, the first
milestone of Phase 2, fixed the backend items every Phase 2 path needs (aliases, weak
references, empty `asm` statements with operands, inline `__int128` division, shared frame slots
for structs passed by value) and gave the WSL legs a native Linux oracle and a private .NET
runtime. M13 landed the shared plumbing of Phase 2 without changing any IL: WebAssembly's import
attributes and `#pragma comment(lib)` on MSIL triples, the driver's new error text for object
files, the lld flavor `msil` with a stub `msil-ld`, linker options in the bitcode symbol table
of MSIL modules, and the first headers of the ECMA-335 library and of CIL objects. M14 made
programs of several files work: `clang -c` wrote LLVM bitcode (since M19 `clang -flto -c`
does), clang has an MSIL toolchain
that links with `msil-ld`, and `msil-ld` links bitcode files and archives by lld's rules, with
LTO, into the ILAsm text of the whole program, which `ilasm` assembles (section 2, "Programs of
several files"). M15 made `msil-ld` bind every function that no file of the program defines to
the native libraries that a native link of the same program reads (import libraries, DLLs, ELF
shared objects with symbol versions, GNU ld scripts), so linked programs call the C library, the
Win32 API and native libraries of their own through P/Invoke, and every reference that cannot
bind is a named link error (section 2, "Native libraries and P/Invokes"); `clang -S` and `llc`
keep the frozen standalone import table of D14. M16 added the writer half of the ECMA-335
library in `llvm/lib/CLI`, which builds metadata, IL and method bodies, and two C# tools that
check it from outside, among them `mdcanon`, the canonical listing that later milestones compare
assemblies with (section 2, "The ECMA-335 library and the metadata oracles"). M17 completed the
library for Phase 2: a PE writer with the envelope of the C# compiler's images (executables,
libraries and the netmodules that CIL objects will be), a reader of PE images and metadata, the
codecs of the link-info record that CIL objects will carry, and a dumper, with two tools:
`llvm-cil-dump`, whose canonical listing is now the one the tests compare (`%msil_canon`), and
`llvm-cil-copy`, which rewrites an ilasm image through the reader and the writer, so the first
images written without ilasm verify and run on .NET 8, .NET 10, .NET Framework 4.8 and WSL;
M16 and M17 changed no IL. M18 made the backend emit binary CIL: every instruction it emits is
one MC instruction of one CIL opcode, which the ILAsm printer prints and a table-driven encoder
encodes, byte for byte as ilasm does on every method of the test corpus, so the text and the
CIL objects of M19 come from one stream of instructions. The text changed in two ways only:
the shortest instruction forms, short branches included (plan Q26), and `nomangle` in every
P/Invoke (section 2, "Binary CIL"). M19 made `clang -c` (clang-cl `/c`) and `llc
-filetype=obj` write CIL objects: ECMA-335 netmodules that hold the backend's binary CIL, a
link-info record that says what the symbol table, sections and relocations of a native object
say, and a COFF symbol table that `llvm-nm`, `llvm-ar` and GNU `nm` and `ar` read (section 2,
"CIL objects"). M20 made `msil-ld` link CIL objects and write the assembly image itself: the
objects of `clang -c`, or a program compiled and linked by one clang command, become an IL-only
PE32+ executable that runs on .NET 8, .NET 10, .NET Framework 4.8 and WSL with no ilasm. LTO
writes CIL objects too, so ThinLTO and LTO partitions work; a call whose signature differs from
its definition's gets an adapter and a warning, or a named error; named sections,
`__start_`/`__stop_` symbols and constructor tables are laid out as a native link lays them
out, in `clang -S` and llc text as well; `--gc-sections` is the default; and variables of native
libraries are imported (section 2, "CIL object links and the image"). M20's commit freezes
version 1.0 of the link-info record. M21 made `msil-ld` bind every type and member of the .NET
base class library that its output uses by searching reference assemblies, as the C# compiler
does: given the .NET Framework 4.8 reference assemblies, an image references `mscorlib` as
before; given the .NET 8 or .NET 10 reference pack, it references `System.Runtime`,
`System.Runtime.InteropServices` and `System.Threading` of that version and runs on that .NET
and later, but not on the .NET Framework. A link without references binds through a built-in
`[mscorlib]` table and writes exactly the image M20 wrote (section 2, "Reference assemblies and
the base class library"). M22 made `msil-ld -shared` (clang `-shared`, clang-cl `/LD` and
`/LDd`) link library assemblies: DLL images without an entry point whose exported functions
are public static methods of an export class, with an address accessor per export and a
property per variable, a symbol table in a custom attribute, and data initialized in two
phases, so libraries whose data point into each other, in a cycle too, see complete data.
Programs and other libraries link against them with the CLR's semantics (no interposition,
every symbol resolved, duplicates warned), and C# programs call them (section 2, "Libraries
and assembly-to-assembly linking"). M22 also fixed four defects that an experiment with Rust
bitcode found (section 2, "Rust bitcode"). M23 closed Phase 2: CIL objects became the default
pipeline of the tests, with `-S` and ilasm in the `asm-oracle` leg; the exit corpus comes from a
pinned manifest into a cache outside the repository, never from the repository itself; the
link-semantics matrix is complete and listed line by line in `matrix.txt`; one verified image
runs on several runtimes (`msil_also_run`); and determinism is checked within each host and,
for objects and archives, across the two CI hosts. Its fix loop made `msil-ld` warn about a
`.exe` that only .NET can start and closed four follow-ups of M22 (section 2, "The Phase 2 exit
(M23)"). The second upstream merge (U2, 2026-10-29) brought in llvm-project main at
`1838cefa99c0`; since then callers narrow `char`, `short` and `_BitInt` results on the Linux
MSIL triples too (section 2, "Triples"). M24 began Phase 3 with its foundations: `msil-ld`
no longer binds a compiler-runtime helper, a toolchain helper, the `setjmp` family or, on the
Windows triples, an `__atomic_*` function to a native library, and names each with its own line
or error; the compiler barrier is a call of a small method that the output defines, so the JIT
keeps a spin loop's load inside the loop; `__bf16` crosses calls as its bit pattern, and strict
conversions between floating point and `__int128` compile; and the tests gained the hosted
mode, `msil/test/M3`, the legs of Phase 3's milestone gates and a cheaper harness (section 2,
"Phase 3 foundations (M24)"). M25 built compiler-rt's builtins for each MSIL triple as an
archive of CIL objects, `clang_rt.builtins`, which the driver passes to `msil-ld`, so the
`_Float16` and `__bf16` conversions, C `_Complex` multiplication and division, `__builtin_powi`
and compiler-rt's 32- and 64-bit integer and soft-float helpers link and match native
compiler-rt; where the native `long double` is wider, the archive forwards the `long double`
functions that have a `double` counterpart, and the others are a permanent link error; the Linux
triples define `__ELF__`, every triple caps lock-free atomics at 8 bytes, and text output names
the archive in its helper errors (section 2, "The helper archive (M25)"). M26 made C variadic
functions work: definitions and calls take a `va_list` with the native layout over a buffer in
the caller's frame, `msil-ld` binds a call of a native variadic function such as `printf` to its
`va_list` variant (`vprintf`), the few native functions without one are called with fixed
arity per call site (link-info record v1.1), and on windows-msvc the UCRT's `printf` family
comes from the helper archive or the UCRT's inline functions, with the C runtime's stdio option
bits set at start-up; clang warns about `%L` where the native `long double` is wider (from FX-5 on, where the C library's is), and a VLA
or `alloca` outside loops is a `localloc` in the middle of its function (section 2, "Variadic
functions and acyclic dynamic allocas (M26)"). P-1a added the portable triple
`msil64-unknown-dotnet` (`msil32-unknown-dotnet` is refused until P-4): its own clang target
with a wasm-style LP64 data model (`int` `wchar_t` and `wint_t`, a binary64 `long double`, no
`__ELF__` or host macro), a driver with a sysroot, a third rule set of `msil-ld`, Dotnet, that
binds no native code, an AnyCPU PE32 envelope whose module initializer refuses a 32-bit or
big-endian process with `PlatformNotSupportedException`, the portable helper archive, and the
`-Portable` legs (section 2, "The portable target msil64-unknown-dotnet (P-1a)"). P-1b built
the fork's LLVM libc with its own CMake for the portable triple and linked it into `c.dll`,
which the driver links by default and which a program needs beside it at run time: the
string, ctype, wchar, stdlib conversion and sort, math, complex, locale, search and pure time
functions and the buffer formatters `snprintf` and `vsnprintf`, with errno in one exported
cell, the errno numbers of llvm-libc's generic set extended with POSIX's, an append-only export
list at version 1.0.0.0 and an empty `libm.a`; every function that needs an operating system
(the heap, stdio streams, `exit`, clocks, the environment, threads) stays absent until P-2 or
P-3, an undeclared function through the headers and a link error naming `c.dll` through a
program's own prototype (section 2, "The managed C library c.dll (P-1b)"). M27 made
`setjmp` and `longjmp` work: a compiler pass routes every call that may `longjmp` after a
`setjmp` site through a wrapper whose whole body is an IL `.try` with a filter, `longjmp` arms
the target frame's status block, which a prefix of the `jmp_buf` names, and throws a BCL
exception that only that frame's filter accepts, so no exception type is shared between
assemblies; `msil-ld` keeps refusing to bind the family to a native library, every `longjmp` is
a first-chance CLR exception (7-44 us, by runtime), and a `longjmp` through native frames will
work on Windows only (section 2, "setjmp and longjmp (M27)"). MC-1 let C and C++ call .NET
members directly: a function declaration with `msil_method(TYPE, MEMBER, SIGNATURE)` becomes a
small IL stub that converts the arguments (UTF-8, UTF-16 and UTF-32 strings, integers as
enums, GCHandle handles for objects and boxed value types), makes one member access and
converts the result, `msil_catch` maps listed exceptions to error codes and lets every other
exception escape, `dllexport` (Windows triples) also exports the function under its C name and
`constructor` calls it before `main`, and `msil-ld` binds the member through the built-in table
or `--reference` and checks enum widths and value types against the references (section 2,
"Managed calls from C and C++ (MC-1)"). R-a gave C real .NET object references: a struct
declared with `CLI_TYPE("Ns.T")` from `<cli/cli.h>` names a .NET class, and `T ^` is a
reference to it, which lives only in IL locals, arguments, results and the evaluation stack,
never in C memory and never through a GCHandle; references start as NULL at every
declaration, compare by identity, convert to `System.Object` by themselves and to another
class only by a C cast that a small stub checks when the program runs, and pass to managed
calls with at most one `castclass` (a `this` reference calls with `callvirt`, so an override
runs); C memory keeps an object only as a ticket, a raw GCHandle number, and everything else
is a named compile error (section 2, "Real .NET references in C (R-a)"). FX-2, the first of
the fix steps after R-a, made a `memset` whose length is known only at run time fill every
byte at any length, where `initblk` had silently taken only the length's low 32 bits: a guard
tests the length's bits 32 and up, and when one is set a loop of 2 GiB `initblk`s comes before
the last one. FX-1, the second, made a `-shared` library whose `'<msil>Data'` fields spill into
further classes, and which has a first phase, start its module initializer with a read of a
`'<msil>Data'` field (after the guard on `msil64-unknown-dotnet`), so its first phase runs
inside the module initializer and a second thread that first uses the library waits for it,
where one of two such threads could read a spilled field before the first phase had stored it
(section 2, "The fix steps and the temporary warning after R-a (FX-1 to FX-4)"). FX-5 made
clang check, on the Linux triples, whose C libraries read an `L` conversion as a 16-byte
`long double` where MSIL's is the 8-byte `double`, the `long double` arguments of a
`printf`-family call whose format is not a string literal (a warning) and the `long double *`
arguments of such a `scanf`-family call (an error), report its `L` checks in system headers
too and check the calls of glibc's `_FORTIFY_SOURCE` wrappers without a format attribute (its
overloads for clang from glibc 2.40, its `__printf_chk` and `__fprintf_chk` before) as the C
library's own; it also ended the false `%L` reports on x86_64 MinGW, whose C runtimes read
`%L` as an 8-byte `double` (the same section). FX-4 made `msil-ld` warn, until M28, through CIL
objects, LTO and `--lto-emit-asm` on every host triple, when a program's own code calls or takes
the address of `GetProcAddress`, `dlsym` or `dlvsym`, whose results C calls with a managed
`calli` that skips the transition into native code; a warned program links and runs as before
(the same section).
How to build and use it is in [GettingStarted.md](GettingStarted.md); the decisions
referred to as D1-D38 are in section 3 of [ImplementationPlan.md](ImplementationPlan.md), and
its section 12 records every later amendment.

## 1. Phase 2 exit criteria

Plan Q29 defines what closes Phase 2, and M23 checks it. The phase gate, `run-m1-gate.ps1
-CorpusCache <cache>` (plan M23 gate step 16), runs every leg named below; the results quoted
here were measured on the development host while M23 was built, through private lit roots on
Windows and in WSL, and the gate repeated them. Its last run, on M23's final tree (2026-10-28,
275 minutes), passed every row but `wsl-net10`, whose one failure, a PEVerify timeout of
`M1/09-structs/struct-byval.c` under host load, passed when re-run alone with the leg's
parameters, as plan section 12's row 'M23 gate step 16 amended (a tool timeout under host
load)' allows. How to run the legs, the corpus and the gate is
in GettingStarted.md section 7.

| Q29 item | How Phase 2 meets it |
|---|---|
| Nine programs of several files (zlib `Z_SOLO`, tinf with zlib, Monocypher, CoreMark, LZ4, BLAKE2, TweetNaCl, KISS FFT, jsmn), built with static archives, at `-O0` and `-O2` on both triples and every runtime | `msil/test/Programs/<name>/<name>.test` builds each program with `%{msil_prog}` from the sources of the pinned exit corpus (below) and the support archive, and its transcript must equal the native build's at `-O0` and `-O2`: through CIL objects (legs `programs` and `programs-wsl`) and through LTO (`programs-lto` and `programs-lto-wsl`, both with the equivalence oracle O4), on `x86_64-pc-windows-msvc-msil` (.NET 8, .NET 10 through `msil_also_run`, .NET Framework 4.8; the Windows native oracle) and on `x86_64-unknown-linux-gnu-msil` (WSL .NET 10 and, through `msil_also_run`, the private WSL .NET 8; the E7 oracle). Every image is verified (D21) and force-JIT-compiled on each runtime. All nine transcripts end `[exit 0]` (each driver returns its error count, clamped to 255, except jsmn's, which has no self-check and returns 0), and each program has one `.expected` file for both oracles, TweetNaCl included. `msil/test/Programs/det/<name>.test` builds each program twice from two directories and compares the objects, archives and image byte for byte (legs `det` and `det-wsl`) |
| c-testsuite's 150 libc-free tests | `msil/test/Programs/c-testsuite/`: one lit test per name of `libc-free.txt`, the 150 of the pinned tree's 220 tests whose source calls no C library function by the recon's rule (recomputed from the cache on every lit run), built through CIL objects at `-O0` and `-O2` against the native build on `x86_64-pc-windows-msvc-msil` and .NET 8 (leg `ctest`; no leg runs them for `x86_64-unknown-linux-gnu-msil`, section 3): 149 exit 0 with no output, as natively; `00140`, whose variadic definition is a Phase 3 construct (P3-B), was the one `diag` entry until M26 and pinned `variadic function definitions are not supported for MSIL yet` (LTO deletes the unused definition at `-O2`, objects keep it); since M26 it is a plain entry, and `libc.txt`'s 70 tests run hosted beside the 150 (below) |
| The link-semantics matrix: the zoo and the probes p1-p9 against native transcripts | the 55 lines of `msil/test/M2/08-semantics/matrix.txt` (below): one per row and variant of plan 5.9.16, with the rows that live in `00-link/` and `llvm/test/CodeGen/MSIL` and the P3 rows, and one per other test of `08-semantics` (`narrow-arg-mismatch`, `narrow-result-mismatch`, `section-bracket` and the two variants of `initarray-args`); `matrix-coverage.test` checks the list against the tests (`Inputs/check-matrix.py`). Every case prints its native transcript or stops with its named diagnostic on the pipelines and triples its line lists (objects and LTO for all but `section-bracket`, objects only, and `p7-flags`, an object check) and on five runtimes; none ends in a JIT-time exception, none is XFAIL, and no row is `untested` |
| Phase 1's tests through the object pipeline | objects are the default test pipeline since M23 (plan Q31): every test of `msil/test/M1` compiles with `clang -c` (an IR test with `llc -filetype=obj`) and runs `msil-ld`'s image, in `net8` (.NET 8, and through `msil_also_run` .NET 10 and .NET 8 with `DOTNET_TieredCompilation=0`; .NET Framework 4.8; the native oracle; the equivalence oracles O3 and O6), `more-levels` (`-O1`, `-O3`, `-Os`, `-Oz`) and `wsl-net10` (WSL .NET 10, and through `msil_also_run` WSL .NET 8 and .NET 10 with `DOTNET_TieredCompilation=0`); `asm-oracle`, `modern-ilasm` and `wsl-ilasm` keep `-S` and ilasm, and `roundtrip` takes `msil-ld`'s images through ildasm and ilasm (O2) |

### The exit programs

The sources are never part of the repository. `msil/utils/corpus/manifest.json` pins each
entry by its full commit (a GitHub archive at that commit) or by the SHA-256 of its release
files, and by the SHA-256 of its extracted tree; `python msil/utils/corpus/fetch.py` downloads
them into a cache outside the repository (`<repo>\..\llvm-msil-scratch\corpus-cache` on
Windows), and lit reads the cache (TestCorpus.md, "Phase 2 exit corpus", has the
versions and licences). Every program links its library as a static archive and a support
archive, `msil/test/Programs/support/` (an arena allocator and `memcmp`, `memset`, `memcpy`
and `strlen`, defined only for the MSIL build, which links no C library statically, and output
through `puts`), and both builds compile with the shim headers of
`msil/test/Programs/shim/` instead of a C library's.

| Program | Archives | What the driver checks |
|---|---|---|
| zlib 1.3.2 (`Z_SOLO`) | `libz.a`: the nine core files | 12 round trips: one 100,000-byte input deflated at levels 1, 6 and 9 with four strategies, each stream inflated and compared; Adler-32, CRC-32 and each stream's size and hash |
| tinf (`57ffa1f1d5e3`) with zlib | `libz.a` and `libtinf.a`, whose members `adler32.o` and `crc32.o` share names | zlib compresses, tinf decompresses the raw and the zlib-wrapped stream; both libraries' Adler-32 and CRC-32 agree; the link extracts each archive's members for its own names only |
| Monocypher 4.0.2 with its optional Ed25519 | `libmonocypher.a` | digests and self-checks of every primitive family: BLAKE2b (keyed too), SHA-512 and HMAC-SHA-512, ChaCha20 and XChaCha20, Poly1305, AEAD lock and unlock, X25519 key agreement, EdDSA and Ed25519 signatures (a changed message must fail), Argon2id (whose configuration and inputs cross objects as structs by value) |
| CoreMark (`1f483d5b8316`) | `libcoremark.a`: the five CoreMark sources (`main` renamed `coremark_main`); the port `core_portme.c` and the driver `coremark_driver.c` are the program's own objects | the performance run's seeds, 200 iterations: CoreMark's own validation of its list, matrix and state CRCs, which the port records at `portable_fini` (CoreMark's `main` always returns 0); then a run with other seeds of the same seed CRC (0x4003, 1, 0x66), which CoreMark must count as mismatches (3 in the transcript), or the driver exits 255 |
| LZ4 1.10.0 | `liblz4.a`: `lz4.c` and `lz4hc.c`, freestanding | block compression at four accelerations and HC at four levels, each stream decompressed and compared; `memcpy`, `memset` and `memmove` are the compiler's builtins (`cpblk`, `initblk`, `Buffer.MemoryCopy`) |
| BLAKE2 (`ed1974ea8343`) | `libb2.a`: the six reference sources | 4 x 256 keyed known-answer tests of `blake2b`, `blake2s`, `blake2bp` and `blake2sp`, with 0 mismatches each |
| TweetNaCl 20140427 | `libnacl.a`, whose `tweetnacl.c` calls back the driver's `randombytes` in another object | box and open, sign and check (and reject a forged message), hash, authenticate and scalar multiplication; its `u32` is `unsigned long`, 32 bits on windows-msvc and 64 on linux-gnu, and the transcript is the same on both triples |
| KISS FFT (`2a1f1337160e`), `double` | `libkiss.a` | complex FFTs of four mixed-radix sizes, forward and inverse, and real FFTs of the even ones; `cos`, `sin`, `floor` and `sqrt` bind to the C math library, `malloc` to the support archive; `-ffp-contract=off` keeps fused multiply-adds out of the native build |
| jsmn (`25647e692c79`) | the support archive only; the parser comes from another object of the program | five documents parsed (one unterminated) with `JSMN_PARENT_LINKS` and `JSMN_STRICT` in both objects, token counts and a hash of the tokens |

Measured while M23 was built: all nine programs and their `det` tests passed (18 of 18) through
objects and through LTO with O4, on Windows (.NET 8, .NET 10 through `msil_also_run`, .NET
Framework 4.8) and in WSL (.NET 10, and .NET 8 through `msil_also_run`), and the Windows and E7
oracles gave the same transcripts at `-O0` and `-O2`, so no program has a `.linux.expected`
file. One program at both levels took 52 s (CoreMark) to 114 s (LZ4) on one worker with every
runtime of the Windows leg; with 8 workers the nine programs and their `det` tests took about 4
minutes per leg on Windows and 3.5 (objects) to 6 (LTO, and about 3 more with O4) in WSL. The
cache holds 19 MB, of which `fetch.py` downloaded 4.4 MB in 16.5 s; `fetch.py --check` takes
about 2 s.

### c-testsuite

`msil/test/Programs/c-testsuite/libc-free.txt` lists the 150 tests by name, under a header with
the rule (the recon's regular expression of C library calls) and the count, and `lit.local.cfg`
recomputes the list from the cached tree and stops on any difference, or on a listed test whose
`.c.expected` file is not empty. Each name is one lit test of the directory's own test format
(`msil_ctest_format.py`): `%{msil_prog}` of the one source with `%{msil_cflags}` redefined to
the recon's `-std=gnu17 -w` (no `-ffreestanding`, because several tests rely on `main`'s
implicit `return 0`) and `exit0.expected` (`[exit 0]`) as the expected file, against the native
build. A `diag` entry is allowed only for a construct that Phase 3 implements (a variadic
definition, P3-B; dynamic `alloca`, P3-A); it builds with `%{msil_prog_fail_<L>}` at each level
and checks the text with FileCheck. Since M24 (plan 5.17.14) the format writes each test's
expected file from the test's own `<name>.c.expected` plus `[exit 0]` (`exit0.expected` is
gone), a list entry may carry one modifier (`native <triple>`: the native oracle's transcript is
the expected file; `diag [<triple>] <text>  # M<n> ...`, whose comment names the milestone
that implements the construct; `exclude <triple> long-double|not-portable`), and a second list,
`libc.txt` of the 70 tests that call the C library, is optional until M26 adds it. There is one
`diag` entry:

| Test | Phase 2 | Phase 3 item |
|---|---|---|
| `00140` | `variadic function definitions are not supported for MSIL yet` (through objects; under LTO at `-O2` the unused variadic function is deleted before code generation, so the entry also requires the object pipeline) | P3-B variadic definitions (D19) |

The other 149 passed on their first run, at `-O0` and `-O2` on Windows .NET 8, and a sample
(`00001`-`00009` and `00140`) in WSL. With 8 workers the directory took about 18 minutes on the
loaded development host.

Since M26 (plan 5.17.14) `00140` is a plain entry, no `diag` entry is left in `libc-free.txt`,
and the second list, `libc.txt`, holds the 70 tests that call the C library (68 of them
`printf`), under the same `# rule:` line and `# count: 70`; `lit.local.cfg` requires it (`msil: c-testsuite: libc.txt does
not exist: <path> ...` is a configuration error) and recomputes both lists from the cached tree,
so together they cover all 220 tests. Its tests are hosted (the triple's real headers, the hosted
native oracle) and are named `MSIL :: Programs/c-testsuite/libc/<name>`. Three are compared with
the native oracle's transcript on windows-msvc, because their `.c.expected` assumes LP64 or GCC's
layouts (`00212`, `00216` and `00218`, entries `native windows-msvc`), one is a `diag` entry on
linux-gnu, and two are excluded, reported UNSUPPORTED with their reason, never XFAIL:

| Test | Triple | Entry | Why |
|---|---|---|---|
| `00204` | linux-gnu | `exclude linux-gnu long-double` | `long double` is the 8-byte `double` on MSIL (section 3), so glibc's `vprintf` reads its `%Lf` arguments as 80-bit values; clang's `%L` warning (section 2, M26) names the case |
| `00214` | windows-msvc | `exclude windows-msvc not-portable` | it declares `typedef unsigned long size_t`, which is not LLP64-clean; no native Windows build compiles it either |
| `00189` | linux-gnu | `diag linux-gnu the address of native variadic function 'fprintf' (libc.so.6) is not supported for MSIL yet  # M28 ...` | it takes the address of `fprintf` and calls it through the pointer; the address of a natively bound variadic function is `msil-ld`'s link-time error (plan 5.15.2 rule 4) until M28's address adapter, which turns the entry into a plain one; on windows-msvc it is a plain entry |

M26's target is 137 of the 140 (test, triple) pairs of `libc.txt`, 134 against `.c.expected` and
3 against the native transcript, the other 3 being the 2 exclusions and the `diag` entry of
`00189` on linux-gnu (plan section 12, "M26 exit target amended"); `00207`, a VLA, runs at `-O0`
through M26's acyclic dynamic allocas. The `ctest` and `ctest-wsl` legs run both lists, and the
`-Exit` leg `ctest-lto` runs them through LTO.

### The link-semantics matrix

`msil/test/M2/08-semantics/matrix.txt` lists every row of plan 5.9.16 and each of its variants,
with its tests, its native result, its pipelines, its triples, its Phase 2 result and the
milestones that built it; `matrix-coverage.test` runs `Inputs/check-matrix.py`, which requires
every listed file to exist and every `.test` of the directory to be listed, a `diag:` result for
every `UB` or `link error` native column, a transcript case to run `%{msil_prog}` on both triples
unless its row names one triple and the test requires it or guards its composite with `%if msil-triple-<os>` (`initarray-args`), a FileCheck of the diagnostic for each
listed pipeline with `--implicit-check-not` for `LLVM ERROR` and `PLEASE submit`, `obj` and `lto`
for every row of M20, and a pinned diagnostic for every P3 row. The table is that file:
"the native transcript" means the program prints what its native build prints, at `-O0`, `-O2`
and every level of the leg, on .NET 8, .NET 10 and .NET Framework 4.8 for windows-msvc and WSL
.NET 10 and .NET 8 for linux-gnu; a diagnostic is the named error with exit status 1 at `-O0` and
`-O2`. `(P3)` marks a row whose transcript comes with Phase 3; its test pins today's diagnostic.
What each case links is in section 2, "The link-semantics matrix".

| Case | Native | Phase 2, on each listed pipeline | Pipelines | Triples |
|---|---|---|---|---|
| `zoo` | 63 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `zoo-archive` | 63 | the native transcript; the weak undefined `maybe` does not extract `c.o` | obj, lto | linux-gnu, windows-msvc |
| `zoo-defined` | 223 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p1-weak-alias` | 144 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p1-weak-alias/reversed` | 144 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p1-weak-alias/kept` | 114 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p1-weak-alias/main` | 144 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p1-weak-alias/main-kept` | 114 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p2-knr` | 23 | the native transcript; the object link adapts with a warning | obj, lto | linux-gnu, windows-msvc |
| `p3-start-stop/linux` | 15 | the native transcript | obj, lto | linux-gnu |
| `p3-start-stop/windows` | link error (COFF linkers define no `__start_`/`__stop_`) | `undefined symbol: __start_myreg` | obj, lto | windows-msvc |
| `p4-selectany` | 15 | the native transcript | obj, lto | windows-msvc |
| `p5-tls` (P3) | 12 | `thread-local variable @tcount is not supported for MSIL yet` | obj, lto | linux-gnu, windows-msvc |
| `p6-ctors` | BCDM | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p6-dtors` (P3) | BCDM, then the destructors at exit (the E7 oracle runs no `.fini_array`; Windows faults at exit) | `global destructor @d150 is not supported for MSIL yet` | obj, lto | linux-gnu, windows-msvc |
| `p7-flags` | n/a (object content) | object content: SIGNATURES, DLLIMPORT (windows-msvc), LINKER_OPTIONS (plan 5.8.8) | obj | linux-gnu, windows-msvc |
| `p8-section-ctor` | 42 | the native transcript | asm, obj, lto | linux-gnu, windows-msvc |
| `p9-weak-common` | 1 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p9-weak-common/reversed` | 1 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `knr-two-arities` | 3 | the native transcript; the object has two MemberRefs with `NO_PROTOTYPE` and the missing-argument adapter with its warning | obj, lto | linux-gnu, windows-msvc |
| `sig-mismatch` | 41 | the native transcript; adapter and warning | obj, lto | linux-gnu, windows-msvc |
| `weak-def-sig-mismatch` | the strong definition's result | the native transcript; adapter and warning | obj, lto | linux-gnu, windows-msvc |
| `weak-def-sig-mismatch/double` | UB (an integer argument read as a double) | `function signature mismatch: f` | obj, lto | linux-gnu, windows-msvc |
| `int-ptr-adapter` | transcript | the native transcript; adapter and warning | obj, lto | linux-gnu, windows-msvc |
| `missing-arg-adapter` | transcript | the native transcript; adapter and warning | obj, lto | linux-gnu, windows-msvc |
| `float-int-mismatch` | UB (the callee reads a register the caller never set) | `function signature mismatch: half_of` | obj, lto | linux-gnu, windows-msvc |
| `narrow-arg-mismatch` | 200 and -56 | the native transcript; both pipelines in every leg, with their warnings | obj, lto | linux-gnu, windows-msvc |
| `narrow-result-mismatch` | 200 and 50000 | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `ctor-slot-order` | the slot's letter, then the constructor's (non-LTO native) | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `common-largest` | transcript | the native transcript; the largest common wins | obj, lto | linux-gnu, windows-msvc |
| `unaligned-reloc` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `gc-used-retain` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `section-bracket` | 82 (Linux), 235 (Windows) | the native transcript | obj | linux-gnu, windows-msvc |
| `initarray-args/linux` | glibc passes `argc`, `argv` and `envp` | the native transcript | obj, lto | linux-gnu |
| `initarray-args/windows` | UB (MSVC's CRT calls `.CRT$XC*` entries without arguments) | `global constructor '<c>' takes arguments, which MSIL does not pass` | obj, lto | windows-msvc |
| `type-mismatch` | UB (a function used as data) | `symbol type mismatch: value` | obj, lto | linux-gnu, windows-msvc |
| `duplicate-strong` | link error (duplicate symbol) | `duplicate symbol: shared` | obj, lto | linux-gnu, windows-msvc |
| `undefined` | link error (undefined symbol) | `undefined symbol: missing_fn` | obj, lto | linux-gnu, windows-msvc |
| `weak-undef-guarded` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `import-attrs` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `pragma-comment-lib` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `native-callback` (P3) | the sorted array | `native function 'qsort' (<module>) takes a C function pointer; passing C functions to native code is not supported for MSIL yet` (M15-M23: `...; passing functions to native code needs phase 3 thunks`) | obj, lto | linux-gnu, windows-msvc |
| `static-same-name` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `inline-comdat` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `byval-sret-xtu` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `knr-def-xtu` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `main-not-first` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `data-only-tu` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p2c-bsymbolic` | `-Bsymbolic` native libraries | the native transcript; each assembly calls its own definition, with `msil-ld`'s warning | obj, lto | linux-gnu, windows-msvc |
| `p2c-cycle` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `p2c-weak-def` | transcript | the native transcript | obj, lto | linux-gnu, windows-msvc |
| `fini-array` (P3) | `main`, then the `.fini_array` entry at exit (glibc) | `global destructors are not supported yet: p_fini in <file>` | obj, lto | linux-gnu |
| `crt-xt` (P3) | `main`, then the `.CRT$XT` entry at exit (MSVC CRT) | `global destructors are not supported yet: p_term in <file>` | obj, lto | windows-msvc |
| `atexit-order` (P3) | the handlers in the reverse order of registration | `undefined symbol: atexit` | obj, lto | linux-gnu, windows-msvc |
| `variadic-def-xtu` (P3; transcript since M26) | 42 | `variadic function definitions are not supported for MSIL yet` (until M26; since M26 the native transcript) | obj, lto | linux-gnu, windows-msvc |
| `sjlj-xasm` (M27) | each program site returns the value of the library's `longjmp`, and 1 for `longjmp(b, 0)` | the native transcript (a row that Phase 3 adds, plan 5.17.12) | obj, lto | linux-gnu, windows-msvc |

The P3 rows cover everything plan 5.9.16 leaves to Phase 3: thread-local data (`p5-tls`),
destructors (`p6-dtors`, and the destructor tables `.fini_array` and `.CRT$XT*` of `fini-array`
and `crt-xt`), `atexit` (`atexit-order`: `atexit` binds to no native library, because glibc
defines it only in `libc_nonshared.a`, which the tests' E7 sysroot does not have, and the UCRT
does not export it, so the link stops with `undefined symbol: atexit` and its `>>> referenced
by` line on both triples), function
pointers passed to native code (`native-callback`) and a variadic definition called from
another object (`variadic-def-xtu`: `clang -c` reports the definition under `obj`, and a caller
alone gets `calls to variadic functions are not supported for MSIL yet`; `msil-ld`'s LTO reports
the definition under `lto`; M26 made it the first P3 row to print its transcript, with the
milestone in its `From` column, on both pipelines and triples). `sjlj-xasm` is the first row that
Phase 3 adds: a program and a `-shared` library each set up `setjmp` sites, and the library
longjmps to the program's buffers (directly, from a recursion, to `memcpy`'d copies, past a
library frame with its own `setjmp`, and with the value 0), so a throw of one assembly's
`__msil_longjmp` is caught by the other's filter with no shared exception type
(`msil/test/M3/07-sjlj/sjlj-xasm.test`, section 2, "setjmp and longjmp (M27)"). The three cases whose native build
has undefined behaviour,
`weak-def-sig-mismatch/double`, `float-int-mismatch` and `type-mismatch`, and the Windows half of
`initarray-args` stop with their named diagnostics on both pipelines. Measured while M23 was
built, through private lit roots, of the 53 tests (the 52 of `msil/test/M2` that `matrix.txt`
names, and `matrix-coverage.test`): on Windows (.NET 8, .NET 10 through `msil_also_run`, .NET
Framework 4.8) 51 passed through objects and 50 through LTO, in WSL (.NET 10, and .NET 8
through `msil_also_run`) 50 and 49; the rest were the cases of the other triple, UNSUPPORTED
there, and `section-bracket`, which runs through objects only. The one other test that
`matrix.txt` names, `llvm/test/CodeGen/MSIL/object-p7-flags.ll`, checks object content and runs
in `net8`.

### Design.md section 11, Phase 2: what was built and what proves it

| Phase 2 outcome (Design.md 11) | As built | Proven by (leg or tests) |
|---|---|---|
| CIL objects as ECMA-335 modules with a link-info record | `clang -c` (clang-cl `/c`) and `llc -filetype=obj` write netmodules with link-info record v1 (frozen at M20's commit) in a module-level custom attribute and a COFF symbol view for `nm` and `ar` (M19) | `obj-text` (each object of `msil/test/M1` lists like ilasm's object of its object-form text, is deterministic and agrees with its record), `obj-text-wsl` (GNU `nm` and `ar`), the 12 `object-*.ll` tests and the matrix row `p7-flags` in `net8` |
| `msil-ld` | lld's `msil` flavor (M13) with lld/ELF's resolution rules (M14), linking objects, archives, bitcode and library assemblies | the 111 tests of `lld/test/MSIL` in `net8` (and with `LLD_IN_TEST=2` in the gates), the matrix in every leg that runs `msil/test/M2` |
| Direct PE writer | `msil-ld` writes the IL-only PE32+ image through `llvm/lib/CLI` (M17, M20); ilasm is a test oracle only | every lit leg under the default `obj` pipeline; O3 and O6 in `net8`, O4 in `lto`, `programs-lto` and `programs-lto-wsl` (not in `lto-wsl`), the ildasm and ilasm round trip O2 in `roundtrip`; `cli-corpus-check.py --mode copy` |
| Multiple TUs | programs of several files through bitcode (M14) and objects (M20) | `msil/test/M2/00-link`, the matrix, the nine exit programs (`programs`, `programs-wsl`) |
| Archives | lazy extraction by lld's rules, `--whole-archive`, `--start-lib` (M14) | `msil/test/M2/01-archive`, `zoo-archive`, and every exit program (each links static archives; tinf's two archives share member names) |
| Bitcode and LTO | `-flto` bitcode with LTO (M14); ThinLTO, partitions and mixed links (M20) | `lto`, `lto-wsl`, `programs-lto`, `programs-lto-wsl`, `msil/test/M2/02-lto` |
| `-shared` exports | library assemblies with an export class, accessors and properties, a symbol table, two-phase initialization (M22) | `msil/test/M2/04-shared` (also bound to the .NET 8 pack and run on .NET 10 in `refs-net8`), the 15 `shared-*.test` of `lld/test/MSIL` |
| Assembly-to-assembly linking | programs and libraries link against libraries (late binding to exports, cross-assembly relocations, cycles through interface libraries), and C# programs call them (M22) | `msil/test/M2/04-shared` (a C# consumer compiled by csc, required in `net8`), the `p2c-*` rows of the matrix |
| P/Invoke resolution from native export tables | `msil-ld` binds undefined functions to the native libraries of the link (ELF shared objects and scripts, import libraries, DLLs) with the library names a native link records (M15), and imports native variables (M20) | `msil/test/M2/03-native`, the matrix rows `pragma-comment-lib` and `import-attrs`, the 23 `native-*.test` of `lld/test/MSIL`, KISS FFT's C math calls |
| BCL references bound from reference assemblies | `msil-ld --reference` binds every base class library member the output needs by searching reference assemblies; without them, a built-in `[mscorlib]` table (M21) | `refs-net48`, `refs-net8`, `refs-net10`, `msil/test/M2/05-refs` (`mscorlib-safe` on every runtime), the 17 `bcl-*.test` of `lld/test/MSIL` |

### Tests in the tree at the Phase 2 exit

| Suite | Tests |
|---|---|
| `llvm/test/CodeGen/MSIL` | 139: 131 llc tests (`.ll`), 7 MIR tests and `irsymtab-linker-options.ll` |
| `llvm/test/MC/MSIL` | 9 |
| `clang/test/CodeGen/MSIL`, the driver tests | 22, and `clang/test/Driver/msil-toolchain.c`, `msil-link.c`, `msil-lto.c`, `msil-header-search.c`, `msil-object.c`, `msil-shared.c` and `clang/test/Preprocessor/init-msil.c` |
| `lld/test/MSIL` | 111: 28 `obj-`, 23 `native-`, 17 `bcl-`, 15 `shared-` and 28 others |
| `llvm/test/tools/llvm-cil-dump`, `llvm-cil-copy` | 14 |
| `msil/test/M1` | 143: 99 C programs, 43 IR files and one test with `-g` |
| `msil/test/M2` | 127: `00-link` 12, `01-archive` 5, `02-lto` 9, `03-native` 15, `04-shared` 14, `05-refs` 12, `06-det` 3, `07-equiv` 5, `08-semantics` 47, `09-hosted` 5 |
| `msil/test/Programs` | 169: the nine programs, their nine `det` tests, `det/check-recipe.test` and the 150 tests of c-testsuite |
| `msil/test/harness` | 115: `prog/` 16, `legs/` 13, `pipeline/` 6, `pipeline-obj/` 5, `equiv/` 11 and 64 at the top level (this table said 112, with `pipeline/` 3, until M24) |
| Unit tests | `MSILTests`, the MSIL cases of `TargetParserTests` and `MCTests`, and `CLITests` (21 suites and 426 tests, of which the gates require at least 210, and at least 9 of `CLISymbolTableTest`) |

### The phase gate, CI and determinism

From M23 the legs of `msil/utils/ci/lit-legs.ps1` and `lit-legs.sh` are the set of plan 5.12.11
(GettingStarted.md section 7 lists them, and the old names with the legs that replaced them):
`net8` runs every MSIL FileCheck directory and `msil/test` through objects with `msil_also_run`,
the old `obj`, `obj-wsl`, `net10`, `net8-tc0` and `wsl-net10-tc0` legs are folded into `net8` and
`wsl-net10`, and `programs`, `programs-lto` and `det` (with their WSL twins) and `ctest` (Windows only) read the
exit corpus. `run-m1-gate.ps1` adds two rows of its own: `corpus` (`fetch.py --check` of all twelve
entries before the legs, with `-FetchCorpus` a fetch first) and `determinism`
(`msil/utils/ci/det-manifest.py build` from two work directories and `compare`). It clears
`MSIL_CORPUS_SKIP`, so the phase gate always runs CoreMark and c-testsuite.

The CI workflow (`.github/workflows/msil-ci.yml`, still dispatched by hand only) caches the
corpus with `actions/cache` keyed on `manifest.json` and, since M24, on `MSIL_SKIPLIST_SHA256` (the
first 16 hex digits of the skip list's SHA-256: actions/cache rejects the list's commas), fills it
with `fetch.py --cache` and checks
it with `--check`, both with `--skip` of the workflow's `MSIL_CORPUS_SKIP`. At the Phase 2 exit
that was `coremark,c-testsuite` (the CI licences of those two were unverified, plan section 10
item 11), so their tests were UNSUPPORTED there and the `ctest` leg was a SKIP row, never a pass;
since M24 the variable is empty (user decision R23), and the CI fetches and runs every entry.
After the legs each job writes
a manifest of the SHA-256 of every CIL object and archive it builds from `msil/test/M1` (both
x86_64 MSIL triples, `-O0` and `-O2`), and the `determinism` job requires the Linux and Windows
manifests to be equal. Images are compared within each host only (`det`, `det-wsl` and the CI's
`det` leg), because neither CI host can link the other OS's triple (section 3).

### Phase 1 exit criteria (Design.md section 12)

Phase 1's criteria, as M10 and M11 met them and later milestones kept them. Since M23 the same
tests build through CIL objects by default, and the .NET 10 and `DOTNET_TieredCompilation=0` runs
named below are `msil_also_run` entries of `net8` and `wsl-net10`, which also run what the `obj` and
`obj-wsl` legs named below ran (the Phase 2 criteria above).

| Criterion | How Phase 1 meets it |
|---|---|
| About 25 small C programs compile at `-O0` and `-O2`, run, and match native clang's output, as a lit suite in CI | `msil/test/M1/11-programs/` has 20 programs (fib, sieve, quicksort over a global array, mergesort, n-queens, hanoi, matrix multiplication, crc32, a string table with relocations, a bytecode VM dispatching through a function-pointer table, fnv1a, string functions, bignum addition, life, fixed-point mandelbrot, collatz, a struct-heavy simulation, linked lists and binary trees in static pools, K&R code). With the struct and function-pointer programs of `08-fnptr/`, `09-structs/` and `10-calls/` and the other execution tests in `msil/test/M1/` (143 in all: 99 C programs, 43 IR files and one test that compiles a C program with `-g`), each test runs at `-O0` and `-O2` and its transcript (stdout and exit status) must equal the one a native clang build produces (on Windows linked with the compiler-rt builtins of the Visual Studio LLVM, for the `__int128` helpers a native build calls; for the Linux triple in WSL, a native Linux build linked on Windows and run in WSL, the E7 oracle of GettingStarted.md section 7); the gate also runs every C program of `msil/test/M1` at `-O1`, `-O3`, `-Os` and `-Oz` and every IR test that uses `%{msil_ll}` (40 of the 43) at `-O1` and `-O3` (the `more-levels` leg, on .NET 8); only the three trap tests `01-int/trap-call-before-div.ll`, `01-int/trap-call-before-rem.ll` and `03-control/trap.ll` pin `-O0` and `-O2` in every leg, through CIL objects or, under `asm`, through llc's text and ilasm. The `-g` test, `01-int/calls-arith-debug-info.test`, is a `%{msil_prog}` composite of `calls-arith.c` with `-g` (`%{msil_copts}` is `-g`, `%{msil_expect}` is `calls-arith`): it runs at each leg's `msil_opt_levels` (so `more-levels` runs it at `-O1`, `-O3`, `-Os` and `-Oz`) and gets the composite's runs (`msil_also_run`'s runtimes, the native oracle, .NET Framework), and under `asm` it adds `clang -S -g` and ilasm at `-O0` and `-O2`. The gate runs the suite on .NET 8 (tiered and with `DOTNET_TieredCompilation=0`), .NET 10, .NET Framework 4.8, and in WSL on a private .NET 10 for `x86_64-unknown-linux-gnu-msil` (tiered and optimizing JIT), assembles the programs with the Framework ilasm, the modern Windows ilasm and the Linux ilasm, and round-trips them through the modern ildasm and ilasm (Design.md 5.5). It also runs the upstream regression tests of the 82 upstream files the fork changes (426 lit tests, all of `TargetParserTests` and `MCTests`, and `LLDAsLibAllTests`; the upstream-hooks check of GettingStarted.md section 7). Since M18 it also requires that the backend's binary encoding of every method of the C programs of `msil/test/M1`, at `-O0` and `-O2`, equal what ilasm assembles from the same text (the `encoder-parity` leg; section 2, "Binary CIL"). Since M19 it also requires that the CIL object `clang -c` writes of each C program of `msil/test/M1` at `-O0` and `-O2`, and of each program of `11-programs` for the Linux triple, list exactly like ilasm's object of its object-form text, link-info record included, come out the same from two directories, open in `mdcanon` and both ildasms, agree with its record, and give `llvm-nm`, `llvm-ar` and, in WSL, GNU `nm` and `ar` the symbols of plan 5.8.6 (the `obj-text` and `obj-text-wsl` legs; section 2, "CIL objects"). Since M20 the `obj` leg runs every test of `msil/test/M1` again as a program that `msil-ld` links from CIL objects (`clang -c`, or `llc -filetype=obj` for the IR tests) into an image of its own, at `-O0` and `-O2`, on .NET 8 and .NET Framework 4.8 against the native oracle, with the equivalence oracles O3 (the image of the one-object link lists exactly like ilasm's image of the same file's `-S` text, up to the normalizations of section 2) and O6 (it gets no PEVerify metadata message that ilasm's image does not get), and the `obj-wsl` leg runs the programs of `11-programs` and `msil/test/M2` that way in WSL on .NET 10 (section 2, "CIL object links and the image"). Since M21 the legs `refs-net48`, `refs-net8` and `refs-net10` run `11-programs`, `msil/test/M2/00-link` and `msil/test/M2/05-refs` through CIL objects linked against a reference pack: the .NET Framework 4.8 reference assemblies on .NET 8 and .NET Framework 4.8 (with O3 up to the assembly scopes, and O6), the .NET 8 pack on .NET 8 and the .NET 10 pack on .NET 10 (ILVerify against the pack, PEVerify skipped), and `check-mscorlib-safe.py` runs every entry of `msil-ld`'s built-in `[mscorlib]` table on .NET Framework 4.8, .NET 8, .NET 10 and WSL .NET 10 (section 2, "Reference assemblies and the base class library"). Since M22 the legs that run `msil/test/M2` also run its `04-shared` directory and the library rows of the link-semantics matrix: programs linked against libraries that the test builds with `msil-ld -shared` (a library and its program, two- and three-library cycles, initialization order, shared C library state, a missing library and a missing member, and a C# program compiled by csc against a library), against native oracles built from the same sources as DLLs on Windows and as `-Bsymbolic` ELF shared objects in WSL, also with `DOTNET_TieredCompilation=0` and bound to the .NET 8 pack on .NET 10 (section 2, "Libraries and assembly-to-assembly linking"). CI (`.github/workflows/msil-ci.yml`) runs the same scripts as the local gate; it has a manual trigger only until the repository owner enables more |
| FileCheck tests on the emitted `.il` | 138 llc and MIR tests in `llvm/test/CodeGen/MSIL` (131 `.ll`, among them M23's `ctor-envp-text.ll` for constructors that take `argc`, `argv` and `envp` in whole-program text on the Linux triples (glibc and musl) and their error on the Windows triples, M22's `asm-comment-barrier.ll` for inline asm whose template holds only comments, `lto-module-flags.ll` for the module flags of `msil-ld`, `imports-linked.ll` for the linked import mode of M15, the 12 `object-*.ll` tests of M19, which write CIL objects with `llc -filetype=obj`, read them back with `llvm-cil-dump`, `llvm-nm` and `llvm-ar` and compare them with ilasm's objects of their object-form text, and M20's `sections-whole-program.ll`, `reloc-loop-threshold.ll`, `function-bitcasts-lto.ll` and `imports-linked-data.ll` for the named sections, the relocation loop, the call adapters of LTO and the data imports of linked text, and 7 `.mir`; both x86_64 triples, the aarch64 triples where the ABI differs, ilasm round trip where a module is complete; since M18 they pin the shortest forms and `nomangle`) and one test there of the bitcode symbol table (`irsymtab-linker-options.ll`), the 9 MC tests of `llvm/test/MC/MSIL` (M18: `llc -show-mc-encoding` for every operand kind, branches at the short-form boundaries, `switch` entries and the synthesized `.cctor` and `'<msil>Main'`, the shortest forms, the BCL members, every operand class in both spellings of `-M object-form`, `nomangle` on four triples with its ImplMap flags 0x0201 read back from ilasm's image, and the clean error of `llvm-mc -filetype=obj`), 22 clang tests in `clang/test/CodeGen/MSIL` (including `design-milestone1.c`, Design.md 12's literal command on fib, and, since M19, `emit-obj.c`, whose `cc1 -emit-obj` writes CIL objects and which reads the headers and record of the objects of `-c` and clang-cl `/c`, and `section-globals.c`, whose constructor registered in `.init_array` or `.CRT$XCU` compiles since M20 and runs from `.cctor`), the driver tests in `clang/test/Driver/msil-toolchain.c` and, for the MSIL toolchain of M14, `msil-link.c` (with M15's `--ucrtbase-imports` on windows-msvc), `msil-lto.c` and `msil-header-search.c`, and, for M19, `msil-object.c` (`-c` and clang-cl `/c` write CIL objects: their cc1 jobs and errors, and the bytes from two directories, `llvm-nm` letters and object-form text of what they write), and, for M22, `msil-shared.c` (`-shared` on the four x86_64 MSIL triples and clang-cl `/LD` and `/LDd` give `msil-ld` `--shared`), the 111 `msil-ld` tests in `lld/test/MSIL` (by prefix 28 `obj-`, 23 `native-`, 17 `bcl-`, 15 `shared-` and 28 others: `dispatch.test` of M13, 24 of the 25 of M14, ten of which M15 updated to its rules, the 21 `native-*.test` of M15, whose ELF shared objects, import libraries and DLLs `yaml2obj`, `llvm-mc`, `ld.lld`, `lld-link` and `llvm-lib` make, the 25 `obj-*.test` of M20, which link CIL objects of `llc -filetype=obj` and read the image with `llvm-cil-dump`, and M21's 17 `bcl-*.test`, which bind against the synthetic reference assemblies of `Inputs/fakepack/` (ilasm sources, their `yaml2obj` images and the generator `gen.py`), with `obj-ctors-null.test` and `start-stop-hidden.test` for two follow-ups of M20, and M22's 15 `shared-*.test`, which build libraries with `msil-ld -shared` and link programs and libraries against them, and `lto-code-model.test`, `native-object-inputs.test`, `obj-ctors-args.test` and `obj-ctors-main-args.test` for three of the four defects of the Rust experiment, and M23's `output-name-netcore.test` for the warning about a `.exe` bound to .NET's core library and `native-alternatename.test` for `/alternatename` over native machine code; `dispatch.test` and `dispatch-coff.test` check which program names reach `msil-ld` and that the other lld flavors, COFF's included, dispatch as before; all but `dispatch-coff.test` also run with `LLD_IN_TEST=2`), the 14 tests of the ECMA-335 tools `llvm-cil-dump` and `llvm-cil-copy` in `llvm/test/tools` (M17; their inputs are `yaml2obj` copies of ilasm images), and unit tests in `llvm/unittests/Target/MSIL` (`MSILImportsTest` pins the standalone import table and the linked import mode; M18's suites `MSILCILRecords`, `MSILBCLMembers`, `MSILBranchForms`, `MSILMCCodeEmitter` and `MSILAsmBackend`, 42 tests, pin the 219 CIL records against `CILOpcodes.def`, the BCL list, the choice of branch forms, the bytes and fixups of every record and the asm backend, and `MSILTargetStreamerTest` the streamer and both spellings of every operand class) and, for the ECMA-335 library (its headers and the link-info record of M13, its writer half of M16, its reader, PE writer, codecs and dumper of M17, and the link model of M20), `llvm/unittests/CLI` (`CLITests`, 21 suites; 426 tests, at least 210 by the floor of the gates from M20; since M22 `CLISymbolTableTest` has 19, at least 9 by a second floor, for the symbol table's INTERFACE flag and ABI descriptors) |
| `ilverify` reports no stack-shape errors | replaced by the verification policy of section 4 (decision D21, approved by the user 2026-10-12), enforced in every gate |

## 2. What works

### Toolchain and output

- `clang --target=<msil triple> -S` and `llc` write ILAsm text; `ilasm -dll -pe64 -x64` (the
  .NET Framework 4.8 ilasm or the NuGet ilasm 10.0.12) assembles it. One C file (one LLVM module)
  is one assembly, and so is a program of several files that `msil-ld` links (M14, below), whose
  image `msil-ld` writes itself since M20, without ilasm ("CIL object links and the image"
  below). Every optimization level works.
- Since M18 the text uses the shortest instruction forms, short branches (`br.s`, `blt.s`, ...)
  wherever the target is in reach included, and every P/Invoke is `pinvokeimpl("<library>"
  nomangle cdecl)`; `llc -show-mc-encoding` prints the binary encoding of every instruction
  ("Binary CIL" below).
- The module references only `mscorlib` (D10), so one assembly runs on .NET 8, 9 and 10 and, for
  Windows triples, on .NET Framework 4.8 (as an `.exe`). The gate runs .NET 8, 10 and Framework
  4.8; .NET 9 was only covered by the planning experiments. `msil-ld` writes such an image too
  when the link has no reference assemblies; with them (M21) it binds the base class library to
  the assemblies given ("Reference assemblies and the base class library" below).
- C functions become static methods of `<Module>`: `public` for external linkage, `assembly`
  otherwise. A generated `'<msil>Main'(string[])` is the entry point (a library that `msil-ld
  -shared` links has none, M22: "Libraries and assembly-to-assembly linking" below). It calls
  `main(void)`, or
  `main(int, char **)` with a NULL-terminated `argv` built from
  `Environment.GetCommandLineArgs()` (`argv[0]` is the `.dll` path under `dotnet x.dll`). Since
  M20 a narrow integer result (`short`, `char` or `_Bool main`) counts as `int` on every output,
  and a `main` of an `int` and a pointer-sized integer gets `argv` too; any other signature of
  `main` is an error (D27).
- The assembly is named after the source file's stem, or `-mllvm -msil-assembly-name=<name>`
  (D28); in a program that `msil-ld` links, after the output file (M14, below).
- `-c` (clang-cl `/c`) writes a CIL object since M19, and so do `llc -filetype=obj` and `clang
  -cc1 -emit-obj` ("CIL objects" below). `-flto -c` and `-emit-llvm -c` write LLVM bitcode.
  Without `-S` or `-c`, clang compiles each source to a CIL object (to bitcode with `-flto`) and
  links the program with `msil-ld` (M14, below); in M14-M19 such a command compiled to bitcode,
  because `msil-ld` linked CIL objects only from M20. Before M19 `-c` wrote bitcode as `-flto
  -c` does, `-fno-lto -c` stopped with the driver error `CIL object files are not supported for
  MSIL target '<triple>' yet; use -flto to write LLVM bitcode objects, or -S to write ILAsm
  text` (M13's text; before M14 every `-c` and every link stopped there), and `llc
  -filetype=obj` with `MSIL object file emission is not implemented; use -S (ILAsm text)`.
  Assembler input (`-x assembler`, `.s` and `.S` files) and an assemble step (`-save-temps` or
  `-save-temps=obj` with `-c` or, since M20, on a command that compiles and links without
  `-flto`, `-via-file-asm`, clang-cl's `/FA` and `/Fa`, which an explicit `-flto` ignores) stop
  with `assembling ILAsm text is not supported for MSIL target '<triple>'; compile C or LLVM IR
  sources instead, or use -S to write ILAsm text`, and `-fno-integrated-as` with `-c` (since M20
  also on such a command) with `there is no external assembler that can be used on this
  platform`. `llvm-mc -filetype=obj` and `clang -cc1as -filetype obj`, which crashed or asserted
  before M18, stop with `assembly parsing is not supported for MSIL`.
- `msil-ld` is lld's flavor `msil` (M13): `msil-ld` (a copy of `lld`), `lld -flavor msil` and
  every program name with an `msil` component (such as `x86_64-unknown-linux-gnu-msil-ld`)
  start it, and the other flavors (`ld.lld`, `lld-link`, `ld64.lld`, `wasm-ld`) dispatch as
  before. M13's stub, which linked nothing, is a linker since M14 (below).
- `#pragma comment(lib, "<name>")` (M13) is kept on every MSIL triple, as the native triple
  spells it in `!llvm.linker.options`: `-l<name>` on the Linux triples, `/DEFAULTLIB:<name>.lib`
  on the Windows ones. The bitcode symbol table of an MSIL module carries these options, as it
  does for COFF, and `msil-ld` links the libraries they name (M15, "Native libraries and
  P/Invokes" below); `-S` output does not use them. The Linux MSIL triples
  accept only the `lib` kind and ignore the others with clang's warning, as ELF triples do; the
  Windows MSIL triples accept every kind, as MSVC triples do. Before M13 the pragma was dropped
  silently on the Linux triples.
- Bitcode of an MSIL triple and bitcode of its native triple are compatible
  (`Triple::isCompatibleWith`, M13), so the IR linker links them without the warning
  `Linking two modules of different target triples`.
- Unsupported input ends in an error that names the function or feature, with exit status 1,
  never a crash.
- `-mllvm` passes backend options from clang as llc takes them, and llc's stop points
  (`-stop-after=`, `-stop-before=`) work at every MSIL pass from `msil-isel` on: llc stops
  there, and the MIR it prints passes the machine verifier. The MIR of instruction selection
  reads back and compiles on with `-start-after=msil-isel` to the same IL as the full pipeline
  (GettingStarted.md section 8). Reading MIR back has three limits, all from upstream code;
  none of them changes the IL of a normal compile:
  - MIR with a floating-point infinity or NaN constant reads back at no stop point,
    `msil-isel` included: `CONST_F32` and `CONST_F64` print it as `float +inf`,
    `double -inf` or `double +qnan`, which the MIR parser rejects
    (`expected a floating point literal`), an upstream MIR printer and parser mismatch that
    WebAssembly shows too.
  - For a function that takes block addresses (computed goto), the IL of
    `-start-after=msil-isel` lacks the `@tmpN: // Address of block that was removed by CodeGen`
    labels that the full pipeline prints; every other line is the same. IndirectBrExpand, which
    runs before instruction selection, replaces each `blockaddress` with the block's number, so
    the IR inside the MIR takes no block address any more, while the full pipeline still prints
    an unused label for each block whose address the input IR took.
  - MIR printed at `branch-folder` or a later stop point does not read back yet when a `switch`
    became a jump table (`llc -run-pass=none` asserts `Cannot create an empty jump table!`:
    BranchFolder empties the table the MSIL `switch` does not reference, an upstream MIR
    printer and parser issue that WebAssembly shows too).

### Programs of several files (M14)

How to compile, link, assemble and run such a program, and every option, is in
GettingStarted.md section 3 ("Programs of several files").

- **clang's MSIL toolchain.** Every Linux, windows-msvc and windows-gnu MSIL triple gets
  `MSILToolChain` over its native toolchain (Linux, MSVC or MinGW), which keeps the native
  header search, predefines and ABI; any other MSIL triple (Darwin, FreeBSD, Cygwin, ...) ends
  with `unknown target triple '<triple>'`, also for a command that only links, and never runs a
  native linker. `-flto -c` writes LLVM bitcode (`-emit-llvm-bc -flto=full`), as plain `-c`
  did until M19 (it writes CIL objects since then, "CIL objects" below) and every compile of a
  command that also links did until M20 (since M20 such a compile writes a CIL object too),
  and a link runs `msil-ld` (never a native linker) with the triple's C library (`-lc -lm`,
  `-lucrt -lkernel32 -loldnames --ucrtbase-imports`, ...), the LTO level of `-O` (since M20 only
  when the link has `-flto`) and the `-L`, `-l` and `-Wl` options in command-line order; the
  default output is `a.exe`, and `-nostartfiles` is
  accepted silently, because MSIL has no crt files. On the `-S` command line only
  `-mrelocation-model static` (instead of PIC) and the missing `-funwind-tables=2` change (on
  the aarch64 triples also two target
  features, `-fmv` no longer off and `+outline-atomics`, from the compiler-rt runtime default),
  and the IL is the same: 495 `-S` compiles of the 99 C programs of `msil/test/M1` (both
  x86_64 triples at `-O0` and `-O2`, `aarch64-unknown-linux-gnu-msil` at `-O2`) gave identical
  IL and diagnostics.
- **What `msil-ld` does.** It links LLVM bitcode files and archives of them (and since M20 CIL
  objects and archives of them, "CIL object links and the image" below), in command-line order,
  by lld's rules: archive members are lazy (also through `-l`, `--start-lib`/`--end-lib`;
  `--whole-archive` loads them all), and, as in lld, every member that defines a runtime
  library-call name of the target is extracted before LTO (a limit, below). Symbols resolve by a
  port of lld/ELF's resolver (plan 5.9.5) in either input order: strong, weak and common
  definitions, weak undefined references, aliases, and COMDAT groups (the first copy wins; the
  selection kinds `exactmatch`, `largest` and `samesize` are an error naming the group). LTO
  compiles the merged program, in which only `main` and the `-u` symbols stay visible, and
  `--lto-emit-asm` writes its ILAsm text, which `ilasm -exe` assembles into one image for .NET
  and .NET Framework; since M20 LTO writes CIL objects in memory instead, `msil-ld` writes the
  image, and `--lto-emit-asm` is optional (in M14-M19 every link needed it and ilasm, and any
  other LTO link, ThinLTO bitcode and `--lto-partitions` above 1 stopped with `ThinLTO,
  --lto-partitions and LTO without --lto-emit-asm need CIL object output, which this msil-ld
  does not have; use --lto-emit-asm (clang: -Wl,--lto-emit-asm) to write ILAsm text`). The
  assembly is named after the output (`--assembly-name` or `-soname` name another), through the
  module flag `msil-assembly-name`. A function that no input defines binds to a native library
  of the link (M15, "Native libraries and P/Invokes" below), and a symbol that binds nowhere is
  `undefined symbol: <name>`. (In M14 the backend bound such functions through the Phase-1
  import table, D14, as it still does for a module that has `msil-ld`'s module flag `msil-lto`
  without M15's `msil-linked`.) Bitcode from stock clang for the native triple links with one
  warning per link (plan Q12; its limits are in GettingStarted.md section 3); every input must
  have the link's architecture, OS and environment. The link's triple (`--target`, else the
  first bitcode input's with `-msil` appended) must be one of D6's, x86_64 or aarch64 on Linux,
  windows-msvc or windows-gnu: any other, such as that of stock bitcode for Darwin or i686,
  stops the link with `unsupported target triple '<codegen triple>' for MSIL`. Diagnostics use
  lld's texts (`duplicate symbol`, `undefined symbol`, `undefined hidden symbol`, `symbol type
  mismatch`, `TLS attribute mismatch`, `unable to find library`, ...), and `-Map`,
  `--why-extract`, `--reproduce`, `--trace` and `-y` work as in lld. The same inputs give the
  same output byte for byte (the `det` leg).
- **What `msil-ld` does not do yet.**
  - Call native functions with aggregate parameters or results, and native functions that take
    C function pointers (Phase 3): "Native libraries and P/Invokes" below. Native variadic
    functions bind since M26.
  - `-r`, which is never supported. Native data, entry points other than `main` and
    `--gc-sections` came with M20, reference assemblies (`--reference`) with M21, and `-shared`
    and the .NET libraries that this toolchain builds with M22 ("Libraries and
    assembly-to-assembly linking" below): in M14-M21 `-shared` was `-shared is not supported
    yet`, and in M21 such a library given as an input was `<path>: linking .NET libraries built
    by this toolchain is not supported yet` (every other .NET assembly is a reference assembly
    since M21; in M20 a .NET assembly was `<file>: .NET assembly inputs are not supported yet`,
    and in M14-M19 `<file>: linking CIL object files and .NET assemblies is not supported yet`,
    as was a CIL object).
  - Leave out an archive member that nothing references when it defines a runtime library-call
    name of the target (`fmod`, `floor`, `memcpy`, ...). As lld does, `msil-ld` extracts every
    such bitcode member, so its constructors run and its other definitions and references join
    the link, which can give `duplicate symbol` or `undefined symbol` errors that a native
    static link without LTO would not give. Native LTO through lld behaves the same (plan
    5.9.13; narrowing the names is left for phase 3).
- **LTO and argument promotion.** LTO makes every function but `main`, the `-u` symbols and
  (since M20) the symbols that CIL objects of the link reference internal, so the optimizer may
  change the parameters of the others.
  In M14-M23 `MSILTTIImpl::areTypesABICompatible` kept ArgumentPromotion from turning a pointer
  parameter into a by-value `half` or `bfloat` one (`_Float16`, `__bf16`), which could need the
  helpers of section 3, so that a program such as `msil/test/M1/02-fp/i128-fp-conv.c` linked
  through `msil-ld` at `-O2` as it compiles with `-S` (plan D33 as amended for M14). Since M24
  both pass as their 16-bit pattern in an `int32`, so such a parameter costs no conversion at
  the call, and the hook accepts every type.

### Native libraries and P/Invokes (M15)

How to link against native libraries, with examples, is in GettingStarted.md section 3
("Native libraries and P/Invokes"); plan 5.10 has the contract.

- **What `msil-ld` reads.** Every native library on the command line or found by `-l`, through
  `llvm::object`, in the object format of the triple's OS only. On the Linux triples: ELF
  shared objects (the `.dynsym` definitions with their symbol versions) and GNU ld scripts
  (`GROUP`, `INPUT`, `AS_NEEDED` and `-l` inside them, found as lld/ELF finds them, and an
  absolute path under `--sysroot` when the script lies inside the sysroot, as glibc's `libc.so`
  needs). On the Windows triples: COFF import libraries (short import members with lld-link's
  name types, and MinGW's long-format members), the weak-alias objects of `oldnames.lib` and
  the export tables of native DLLs. Also archives of native objects and, since M22, native
  object files given on the command line, whose definitions are only named in an error ("Rust
  bitcode" below). A library of the other format, given on the command line, by `-l:<file>`
  or by a script, is an error, `<path>: ELF file cannot be imported for target <triple>` on a
  Windows triple (lld-link rejects an ELF input) and `<path>: PE/COFF file cannot be imported
  for target <triple>` on a Linux one (ld.lld rejects a DLL and ignores COFF import members);
  `-l` passes over such a candidate (`--verbose`: `skipping ` and that text) and goes on with
  the next one. A file's machine and ELF class must match the triple (`<file>: ELF machine
  EM_AARCH64 does not match target <triple>`, and the COFF and PE forms). Every file is read
  through the driver, so `--reproduce` captures it.
- **Names (plan Q13, 5.10.11).** A P/Invoke names the module as a native link records it,
  verbatim: the ELF `DT_SONAME` (`libc.so.6`, `libm.so.6`), else the file name; for an import
  library the DLL name of the import member (`api-ms-win-crt-stdio-l1-1-0.dll` from `ucrt.lib`,
  `KERNEL32.dll`, `ucrtbase.dll`); for a DLL that `msil-ld` reads (on the command line, by `-l`
  or by `-l:`) the DLL's file name as found (`native.dll`, `Renamed.DLL`), never the name in
  its export directory, which differs for a DLL renamed after it was linked; never a bare
  `libc`. The entry is the export name: `#<n>`
  for an import by ordinal only (`htons` from `ws2_32.lib` is `WS2_32.dll` `#9`), the
  `EXPORTAS` name, the target of an oldnames alias (`strdup` is `_strdup`). The
  `--lto-emit-asm` text declares each bound function as
  `.method assembly hidebysig static pinvokeimpl("api-ms-win-crt-string-l1-1-0.dll" as
  "_strdup" nomangle cdecl) native int 'strdup'(native int) cil managed preservesig {}`:
  `assembly`, where `-S` prints its standalone imports `public`, and `nomangle` since M18
  (ImplMap flags 0x0201, Design.md 5.3's `ExactSpelling`: the runtime looks the entry up by
  exactly that name; before M18 it printed `cdecl` alone).
- **Bindability (5.10.10).** A P/Invoke binds what `dlsym` and `GetProcAddress` reach: an ELF
  default-version (`@@`) or unversioned definition that is neither thread-local nor
  `GLIBC_PRIVATE` (an IFUNC, such as glibc's `strlen`, is a function: the loader runs its
  resolver), or a COFF import or DLL export of the right kind (an export in a section that is
  not code is data). A call never binds a COFF `DATA` or `CONST` import (for lld-link such a
  member defines only `__imp_<name>`) or a DLL's data export: lookup goes on with the later
  libraries, as in lld-link, and `'<name>' in <module> is data, but <file> calls it as a
  function` is reported only when no later library binds the name. Among ELF libraries the
  first definition wins whatever its type, as with `ld.so`. A definition that cannot
  be bound is kept for the error that names it when nothing else binds the symbol: only a
  hidden version (`symbol 'f' in libfoo.so.1 has only the non-default version f@V1, which a
  P/Invoke cannot bind`), thread-local data (`symbol 'errno' in libc.so.6 is thread-local data
  and cannot be imported; use <errno.h>`, the advice for `errno` only: `h_errno` or a library's
  own `__thread` variable gets the text without it), a `GLIBC_PRIVATE` symbol, and machine
  code in a native archive (`symbol 'atexit' is defined only in native object code
  (<path>/libc_nonshared.a(atexit.oS)); MSIL cannot link machine code`).
- **Resolution order.** Objects and archive members first, by lld/ELF's rules (section 2);
  then the native libraries in command-line order, where the first bindable definition wins
  and two libraries that define one name are no error. A native definition is bound late: it
  never preempts a definition of the program and never extracts an archive member, so a program's
  own `malloc` replaces the C library's for the program's code only (native code keeps calling its
  own). Memory that crosses between the two heaps corrupts one without a diagnostic, silent with the
  user's OK until FX-9 adds a warning (item 14 of 'Silent states with the user's OK' in section 2,
  R-a's entry). A weak undefined symbol that nothing defines stays null (M12). Anything else is
  `undefined symbol: <name>`. Since M24 the lazy input `<trailer>` comes between the archives and
  the native libraries, and four classes of names never bind to a native library (section 2, "Phase
  3 foundations (M24)"): compiler-runtime helpers, toolchain helpers (`__msil_*`), the `setjmp`
  family and, on the Windows triples, `__atomic_*`. Since M25 the driver passes the toolchain's
  helper archive `clang_rt.builtins` after the default libraries, so its members resolve the
  compiler-runtime helpers and, on the triples whose native `long double` is wider, the native `long
  double` functions that have a `double` counterpart, before any native library (section 2, "The
  helper archive (M25)").
- **Checked after LTO.** Bitcode symbol tables carry neither the import attributes nor the
  library calls that the optimizer adds (`printf` -> `puts`), so `msil-ld` binds and reports
  on the merged module after LTO, before code generation, as lld/ELF and lld/wasm report
  undefined symbols after LTO. Every error is followed by `>>> referenced by
  <file>:(<function>)` lines (`>>> referenced by ld-temp.o` for a name that only the optimizer
  introduced), and only live references count: a call that LTO removed is not reported. A
  hidden, protected or discarded undefined symbol is still reported before LTO. `msil-ld`
  writes the result into the module, as the module flag `msil-linked`, the attributes
  `msil-import-module` and `msil-import-name` on each bound declaration and the named metadata
  `!msil.imports` for the library functions that code generation may call; in that linked
  mode the backend takes every P/Invoke from these annotations and never consults D14
  (5.10.13). A library call that nothing bound is `library call '<name>' was not resolved by
  msil-ld`, and a runtime helper is an error of its own in that text (`--lto-emit-asm`, which
  links no archive): since M25 `runtime helper '<name>' needs the helper archive
  clang_rt.builtins, which only msil-ld links`, for an `__atomic_*` name `runtime helper
  '<name>' is an atomic operation that only msil-ld links` (until M25 `runtime helper '<name>'
  is not available for MSIL yet (phase 3)`). An LTO link into an image takes a helper that code
  generation calls from the helper archive, or reports it as an undefined symbol of
  `<output>.lto.o`, with the class line of M24. A link of CIL objects (M20)
  binds and reports the same way at link time, for the references of live code only (the
  module's code generator already ran when `clang -c` wrote each object), and the checks of
  native callees that M15 made on the merged module after LTO (variadic, not passable natively,
  callbacks, a prototype-less function used only by address) run for every object, LTO's
  in-memory objects included ("CIL object links and the image" below).
- **Native data (M20, plan 5.10.12).** A variable that no file defines and that a native
  library defines as data (glibc's `environ`, `optind` and `stderr`, `msvcrt.dll`'s `_iob`, a
  variable of a library of your own, an `extern` variable with the import attributes) keeps its
  address field, which `'<msil>init_dataimports'()` fills when the program starts, from
  `<Module>::.cctor` before the data relocations and constructors, so initializers that take
  its address work. On the Windows triples it calls `LoadLibraryW` and `GetProcAddress` of
  `kernel32.dll`; on the Linux triples `dlopen(<module>, RTLD_LAZY)` and `dlsym`, which bind
  from the link's libraries like any import (glibc 2.34 and later has them in `libc.so.6`).
  Since M21, when the link's reference assemblies define
  `System.Runtime.InteropServices.NativeLibrary` (the .NET 8 and .NET 10 packs do, the .NET
  Framework's do not), the helper calls `NativeLibrary.Load(string)` and
  `NativeLibrary.GetExport(native int, string)` instead, on every triple, and binds no native
  function for it. `--print-imports` lists the variables as `[data, <version>]` and the
  helper's native functions. A library that cannot be loaded or lacks the name throws
  `System.EntryPointNotFoundException: data import '<name>' not found in <module>` from the
  module initializer (a `System.TypeInitializationException` for the program), as a native
  program fails to start; through `NativeLibrary` the exception is the one `Load` or
  `GetExport` throws (`System.DllNotFoundException` or `System.EntryPointNotFoundException`).
  A Linux link whose libraries define no `dlopen`/`dlsym` (`-nodefaultlibs`) and whose
  references do not define `NativeLibrary` stops with `data symbol '<name>' in <module> cannot
  be imported: no reference defines System.Runtime.InteropServices.NativeLibrary and the native
  libraries define no dlopen/dlsym`. The `--lto-emit-asm` text, which is never bound to
  references (M21), imports native data with M20's helper, so there a Linux link that has
  references, even ones that define `NativeLibrary`, and whose libraries define no
  `dlopen`/`dlsym` stops with `data symbol '<name>' in <module> cannot be imported:
  --lto-emit-asm text is never bound to the references, and the native libraries define no
  dlopen/dlsym`. In M15-M19 such a
  variable was `importing native data symbol '<name>' (<module>) is not supported yet`. A
  function that the program declares and calls but that the library defines as data stays
  `'<name>' in <module> is data, but <file> calls it as a function`.
  On the Windows triples, while the helper binds `LoadLibraryW` and `GetProcAddress` natively, a
  program that also calls one of them itself, through an import library that spells the module
  another way (`KERNEL32.dll`), gets two `<Module>` P/Invokes of one name and signature (item 12 of
  'Silent states with the user's OK' below).
- **Default libraries (Q14, plan 5.10.4).** The driver's default libraries now bind: `-lc -lm`
  on the Linux triples (from a `--sysroot`, such as the E7 sysroot of GettingStarted.md section
  7), `-lucrt -lkernel32 -loldnames --ucrtbase-imports` on windows-msvc (from `LIB` or the
  detected Windows SDK), `-lmsvcrt -ladvapi32 -lshell32 -luser32 -lkernel32` on windows-gnu
  (from the mingw-w64 import libraries of a `--sysroot` or `-L` directory).
  `--ucrtbase-imports` is an import library built into `msil-ld` (Windows targets only; on
  others `--ucrtbase-imports needs a Windows target, not <triple>`) that binds the 11
  functions native programs take from vcruntime, which `ucrt.lib` lacks: `memcpy`, `memset`,
  `memmove`, `memcmp`, `memchr`, `strchr`, `strrchr`, `strstr`, `wcschr`, `wcsrchr` and
  `wcsstr`, to `ucrtbase.dll`, which exports all of them. A `-lvcruntime` of yours comes
  earlier on the line and wins. `msil-ld` itself has no default libraries.
- **Libraries the program names (5.10.6).** `#pragma comment(lib, "<name>")` and the other
  linker options of bitcode inputs (`/DEFAULTLIB:`, `-l`, `-l:`, the dependent libraries of
  stock ELF bitcode, `/alternatename:`, `/failifmismatch:`) are read from each input when it is
  loaded, from an archive member when it is extracted, and each library is read once. A request
  for an MSVC C or C++ runtime library (`libcmt`, which clang names in every windows-msvc
  object, `msvcrt`, `ucrt`, `vcruntime`, ...) is ignored with a `--verbose` note, because the
  default libraries supply the C runtime; another option is ignored with a warning; a library
  that is not found is `unable to find library from dependent library specifier: <name>` with
  `>>> requested by <file>`. `--no-dependent-libraries` drops them all.
- **`-l` search (5.10.9).** The `-L` directories in order; the first that holds an acceptable
  candidate (`lib<n>.a`, `<n>.lib` and `<n>.dll` on windows-msvc; the MinGW names
  `lib<n>.dll.a` and `<n>.dll.a` too on windows-gnu; `lib<n>.a` and `lib<n>.so` on Linux, where
  `<n>.dll` and `lib<n>.dll` count only as .NET libraries of this toolchain, so `-lfoo` in a
  directory holding a native `foo.dll`, `foo.lib` and `libfoo.so` takes `libfoo.so`, as ld.lld
  does) wins, and inside it a static library (with bitcode members) wins, then (since M22) a
  library assembly that this toolchain built, then an import library or a shared one:
  Design.md 5.2's static-first rule, the opposite of GNU ld's. An archive of machine code
  only is skipped (`--verbose`: `skipping native static archive <path> (no CIL or bitcode
  members)`), and so is a .NET assembly without this toolchain's symbol table, with a warning
  that names `--reference`. `-Bstatic` accepts only static libraries until `-Bdynamic`, `-l:<file>`
  takes that file whatever its kind (one of the other object format is the error above), and
  an empty archive (glibc's `libpthread.a` and `libdl.a` since 2.34) is a static library that
  defines nothing, so the `-lpthread` of `-pthread` links against such a glibc.
- **Reporting.** `--print-imports` prints one line per P/Invoke of the output, sorted,
  `<symbol> -> <module>!<entry> [function|data, <version>|-]` (`puts -> libc.so.6!puts
  [function, GLIBC_2.2.5]`), the library functions that code generation calls (`floor`,
  `sqrt`, ...) included, then for each ELF module `<module>: version floor <version>`, the
  highest default version bound in it, those of the library functions that code generation
  calls included (`-` when none is versioned), also when the link fails. A P/Invoke itself
  has no version: at run time it binds the default version of the library that runs it.
  `-Map` lists the native libraries under `Inputs:` and the bound symbols under `Symbols:` as
  `NativeFunction` or `NativeData` rows with the library as the input, and
  `--trace-symbol=<sym>` prints `<library>: shared definition of <sym>`. Since M20 the map of an
  image also has an `Imports:` section with the token, module and entry of every P/Invoke.
- **Tests.** The 21 `native-*.test` of `lld/test/MSIL` cover each reader, each search rule,
  each rejected kind of definition and each error text of plan 5.10.14 on synthetic libraries
  (yaml2obj, llvm-mc, `ld.lld`, `lld-link` and `llvm-lib /def:` make them). The programs of
  `msil/test/M2/03-native/` call the host's C library through the default libraries (string,
  memory, conversion and `malloc` functions, glibc's IFUNCs and its versioned libm functions,
  `kernel32.lib`, `htons` by ordinal, an oldnames alias, the 11 functions of
  `--ucrtbase-imports`) and a `native.dll` or `libnative.so` that the test builds and ships
  next to the program, and run on .NET 8 and Framework 4.8 and in WSL on .NET 10 against the
  native oracles; `msil/test/M2/09-hosted/` links a hosted glibc program against glibc's real
  `libc.so` and `libm.so` scripts (the optional `hosted` leg, GettingStarted.md section 7).
  Since M20 these programs link through CIL objects (`%{msil_prog}` of the default pipeline,
  and `lto` through bitcode), and `data-import-testlib`, `data-import-glibc` (Linux) and
  `data-import-msvcrt` (Windows) read and write native variables.
- **Native `long double` functions (M25).** `long double` is `double` in MSIL (section 3), but
  on x86_64 and aarch64 Linux (glibc and musl) and x86_64 MinGW the native one is the x87
  80-bit or the IEEE binary128 format, which the native ABI passes in memory, in `ST(0)` or in
  Q registers, so a P/Invoke cannot call a native function of plan 5.10.14's `long double`
  list there (`nativeLongDoubleFunctions` in `lld/MSIL/NativeLibraries.cpp`, 174 names). The
  list holds the C99 and C11 `<math.h>` and `<complex.h>` `l` functions (`sqrtl`, `expl`,
  `powl`, `fabsl`, `frexpl`, `ldexpl`, `modfl`, `nanl`, `nexttowardl`, `cabsl`, ...),
  `nexttoward` and `nexttowardf` (a `long double` parameter), `strtold`, `wcstold` and glibc's
  `l` extensions (`sincosl`, `exp10l`, `significandl`, ...). Since M25 the helper archive
  `clang_rt.builtins` of these triples defines 170 of the 174 names as forwarders to their
  `double` counterparts (`sqrtl` calls `sqrt`, `strtold` calls `strtod`, `nexttoward` calls
  `nextafter`; section 2, "The helper archive (M25)"), and archive members resolve before the
  native libraries, so the native function is never bound and the forwarder computes exactly
  what the C function means when `long double` is `double`. A live call of, or reference to,
  one of the other names that native lookup binds is a permanent link error after LTO, `native
  function 'fromfpl' (libm.so.6) takes or returns a native 'long double', which is not
  supported for MSIL; the helper archive clang_rt.builtins forwards the 'long double' functions
  that have a 'double' counterpart`, with `>>> referenced by` lines. The other names are the
  four whose `double` counterpart has two types (`fromfpl`, `fromfpxl`, `ufromfpl` and
  `ufromfpxl`: C23 made `fromfp` return the floating type where TS 18661-1 returned
  `intmax_t`, and glibc 2.43 exports both), and glibc's TS 18661-3 `_Float64x` and `_Float128`
  functions, every name in which `f64x` or `f128` is followed by the end of the name or by `_`
  (`sqrtf64x`, `expf64x`, `strtof64x`, `strtof64x_l`, `wcstof64x`, `f32addf64x`, `sqrtf128`,
  `strtof128`, `__isinff128`, ...): with clang, glibc's `<bits/floatn.h>` makes `_Float64x`
  the source's `long double` (`double` in MSIL) while the native function passes the x87 or
  binary128 value, and a P/Invoke has no form of the native `_Float128` on any triple. A link
  without the helper archive (`-nostdlib`, or an archive not built) meets the same error for
  every name of the list. Until M25 every name was `native function 'sqrtl' (libm.so.6) takes
  or returns a value that a P/Invoke cannot pass natively yet (phase 3)`. Such a name is never
  bound quietly; a declaration with an explicit `import_module` is exempt (unchecked).
  windows-msvc (x86_64 and aarch64) and `aarch64-w64-windows-gnu`, where the native `long
  double` is `double` too, bind them as before. For a name that stays an error, call the
  `double` function (`sqrt` for `sqrtf64x`, `strtod` for `strtof64x`): it is the same function
  in an MSIL program.
- **Not done yet.**
  - Native variadic functions (`printf`) until M26: `native function 'printf' (libc.so.6) is
    variadic; calls of native variadic functions are not supported for MSIL yet (phase 3)`.
    Since M26 such a call binds to the function's `va_list` variant, or with fixed arity, and
    the text is retired ("Variadic functions and acyclic dynamic allocas (M26)" below).
  - Native functions that take or return a struct by value, an `__int128`, a vector or a
    `_Float16` (phase 3): `native function '<name>' (<module>) takes or returns a value that a
    P/Invoke cannot pass natively yet (phase 3)`.
  - `atexit` (M29, which intercepts it): glibc defines it only in machine code
    (`libc_nonshared.a`) and the UCRT does not export it, so it binds nowhere.
  - Native functions that take a C function pointer (M28's native-callable thunks, P3-B):
    native code that calls a function pointer of the program would enter managed code without
    a reverse-P/Invoke transition. Every live call of, or reference to, a function of the
    callback list (plan 5.10.14, extended by 5.15.11 in M24) that native lookup binds is
    therefore a link error after LTO, `native function 'qsort' (libc.so.6) takes a C function
    pointer; passing C functions to native code is not supported for MSIL yet` (M15-M23:
    `...; passing functions to native code needs phase 3 thunks`), also when the call passes
    no function (`signal(SIGPIPE, SIG_IGN)`). The list has 53 names (M24 added `FlsAlloc`,
    `__cxa_at_quick_exit`, `__cxa_atexit`, `__cxa_thread_atexit_impl`, `_crt_at_quick_exit`,
    `_crt_atexit` and `_register_onexit_function`, the registration functions behind
    `atexit`, `at_quick_exit`, thread-exit destructors and fiber-local storage): `CreateThread`, `FlsAlloc`, `__cxa_at_quick_exit`,
    `__cxa_atexit`, `__cxa_thread_atexit_impl`, `__sysv_signal`, `_beginthread`,
    `_beginthreadex`, `_crt_at_quick_exit`, `_crt_atexit`, `_lfind`, `_lfind_s`, `_lsearch`,
    `_lsearch_s`, `_onexit`, `_register_onexit_function`, `at_quick_exit`, `atexit`,
    `bsd_signal`, `bsearch`, `bsearch_s`, `call_once`, `ftw`, `ftw64`, `lfind`, `lsearch`,
    `nftw`, `nftw64`, `on_exit`, `pthread_atfork`, `pthread_create`, `pthread_key_create`,
    `pthread_once`, `qsort`, `qsort_r`, `qsort_s`, `scandir`, `scandir64`, `scandirat`,
    `scandirat64`, `sigaction`, `signal`, `sigset`, `ssignal`, `sysv_signal`, `tdelete`,
    `tdestroy`, `tfind`, `thrd_create`, `tsearch`, `tss_create`, `twalk`, `twalk_r` (a name
    counts by its entry too, so `lfind` through the alias of `oldnames.lib` is `_lfind`). It also names glibc's other spellings of these
    functions, which its headers select through an asm label (`__REDIRECT`), so that standard C
    code references them instead: `signal` is `__sysv_signal` without `__USE_MISC`
    (`-std=c99`, `-std=c11` or `-std=c17`, `-ansi`, or `_POSIX_C_SOURCE` alone), and `ftw`,
    `nftw`, `scandir` and `scandirat` are `ftw64`, `nftw64`, `scandir64` and `scandirat64` with
    `_FILE_OFFSET_BITS=64`; `bsd_signal`, `scandirat`, `sigset`, `ssignal` and `sysv_signal`
    take a handler or a callback as well. The error names the symbol the program references
    (`native function '__sysv_signal' (libc.so.6) takes a C function pointer; ...`). A
    declaration with an explicit `import_module` is exempt, unchecked, and is the workaround
    for a call that passes no function of the program.
  - **Known gap until M28:** a function address passed to any other native function, such
    as a native library's own callback API or a Win32 callback (a window procedure,
    `EnumWindows`, `SetConsoleCtrlHandler`), is not diagnosed: the program links, and fails at
    run time when native code calls the function. The user confirmed on 2026-10-29 that the gap
    stays until M28's thunks retire it (no interim check).

### The link-semantics matrix (M14, M15, M20, M22 and M23)

`msil/test/M2/08-semantics/` holds the rows of plan 5.9.16, built from the recon's probe
programs. Each case either prints the transcript of the same program built natively (by clang
and lld for the native triple) or stops with a named diagnostic, at `-O0` and `-O2`, through
LTO (the `lto` pipeline, M14) and, since M20, through CIL objects (the `obj` pipeline, which
`%{msil_prog}` also uses under the default pipeline); none ends in an exception at JIT or load
time, and both pipelines compare with the same `.expected` file, so they agree with each other.
Since M23 the gate runs them on .NET 8, .NET 10 (through `msil_also_run`) and .NET Framework
4.8 (the `net8` leg through objects, `lto` through bitcode) and in WSL on .NET 10 and the
private .NET 8 for the Linux triple (`wsl-net10` through objects, `lto-wsl` through bitcode, which also
runs the matrix rows of `00-link/`; before M23 `obj` and `obj-wsl`, before M20 `wsl-quick`), and `matrix.txt` lists every case
(section 1, "The link-semantics matrix"); the native transcripts are the same on both operating systems except in two cases
whose program differs by triple, each with a `.linux.expected` file of its own: `section-bracket`
(only the Windows program also walks an MSVC `$` group) and `narrow-arg-mismatch` (only the
Linux program makes the `signed char` calls). `initarray-args` runs its program on the Linux
triples only, against `initarray-args.linux.expected`; its `.expected` file is the native
Windows build with both constructors compiled out, which no MSIL leg compares against. M14 wrote
20 of the 47 tests, M15 `pragma-comment-lib` and `native-callback`, M19 `knr-two-arities`, M20
fifteen, M22 the three library rows `p2c-*` (the libraries are built by `%{msil_shlibs}`,
natively as DLLs on Windows and as `-Bsymbolic` shared objects for the E7 oracle) and
`initarray-args`, and M23 the four P3 cases `fini-array`, `crt-xt`, `atexit-order` and
`variadic-def-xtu` and `matrix-coverage`, which checks `matrix.txt` against the tests.

| Case | What it links | Native | MSIL |
|---|---|---|---|
| `zoo` | two objects: a weak definition and the strong one that overrides it, a weak undefined function, COMDAT string literals (windows-msvc), common symbols, a function alias in a table, constructor priorities across objects, pointers to the other object in data, `static` names in both | 63 | 63 |
| `zoo-archive` | `zoo/a.c` with an archive of `b.c`, `c.c` and `d.c`: a weak undefined reference extracts no member | 63 | 63 |
| `zoo-defined` | `a.c`, `b.c`, `c.c` and the archive: the weak undefined function is defined | 223 | 223 |
| `p1-weak-alias` (5 tests) | a weak alias of a `static` function (musl's idiom) and a data alias, against a strong definition in either order, without one, and from a file without `main` | 144; 114 without the strong definition | the same |
| `p2-knr` | calls through declarations without a prototype across objects: an extra argument, a K&R `float` parameter | 23 | 23 (through objects with an adapter and the warning `function signature mismatch: f`) |
| `knr-two-arities` (M19) | a declaration without a prototype, `int f();`, called as `f(1, 2)` and, on a path that never runs, as `f(1)`, against the definition `int f(int a, int b)` in the other file | 3 | 3 (through objects the caller's object has both call signatures, and `f(1)` gets the missing-argument adapter and its warning) |
| `sig-mismatch` | a prototype `f(int, int)` against the definition `f(int)` | 41 | 41 (with an adapter and its warning) |
| `p3-start-stop` (M20) | `__start_myreg` and `__stop_myreg` over `used` records in the section `myreg` of two objects | Linux 15; Windows: link error | the same: on the Windows triples `undefined symbol: __start_myreg` and `__stop_myreg` (`p3-start-stop-windows`) |
| `p4-selectany` | `__declspec(selectany)` data in two objects (Windows triples) | 15 | 15 |
| `p5-tls` | a `_Thread_local` variable used across objects | 12 | `thread-local variable @tcount is not supported for MSIL yet` (phase 3; on the object path from `clang -c`) |
| `p6-ctors` | constructors with priorities in two objects | `BCDM` | `BCDM` |
| `p6-dtors` | destructors with priorities | no transcript (Windows faults at exit; the Linux oracle runs no `.fini_array`) | `global destructor @d150 is not supported for MSIL yet`, and the same for `@d120` (phase 3; on the object path from `clang -c`) |
| `p8-section-ctor` (M20) | a constructor registered by a pointer in `.init_array` (Linux) or `.CRT$XCU` (Windows, `#pragma section`) | 42 | 42, also through `clang -S` and ilasm |
| `ctor-slot-order` (M20) | a table entry and an `__attribute__((constructor))` function of equal key in one file, `main` in another | the entry's function, then the constructor | the same through objects and LTO |
| `p9-weak-common` (both orders) | a weak definition and a common symbol of one name: the common one wins | 1 | 1 |
| `common-largest` (M20) | tentative definitions of one name with different sizes in two files | the largest wins, with its alignment | the same |
| `unaligned-reloc` (M20) | pointers at unaligned offsets in packed initialized data, to the other file's variables (with addends), string literals and functions | the values through each pointer | the same |
| `int-ptr-adapter`, `missing-arg-adapter` (M20) | K&R calls that pass `0` for a pointer parameter, or one argument fewer than a definition that never reads it | 49; 35 | the same, each with an adapter and its warning |
| `float-int-mismatch` (M20) | a prototype `int half_of(float)` against the definition `int half_of(int)` | links, with undefined behaviour | `function signature mismatch: half_of` with the reason line (plan 5.9.8's error, on both pipelines at every level; below) |
| `weak-def-sig-mismatch` (M20) | a weak `int f(int)` called in its own file, and a strong `long long f(long long)` in the other, which wins | 22 | 22, through an adapter that converts the argument (`conv.i`) and the result (`conv.i4`), with its warning; with `double f(double)` instead, plan 5.9.8's error |
| `narrow-result-mismatch` (M20) | prototypes `int f(void)` and `int g(void)` against the definitions `unsigned char f(void)`, which returns 200, and `unsigned short g(void)`, which returns 50000, in the other file (a call that clears `eax` runs first, so the native caller reads no stale upper bits) | 200 and 50000 | the same, with no warning on either pipeline (`int32` on both sides in CIL; the `int` prototypes skip the narrowing that a caller of the narrow type does since upstream merge U2, and both pipelines leave the low 8 and 16 bits' values in the `int32`) |
| `narrow-arg-mismatch` (M20) | prototypes `int ui(unsigned char)` and `long long ul(unsigned char)` and, on the Linux triples, `int si(signed char)` and `long long sl(signed char)`, called with 200 and -56, against definitions with `int` and `long long` parameters in the other file that return what they received | 200 and 200; on the Linux triples also -56 and -56 (`sl`'s result read through its low 32 bits, all that SysV defines; the Windows triples make no `signed char` call, since Win64 leaves a `char` argument's upper bits undefined) | the same on both pipelines: `ui` and `si` bind directly with no warning, `ul` and `sl` through plan 5.9.8's adapter (`conv.i`) with its warning; since M21 the test builds the program through objects and through LTO in every leg, on the leg's triple at `-O0` and `-O2`, checks each pipeline's warnings and requires the two runs to agree (MSILFixFunctionBitcasts widens a narrow argument by the call's extension attribute, as the object path's adapter does) |
| `type-mismatch` | a function and a variable of one name | links, with undefined behaviour | `symbol type mismatch: value` |
| `duplicate-strong` | two strong definitions | link error | `duplicate symbol: shared` |
| `undefined` | a function that nothing defines | link error | `undefined symbol: missing_fn` |
| `weak-undef-guarded` | functions and a variable declared weak and defined nowhere, used only when their address is not null | every address null, 4 | the same |
| `gc-used-retain` (M20) | `--gc-sections` against `used` and `retain` data that nothing references, and records found only through `__start_`/`__stop_` | the records and their sums | the same |
| `section-bracket` (M20) | the default `--gc-sections` link against entries that nothing references and that are neither `used` nor `retain`, reached only by pointer arithmetic from markers: markers around the entries of one named section in one file, and on the Windows triples an MSVC `$a`/`$m`/`$z` group over two files (`#pragma section`, `__declspec(allocate)`) | 82; on the Windows triples also 153 for the group | the same through objects (`obj` pipeline only: under `-flto` LTO drops the unreferenced entries before `msil-ld` sees them, as native LTO does, so the test is not run on the `lto` pipeline) |
| `pragma-comment-lib` (M15) | `#pragma comment(lib, "native")` in one of two files names a native library that the test builds (`native.dll` with its import library, or `libnative.so`); the link gets only its directory | a string from the library's data, 42, 20; exit status 12 | the same |
| `import-attrs` (M20) | against a test-built native library: `import_name` alone on a function whose C name differs from its entry and on a variable, and `import_module` with `import_name` on a variable | 17 | the same |
| `native-callback` (M15) | the C library's `qsort` with a comparator of the program | the sorted array | `native function 'qsort' (<module>) takes a C function pointer; passing C functions to native code is not supported for MSIL yet` (until M28; in M15-M23 `...; passing functions to native code needs phase 3 thunks`), with the module `qsort` binds to: `api-ms-win-crt-utility-l1-1-0.dll` or `libc.so.6` |
| `p2c-bsymbolic` (M22) | a function `which` that both the program and its library define (Q21) | each calls its own (2 and 1), and the two addresses differ (Windows DLLs and the `-Bsymbolic` Linux library alike) | the same, with the warning `symbol 'which' is defined in <file> and exported by bsym.dll; the output uses its own definition` (`<file>` is the program's object under `obj`, `prog.exe.lto.o` under `lto`) |
| `p2c-cycle` (M22) | two libraries that call each other, point into each other's data and have a constructor each, linked through an interface library | both constructors ran before `main` and found the other library's static data complete (22 and 11); pointers and calls across the cycle work | the same |
| `p2c-weak-def` (M22) | a library's weak function and weak variable, both also defined strongly by the program, and a weak function that only the library defines | the program uses its definitions (2, 20), the library its weak ones (1, 10), and `plain(1)` binds to the library's (101) | the same, with the warning above for `hook` and `wvalue`; the symbol table flags the library's weak definitions |
| `initarray-args` (M22) | a function that takes `(int argc, char **argv, char **envp)` in an `.init_array.00099` slot, as Rust std's `ARGV_INIT_ARRAY` is, and a constructor that takes `argc` | on Linux both get argc 1, the slot's function `main`'s `argv` with a null `argv[argc]` and an `envp` that holds the run's `DOTNET_NOLOGO=1` | the same on the Linux triples, through objects and LTO; on the Windows triples, whose C runtime calls constructors without arguments, `global constructor 'count_args' takes arguments, which MSIL does not pass` |
| `fini-array` (M23, P3) | a function's address in a `used` slot of `.fini_array` (Linux triples), a destructor registered without `__attribute__((destructor))` | `main`'s line, then the entry's at exit (glibc; the E7 oracle's `_start` runs no `.fini_array`, so no `.expected` file records it) | `global destructors are not supported yet: p_fini in <file>` (the object, or the LTO object), until phase 3 |
| `crt-xt` (M23, P3) | a function's address in a `.CRT$XTU` slot (Windows triples, `#pragma section` and `__declspec(allocate)`), a terminator | `main`'s line, then the terminator's at exit (MSVC CRT) | `global destructors are not supported yet: p_term in <file>`, until phase 3 |
| `atexit-order` (M23, P3) | handlers registered with `atexit` in `main` | the handlers in the reverse order of registration | `undefined symbol: atexit` with `>>> referenced by <file>:(main)`, on both triples: glibc defines `atexit` only in `libc_nonshared.a` and the UCRT does not export it (phase 3 intercepts it) |
| `variadic-def-xtu` (M23, P3) | a variadic function defined in one object and called from another | 42 | through objects `clang -c` stops at the definition with `variadic function definitions are not supported for MSIL yet` (the caller alone gets `calls to variadic functions are not supported for MSIL yet`); through LTO `msil-ld` reports the definition; until M26, which prints 42 through objects and LTO on both triples (`transcript: 42`, milestone M26) |

On the object path the diagnostics are `msil-ld`'s, whose `>>> referenced by
<file>:(<function>)` and `>>> defined in <file>` lines name the objects; the adapter warnings
and the signature error name the object of each side (`>>> defined as int32(int32) in p2b.o`,
`>>> called as int32(int32, int32) in p2a.o`). Under LTO, MSILFixFunctionBitcasts gives the
same warnings and errors without the file names, at every LTO level: `msil-ld`'s LTO applies
the call table before LTO optimization (at the post-link early extension points of the full and
ThinLTO pipelines, which only LTO invokes) as well as in code generation. So InstCombine never
rewrites a mismatched call across files before the table sees it (dropping extra arguments,
zero-filling missing ones, passing a `float` as the bits of an `int`), and code generation,
which then finds the calls adapted, reports nothing twice; `clang -S`, llc and the compile step
of `-flto` keep their behaviour, so a call inside one file that the compile step folds at `-O1`
and above links silently ("CIL object links and the image" below; `02-lto/intra-tu-mismatch`).
The adapter warnings of `p2-knr`, `sig-mismatch`, `knr-two-arities`, `missing-arg-adapter` and
`narrow-arg-mismatch` and the error of `float-int-mismatch` therefore come at LTO `-O2` as at
`-O0`, and the tests pin LTO's diagnostics, like the object path's, at `-O0` and `-O2`.

The plain multi-file cases of plan 5.9.16 are tests of `msil/test/M2/00-link/`
(`static-same-name`, `inline-comdat`, `byval-sret-xtu`, `knr-def-xtu`, `main-not-first`,
`data-only-tu`, with `two-tu`, `weak-strong`, `common`, `ctor-priority` and, since M20,
`reloc-loop` and `spill-limits`), and they print the native transcript, as do the archive tests
of `01-archive/`, the LTO tests of `02-lto/` and the native-library programs of `03-native/`.
Since M23 every row of plan 5.9.16 has a test: the rows of phase 3 (thread-local data,
destructors and destructor tables, `atexit`, functions passed to native code, a variadic
definition called from another object) pin the diagnostic that Phase 2 gives until phase 3
brings their transcripts; the library rows came with M22, and the programs of `04-shared/`
cover libraries further ("Libraries and assembly-to-assembly linking" below). Of `p7-flags`, M19
pins what the objects say (`llvm/test/CodeGen/MSIL/object-p7-flags.ll`: the call flags of
declarations without a prototype, with `sret` and with `byval` parameters, `dllimport`,
undefined data and the linker options), which `msil-ld` reads since M20.

### Triples (D6)

| Triple | clang | llc | Executed by the gate |
|---|---|---|---|
| `x86_64-pc-windows-msvc-msil` | yes | yes | Windows: .NET 8 (tiered and optimizing JIT), .NET 10, .NET Framework 4.8; programs that `msil-ld` links (M14) on .NET 8 and Framework 4.8, with their P/Invokes bound from the Windows SDK's and Visual C++'s import libraries (M15), and since M20 through CIL objects and `msil-ld`'s own image (the zoo also on .NET 10); since M22 library assemblies with the programs and libraries that link them, also on .NET 10 bound to the .NET 8 pack, against native DLLs; since M23 every test through CIL objects by default, also on .NET 10 and with `DOTNET_TieredCompilation=0` through `msil_also_run`, the nine exit programs and c-testsuite |
| `x86_64-unknown-linux-gnu-msil` | yes | yes | WSL Ubuntu: a private .NET 10 (tiered and optimizing JIT) against a native Linux build (the E7 oracle), also assembled by the Linux ilasm; programs that `msil-ld` links (M14), linked on Windows with the E7 sysroot's `libc.so.6` and `libm.so.6` as `--sysroot` (M15), and since M20 through CIL objects and `msil-ld`'s own image (`obj-wsl`; the zoo also on the private .NET 8); since M22 library assemblies against native `-Bsymbolic` shared objects, and constructors that take glibc's `argc`, `argv` and `envp`; since M23 every test of `msil/test/M1`, `M2` and the harness through CIL objects, also on the private .NET 8 and with `DOTNET_TieredCompilation=0` through `msil_also_run`, and the nine exit programs |
| `aarch64-*-msil` CIL objects and images | `-c` writes them (M19) | `-filetype=obj` | FileCheck only: `msil-ld` writes an image with the triple's machine (0xAA64; `lld/test/MSIL/obj-basic.test`), which the gate does not run |
| `x86_64-unknown-linux-musl-msil`, `x86_64-w64-windows-gnu-msil` | yes | yes | FileCheck and ilasm only |
| `aarch64-unknown-linux-gnu-msil`, `aarch64-unknown-linux-musl-msil`, `aarch64-pc-windows-msvc-msil`, `aarch64-w64-windows-gnu-msil` | yes (native AArch64 DataLayout and ABI) | yes | FileCheck and ilasm (`-pe64 -arm64`) only |
| `aarch64-apple-darwin*-msil` | `unknown target triple` (phase 4) | accepted, untested | no |
| `i686-*-msil`, `x86_64-*-gnux32-msil` | `unknown target triple` (i686: phase 5) | `unsupported target triple ... (Phase 1 supports x86_64 and aarch64 with 64-bit pointers)` | no |
| `x86_64-pc-win32-msil` (normalizes to `x86_64-pc-windows-msil`) | `unknown target triple`: Windows MSIL triples name `msvc` or `gnu` | accepted as windows-msvc | no |

clang uses the native target's ABI, data layout and predefines and adds `__MSIL__`; `long double`
is `double` on every MSIL triple, which differs from native on Linux and x86_64 MinGW (section 3).
Since M25 (plan section 10 item 9, the user's decision R12) the Linux MSIL triples define
`__ELF__`, as their native object format is ELF (compiler-rt's `int_lib.h` needs it), and the
Windows ones do not; every MSIL triple caps the lock-free atomic width at 64 bits and leaves
`__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16` undefined, with `_Atomic` layouts unchanged (section 2,
"The helper archive (M25)"). Until M25 no MSIL triple defined `__ELF__` (section 6, item 5).

Narrow results (upstream merge U2): since upstream `05c3ff5c8c06` (merged with `1838cefa99c0`)
clang marks no `char`, `short` or `_BitInt` result `zeroext` or `signext` on the Linux MSIL
triples either, as on the Windows ones, so on every host MSIL triple the upper bits of the
`int32` that carries such a result are unspecified and the caller of an exported function
narrows the result itself; a `bool` result stays zero-extended. The portable triples
`msil64-unknown-dotnet` and `msil32-unknown-dotnet` differ: their ABI (P-1a), built on clang's
`DefaultABIInfo`, marks `char` and `short` results and parameters, and `_BitInt` ones narrower
than `int`, `signext` or `zeroext` (section 2, "Managed calls from C and C++ (MC-1)"). Both
sides of a call normally come from the same clang. CIL objects and libraries built for a Linux
triple before the merge marked such results and are not narrow-result compatible with ones
built after it, which matters only once there are toolchain releases (plan section 12, row
'Narrow results after upstream merge U2').
`msil/test/M2/08-semantics/narrow-result-mismatch.test` pins the IR on both triples, and
`msil/test/M3/03-helpers/bitint-abi.test` (M24) runs `_BitInt(N)` arguments and results (N = 7,
17, 33, 65 and 127) on both triples against the native oracle.

On the aarch64 triples clang classifies aggregates as AAPCS64 does natively. Since upstream
`de7794fcf781` (merged with `64f50ffd4f1c`), a non-HFA aggregate argument smaller than 8 bytes is
passed as an integer of its exact size (`i8` ... `i56`, formerly `i64`), so 1-4-byte structs are
`int32` IL parameters and 5-7-byte ones stay `native int`; results did not change. Both sides of
every call come from the same clang, no Phase-1 import takes an aggregate, and a native function
that takes or returns one is a link error (M15, section 2), so nothing can disagree.
`clang/test/CodeGen/MSIL/aarch64-aggregate-abi.c` and
`llvm/test/CodeGen/MSIL/struct-args-aapcs64.ll` pin these shapes on all four aarch64 triples and
assemble them with `ilasm -arm64`; execution stays x86_64-only (D6).

### C and LLVM IR

- Integers of every width: 32-bit values are `int32`; pointers and 64-bit integers are
  `native int` (D2): no register, local, parameter or result of the program's methods is `int64`,
  and an `int64` is on the stack only inside a few short instruction sequences
  ([Design.md](Design.md) 2.3), for example `ldc.i8` then `conv.i` for a constant outside the
  `int32` range, and `conv.i8` before an `int64` parameter and `conv.i` after an `int64` result of
  a .NET member (`conv.u8` and `conv.u` for a managed call's `uint64`; `memmove`'s
  `Buffer::MemoryCopy`, a managed call). `__int128` arithmetic, shifts and compares are
  expanded inline, and since M12 so are `__int128` division and remainder by any divisor, the
  conversions between `__int128` and `float` or `double`, saturating ones included, and the
  signed and unsigned conversions from `__bf16` to `__int128` (LLVM's ExpandIRInsts, as NVPTX
  and AMDGPU use it; plan section 12, M12 rows on Q36), so no compiler-rt helper is called.
  Since M24 the strict (constrained) conversions between `__int128` and floating point compile
  too, as their plain forms ("Phase 3 foundations (M24)" below). The expansion is large: a division or remainder by a variable
  is about 600-1,050 IL instructions per site (626-761 at `-O2` and 783-955 at `-O0` for a bare
  one; up to 1,053 in backlog recon 2.2's test functions), one by a constant that is not a
  power of two about 460-650 (exact division too, which no longer multiplies by the inverse),
  one by a power of two a few dozen, and a conversion to floating point 350-570. Phase 3 may
  replace it by one helper per assembly or by `Int128`/`UInt128` behind a switch (P3-B).
- `float` and `double`: arithmetic, remainder (`frem` is CIL `rem`), all comparisons NaN-exact,
  every integer conversion correctly rounded on every runtime (D17, and a round-to-odd step for
  int64 to float32), saturating conversions, `llvm.minimum`/`maximum`/`minimumnum`/`maximumnum`
  as compares and selects (`fmin` and `fmax` are math-library calls), and constrained (strict)
  operations as their plain forms (since M24 also the conversions to and from integers wider
  than 64 bits). `fabs`, `copysign` and the `isnan` family use inline integer expansions.
- `__bf16` (LLVM's `bfloat`, M24): a scalar parameter or result is its 16-bit pattern in an
  `int32`, as a `_Float16` is, so passing, returning, loading, storing and freezing one needs no
  conversion and no helper at any level, and the extension to `float` (and `double`) is inline;
  the rounding conversions from `float` and `double` call the compiler-rt helpers `__truncsfbf2`
  and `__truncdfbf2`, which since M25 come from the helper archive `clang_rt.builtins` ("The
  helper archive (M25)" below). Since M25, after `__truncsfbf2` the code sets bf16's quiet bit
  (0x0040) when the operand is a NaN, so every result equals native x86-64 and AArch64 code,
  which round inline and quiet every NaN; the helper alone keeps a signaling NaN whose low 16
  bits are zero (`7fa00000` gives `7fa0`, natively `7fe0`). `__truncdfbf2`'s result is used as
  it is. A `<N x bfloat>` vector crosses calls as N `int32` lanes holding the bit patterns, as a
  vector of `_Float16` does, with no helper (`<1 x bfloat>` included).
- Control flow: branches, loops, `switch` (CIL `switch` for jump tables up to 4096 entries,
  compare chains otherwise; D35), computed `goto`, irreducible control flow, traps
  (`ldnull; throw`).
- Calls: direct calls, calls through function pointers (managed `calli`), K&R definitions and
  calls without a prototype (MSILAddMissingPrototypes), calls through a mismatched function type
  (MSILFixFunctionBitcasts wrappers), structs passed by value (copied by the caller) and returned
  through `sret`, on the SysV and Win64 ABIs (and the AArch64 ABIs on the aarch64 triples, FileCheck
  and ilasm only). The caller's copies share frame slots (M12): the K-th by-value struct argument
  of every call in a function is copied, before each call, into the function's K-th byval slot,
  which is as large and as aligned as the largest such argument, so ten calls of a 64-byte struct
  need 64 bytes of frame, not 640, and two by-value arguments of one call never share a slot.
  Only the SysV x86_64 triples pass structs `byval` (in memory); the Win64 and AArch64 ABIs pass
  large structs by reference to a copy that clang makes.
- Memory: loads and stores of every scalar width, `volatile` and unaligned accesses (`volatile.`
  and `unaligned.` prefixes), `memcpy`/`memset`/`memmove` (`cpblk`, `initblk`, and
  `System.Buffer::MemoryCopy` when the copy may overlap or the length is variable; D15). Since
  FX-2 a `memset` whose length is known only at run time fills every byte at any length: a
  length that may reach 2^32 is tested, and above 2^32 - 1 a loop of 2 GiB `initblk`s comes
  before the last `initblk`, so clearing 5 GiB clears 5 GiB (until FX-2 `initblk` took such a
  length through `conv.i4` and wrote n mod 2^32 bytes, with no diagnostic; "The fix steps and
  the temporary warning after R-a (FX-1 to FX-4)" below). Static frames: one `localloc` per
  function for address-taken locals, local arrays and over-aligned objects (D13).
- Global variables: initialized and zero-initialized data, string literals, pointers to globals and
  functions in initializers (relocations), constructors (`__attribute__((constructor))`) in
  priority order, linkonce/weak/comdat definitions as ordinary ones (D12, D26). Everything lives
  in one unmanaged data segment that `<Module>::.cctor` allocates and fills. Since M20 the
  segment is laid out by `cli::layoutImage` from one segment per global, as a one-object link
  lays it out: variables in a named section (`__attribute__((section(...)))`,
  `__declspec(allocate(...))`) are grouped, `__start_`/`__stop_` symbols work on the Linux
  triples, and constructors registered in `.init_array` or `.CRT$XC*` run (section 2, "CIL
  object links and the image"). A module with more than 32 data relocations applies them in a
  loop over a relocation table instead of one store sequence each.
- Unused inline functions: a `linkonce` or `linkonce_odr` function definition that nothing uses
  outside its own body is dropped before it is compiled or diagnosed, and so are the local
  (`static`) functions and other such definitions that only dropped bodies used (M12). A header's
  inline functions that the program does not call therefore cost nothing: the UCRT `stdio.h`
  defines `sprintf` and its helpers inline, and at `-O0` clang emits them, with calls of
  functions that are not imports. Global variables are never dropped, and neither is a local
  function that nothing referenced in the first place.
- Function addresses: each function whose address is used gets one `'<msil>fn_<name>'` field that
  the module initializer sets with `ldftn`, so a function has a single address on every runtime
  (section 12, M9 row).
- Aliases (M12): `__attribute__((alias("f")))`, `static`, `weak` and array aliases, and the
  aliases that rustc makes of identical functions. Every use of an alias of a defined function,
  or of a global variable at any constant offset, becomes its aliasee, through chains of aliases
  and in code, initializers and the constructor list alike, so `&alias == &aliasee`.
  A function alias with external, `weak` or `weak_odr` linkage also gets a `public` forwarding
  method under its own name, which calls the aliasee (a plain `call`, never `jmp`, which the
  verifiers reject), so the name stays a method and `main` may be an alias. Other aliases (an
  offset into a function, a function-typed alias of a variable, an alias of an ifunc, a
  `thread_local` alias of a variable that is not thread-local, such as
  `extern __thread int a __attribute__((alias("g")))` on a plain `int g`) and ifuncs stay errors
  (section 3).
- Undefined weak symbols (M12): a `__attribute__((weak))` declaration that nothing defines is
  null, as a native static link makes it: `if (f)`, `&weak_var == 0` and initializers that take
  its address see null. A direct call of such a function runs a trap stub
  `'<msil>undef_<name>'` (`ldnull`, `throw`: an unhandled `System.NullReferenceException`,
  where a native call of address 0 crashes), and so does a constructor entry that names it. A
  weak declaration of a Phase-1 import (`puts`, a math function, an `"msil-import-module"`
  declaration) stays a P/Invoke, and so does, in `msil-ld`'s text, a weak declaration that a
  native library binds (M15); a weak thread-local declaration
  (`extern __thread int v __attribute__((weak))`) keeps the `thread_local` error (section 3).
- Aliases, undefined weak symbols, the dropped inline functions and the layout of named
  sections are rules for a whole program, which every `-S` and llc output is, and so is the
  `--lto-emit-asm` text of `msil-ld` (M14), which applies them after resolving the symbols of
  all inputs. CIL objects (M19) keep aliases and weak symbols as object symbols for `msil-ld`
  to resolve ("CIL objects" below; plan 5.8.10). In M12-M19 a section on a variable was an
  error of whole-program output (section 3).
- Fences: `atomic_thread_fence` calls `Interlocked.MemoryBarrier`; `atomic_signal_fence` and the
  empty barrier `asm volatile("" ::: "memory")` are compiler-only barriers (D36), and since M24
  each is a call of `__msil_compiler_barrier`, an empty `noinlining` method that whole-program
  text defines and `msil-ld` adds to a link that calls it, so neither the backend nor the JIT
  moves a load or a store across it ("Phase 3 foundations (M24)" below). Until M24 the barrier
  was only a comment in the IL, which the JIT did not see: it hoisted the plain load of a spin
  loop out of the loop on .NET Framework 4.8, .NET 8 without tiering and .NET 10.
- Empty `asm` statements with operands (M12): the `DoNotOptimize` idioms of benchmark harnesses
  and Rust's `black_box`, such as `asm volatile("" : : "r"(v) : "memory")`, with inputs of any
  kind (`"r"`, `"m"`, `"r,m"`, `"g"`, `"i"`), read-write operands (`"+r"`, `"+m"`, `"+rm"`;
  `"+r"` on a `_Bool` and on a local register variable such as `register int x asm("eax")`
  included), outputs tied to an input (`"=r"(x) : "0"(y)`, also with alternatives, as `"=r,r"`
  with `"0,0"`) and memory outputs (`"=m"`). clang emits them exactly as for the native triple,
  and the backend turns each into the compiler barrier above plus a use of every input that
  keeps its computation alive (`llvm.fake.use`, for integer inputs of up to 64 bits, pointers,
  `float` and `double`). An `asm` with instructions, an output not tied to an input (`"=r"`,
  `"=rm"`), a condition-flag output (`"=@ccz"` on x86, `"=@cceq"` on AArch64; read-write
  `"+@ccz"` and tied ones too, because native code sets it from the flags after the statement),
  an output in memory tied to an input of another floating-point type (`"=rm"` on a `float`
  with a `double` `"0"`, which native x86 cannot compile either), `asm goto` and Microsoft
  `__asm` stay errors (section 3). Since M22 the backend also counts as empty a template that
  holds nothing but whitespace and complete `/* ... */` comments, operand references inside
  them included: Rust's optimization barriers write `asm!("/*{0}*/", inout(reg) x)`, IR
  `asm sideeffect "/*${0:k}*/", "=&r,0,..."` (serde_json's float formatter), which llc and
  `msil-ld`'s LTO now compile to the same IL as an empty template (the value passes through);
  any other text, an unterminated comment or an untied output keeps the error. clang's own
  check of C `asm` statements is unchanged: in C source only an empty template is accepted.
  Each accepted output holds what native x86 code leaves in it:
  - A register output tied to an input is that input: zero-extended for a `_Bool` `"+r"`, and
    converted between pointer and integer for a pointer tied to an integer of its width, as the
    native register holds it. A tie written with alternatives (`"=r,r"` with `"0,0"`) is read
    from the first alternative that has one.
  - An output that allows a register and memory, tied to an input (`"=rm"`, `"=g"` or `"=X"`
    with `"0"`, read-write `"+rm"`; also `"=r"` on a non-scalar such as `_Complex int`), which
    clang passes in memory, receives its input after the statement, as native code does when it
    takes the register. A narrower output gets the input's low bytes (a `char` output tied to an
    `int` input gets its low byte).
  - With alternatives that include memory (`"=r,m"` or `"=m,r"` with `"0,0"`, `"+r,m"`), native
    x86 takes the memory alternative, so the memory keeps its contents and the output its old
    value, as for a memory output tied to an input (`"=m"` with `"0"`). On the AArch64 triples
    `"Q"` is a memory alternative too: `"=r,Q"` with `"0,0"` keeps the memory's contents, as
    native AArch64 code does.
- Fixed-length generic vector types are scalarized by the legalizer (scalable vectors cannot be
  and are an error, section 3). `-g` is accepted, but no debug information is written.

### The standalone import table (D14)

`clang -S` and llc compile one module without a linker, so a function that is not defined in the
module can only be a P/Invoke from this table, the Phase-1 import table; any other undefined
function is a compile error. Every declaration is `public` and `pinvokeimpl("<library>" nomangle
cdecl) ... preservesig` (`nomangle` since M18) with a blittable scalar signature. The table is
used by `-S` and llc only, and it is frozen until the end of Phase 2 (D14 as amended): no entry
is added or removed. M15's gate requires the IL and diagnostics of every C and IR test input
that the previous commit tracks, on four triples, to equal those of that commit's build byte for
byte (`il-snapshot.py`, GettingStarted.md section 7); M18's gate requires the same up to the
shortest forms and `nomangle` (`--normalize forms`), and M19 and M20 repeat the check. The text
that `msil-ld` links never consults it: since M15 every function that no file defines binds to
the native libraries of the link ("Native libraries and P/Invokes" above), and the module flag
`msil-linked` tells the backend so. In M14 the table also decided what a linked program could
call, and a module that has M14's flag `msil-lto` without `msil-linked` still gets that
behaviour.

| Triple (x86_64 and aarch64) | `puts`, `putchar` | C math library |
|---|---|---|
| `*-linux-gnu-msil` | `libc` | `libm.so.6` (glibc keeps libm separate; CoreCLR maps only `libc`) |
| `*-linux-musl-msil` | `libc` | `libc` |
| `*-windows-msvc-msil` | `ucrtbase` | `ucrtbase`: every function below except `frexpf`, `ldexpf` and `hypotf`, which the UCRT implements inline in its headers (`frexpf` and `ldexpf` from `llvm.frexp`/`llvm.ldexp` are computed in double) |
| `*-windows-gnu-msil` | `msvcrt` | `msvcrt`: only `sqrt`, `floor`, `ceil`, `fmod`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `sinh`, `cosh`, `tanh`, `exp`, `log`, `log10`, `pow`, `ldexp`, `frexp`, `modf` and their `f` variants except `ldexpf` and `frexpf` (what `msvcrt.dll` exports) |

The math functions are `sqrt`, `cbrt`, `floor`, `ceil`, `trunc`, `round`, `rint`, `nearbyint`,
`fmod`, `remainder`, `fma`, `fmin`, `fmax`, `fdim`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`,
`atan2`, `sinh`, `cosh`, `tanh`, `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p`, `pow`,
`ldexp`, `frexp`, `modf`, `hypot` and their `f` variants. In LLVM IR, a function declaration with
the attribute `"msil-import-module"="<library>"` (and optionally `"msil-import-name"="<entry>"`)
is imported from that library.

Since M15 the float32 `llvm.ldexp` and `llvm.frexp` are computed in double when the target's
runtime library has no float32 version of the call (windows-msvc) or the triple is windows-gnu
(`msvcrt.dll` exports no `ldexpf` or `frexpf`), whatever this table says; the IL is the same as
before on every triple, and in `msil-ld`'s text the same rule decides whether `ldexpf` or `ldexp`
must bind.

In C, WebAssembly's import attributes write these IR attributes on the MSIL triples (M13):
`__attribute__((import_module("<library>")))` and `__attribute__((import_name("<entry>")))`, or
`[[clang::import_module("<library>")]]` and `[[clang::import_name("<entry>")]]`, on a function
declaration. `import_module` makes the declaration a P/Invoke of that library, and `import_name`
sets its entry point (default: the C name); `__has_attribute(import_module)` is 1. `import_name`
alone makes no other function an import in `-S` and `llc` output (the function is still
`not a Phase-1 import`), but on a Phase-1 import (`puts`, `putchar`, the math functions above)
it renames the entry point imported from that function's Phase-1 library: `cbrt` declared with
`import_name("my_cbrt")` becomes `pinvokeimpl("libm.so.6" as "my_cbrt" nomangle cdecl)` on
glibc. In a program that `msil-ld` links (M15), `import_module` is kept as given, unchecked, and
`import_name` alone makes `msil-ld` look the entry point up in the native libraries of the link
and take the module from the library that defines it. Bitcode symbol tables carry no import
attributes, so when two bitcode files declare one function with different attributes the
first declaration's attributes win, unchecked. CIL objects carry them (M19), so since M20 two
objects that declare one symbol with different ones stop the link with `import module mismatch
for symbol: <name>` or `import name mismatch for symbol: <name>`, followed by a `>>> defined as
<value> in <file>` line for each, as in wasm-ld. On an `extern` variable declaration they give
the variable the same attributes, which `msil-ld` imports as native data since M20 ("Native
libraries and P/Invokes" above; until then `importing native data symbol '<name>' (<module>)
is not supported yet`); an external variable is still an error in `-S` output. On a definition
they have no effect. For an attribute written on the definition itself clang warns `import module
cannot be applied to a function with a definition` (`import name ...`, `... a variable with a
definition`), and only when it generates IR, not with `-fsyntax-only`; an attribute that the
definition inherits from an earlier declaration is dropped without a diagnostic, as on
WebAssembly.

### The ECMA-335 library and the metadata oracles (M16, M17, M20)

`llvm/lib/CLI` (the LLVM component `CLI`, library `LLVMCLI`, namespace `llvm::cli`; plan 5.7) is
the one library that reads and writes ECMA-335 metadata for the Phase 2 tools: the backend's
binary CIL (M18) and CIL objects (M19), `msil-ld`'s output image (M20) and the tools
`llvm-cil-dump` and `llvm-cil-copy` (M17). M13 added its format headers
(`llvm/include/llvm/BinaryFormat/CLI.h`, `CLITables.def`, `CILOpcodes.def`), handles and the
metadata table schema; M16 added the writer half:

- **Blobs, signatures and custom attributes.** Compressed integers and a blob reader whose first
  error sticks; one signature model for types, methods, fields, properties and locals, which
  encodes, decodes (every error names its offset and cause), compares and hashes by content,
  remaps the TypeRefs it names, and prints the signature text of the canonical listing;
  custom-attribute blobs, with the `uint8[]` framing that carries a CIL object's link-info
  record (M17, M19).
- **IL.** The opcode table built from `CILOpcodes.def` (all 219 opcodes); an IL decoder and a
  token rewriter (`msil-ld`'s renumbering, M20); an IL builder that picks the shortest
  instruction forms, relaxes branches to a fixed point, computes `.maxstack` (with exception
  handlers and dead code) and rejects malformed bodies; and tiny and fat method bodies with
  small or fat exception sections.
- **Metadata.** The `#Strings`, `#Blob`, `#US` and `#GUID` heaps and `MetadataBuilder`, which
  numbers rows in the order later milestones rely on (plan 5.8.3, R6), groups members by their
  type, sorts the sorted tables, pads Field, MethodDef and Param past exactly 0xFFFF rows (a
  count that the runtimes reject), reports the CLR's limits as errors that name the entity
  (65,524 methods and 65,534 fields per type, names of at most 1,023 bytes, no NUL in a name, a
  method without a body), and writes the metadata root with bytes that depend only on the
  calls.

M17 completed it for Phase 2:

- **PE writer.** A PE32+ image (x86_64 and aarch64 machines) in the envelope of the C# compiler's
  images, as an executable, a library or a netmodule (a module without an Assembly row, the
  shape of a CIL object, M19): one `.text` section with the CLI header, the IL, the metadata,
  an optional debug directory and the mapped field data, and no import table, `.reloc` section
  or native entry stub. For CIL objects it adds marker sections and a COFF symbol table (plan
  5.8.6), so that symbol tools such as `llvm-nm` list them (M19). The MVID and the time
  stamp are a content ID, a SHA-256 hash of the whole file, so the same input always gives the
  same bytes.
- **Reader.** A PE image reader and a lazy, zero-copy metadata reader for all 45 tables, the
  heaps, method bodies, field data and the lookups that the linker will need (owners, nested
  types, custom attributes, P/Invoke maps, layouts, properties). Every index, offset and length
  of the input is checked: a malformed file is an error that names the problem, never a crash,
  and a large assembly such as `mscorlib.dll` is decoded only as far as it is used.
- **Link-info and symbol-table codecs.** The record that every CIL object carries in a custom
  attribute (M19; plan 5.8.8: symbols, segments, relocations, COMDAT groups, constructors,
  signatures and linker options, with its version rules and every consistency check), its
  validation against the object's metadata, the COFF symbol view built from it and its text
  form; and the symbol-table attribute of the libraries of M22.
- **Dumper.** Canonical listing v1 with the six normalizations of plan 5.12.6, and listings of
  the headers, of every table row and of the link-info record.

M20 added the link model that `msil-ld` and whole-program output share (section 2, "CIL object
links and the image"):

- **`ImageLayout.h`.** `cli::layoutImage`, the data image of plan 5.9.9 from the segments and
  common symbols of every input (named-section groups, priorities and `$` groups, the
  initialized and zero parts, shared C strings, the address slots of the relocation loop, and
  the errors for thread-local data and an image above 2 GiB), `cli::classifySection`, which
  sorts a section name into data, constructor table, destructor table, unsupported or
  thread-local under ELF or COFF rules, and the key and the stable order of the constructor
  list (`cli::getConstructorKey`, `cli::sortConstructors`).
- **`Trailer.h`.** `cli::buildTrailer`: `<Module>::.cctor` (the image copy, the zero part, the
  relocations as straight-line stores up to a threshold and through the table `'<msil>relocs'`
  and one loop above it, the constructors), the data-import helper and `'<msil>Main'`, built
  through a `cli::TrailerSink` that the AsmPrinter prints as text and `msil-ld` writes as
  metadata rows; below the threshold the methods are Phase 1's, instruction for instruction.
- **`CallAdapter.h`.** `cli::classifyCall`, the table of plan 5.9.8 over the IL value classes
  of a call and its definition, `cli::buildAdapter`, which builds an adapter's body, and
  `cli::printCallShape`, the `int32(int32, native int)` spelling of the diagnostics.

M16 and M17 changed no IL: the backend links the library from M18 on (its opcode table, IL
builder and signatures; "Binary CIL" below), `msil-ld` since M20. `CLITests` checks it in 22
suites (440 tests; the gates' floor is 431 since M24) whose expected bytes come from ECMA-335, the
recon's measurements and Python prototype, ilasm, and C# compiled in scratch: among them the IL
builder rebuilds ilasm's 371-byte `main` of the recon's sample module instruction by
instruction, the 0xFFFF padding at 0xFFFE, 0xFFFF and 0x10000 rows, every limit, R6 order, the
same bytes from two identical builds, content IDs checked against `System.Reflection.Metadata`,
a module's envelope against a netmodule of the C# compiler, a writer-reader round trip of every
table the writer supports, wide heap and table indexes, public key tokens, and every link-info
entry, flag, check and printed line. M20's three suites (`CLIImageLayoutTest`,
`CLITrailerTest`, `CLICallAdapterTest`, 73 tests written from the plan alone) check every rule
of the layout, rebuild Phase 1's layouts and module initializers of
`llvm/test/CodeGen/MSIL/module-initializer.ll` and `global-relocs.ll`, run the recorded
trailer methods in a small CIL interpreter over a simulated heap (every store against the
alignment it may assume, every site, field and imported address), and evaluate every adapter of
plan 5.9.8 in both directions with its `.maxstack`.

Two tools in `llvm/tools` use the library (GettingStarted.md section 6):

- `llvm-cil-dump` prints canonical listing v1 (`--canonical`, the default) with every option of
  `mdcanon`, the PE, CLI and metadata headers (`--headers`), every table row (`--tables`) and a
  CIL object's link-info record (`--link-info`). Its canonical listing is lit's `%msil_canon`
  from M17 on, and it must print the same bytes as `mdcanon` below: M17's gate compares the two
  on every C program of `msil/test/M1` at `-O0` and `-O2` and on its copy, with the default
  options and with every normalization on, and their statistics and full listings on the .NET
  Framework `mscorlib.dll` and .NET 8's `System.Runtime.dll` and `System.Private.CoreLib.dll`,
  the listings also on the `System.Runtime.dll` of the .NET 8 reference pack.
- `llvm-cil-copy` reads an IL-only image and writes it again with `MetadataBuilder` and the PE
  writer, renumbering every token: the end-to-end check of the library before `msil-ld` wrote
  images (M20). The copy takes its kind and machine from the input (a DLL with an entry point
  becomes an executable), has one row for duplicate TypeRef and MemberRef rows, and keeps a CIL
  object's link-info record but not its COFF symbol view; an input that `MetadataBuilder`
  cannot rebuild (a table outside its writer set, a class whose base type is a later row, a
  lone surrogate in a user string, events, ...) is a named error (GettingStarted.md section 6).
  The copy of every C program of `msil/test/M1` at `-O0` and `-O2` lists exactly
  like its ilasm image and is the same byte for byte when made twice, and the copies of the 20
  programs of `msil/test/M1/11-programs` at `-O2` pass the verification of section 4, get no
  PEVerify metadata message that the ilasm image does not get, survive the ildasm and ilasm
  round trip, and run with the expected transcript on .NET 8, five of them also on .NET 10,
  .NET Framework 4.8 and WSL .NET 10.

The C# tools in `msil/utils/mdtools/` (GettingStarted.md section 7) check the library and its
users from outside, over System.Reflection.Metadata:

- `mdcanon` prints *canonical listing v1* (plan 5.7.10): an assembly's metadata and IL as text
  without anything that depends on the image layout (tokens, heap offsets, RVAs, header forms,
  the MVID). It was lit's `%msil_canon` in M16; from M17 that is `llvm-cil-dump --canonical`,
  which prints the same bytes, and `mdcanon` stays the independent second implementation that
  `cli-corpus-check.py --mode dumpers` and `msil/test/harness/canon-agree.test` compare it
  with. The equivalence oracles of M19-M23 compare listings: an object against the ilasm build
  of its text (M19), `msil-ld`'s image against `-S` and ilasm (M20). Its six options of
  plan 5.12.6 remove exactly the differences those comparisons allow (the assembly hash
  algorithm, ilasm's parameter rows, ilasm's `InitLocals` on bodies without locals, ilasm's
  quieting of float32 signaling NaNs, the P/Invoke module names and access).
- `check-cil-defs.py` finds `CILOpcodes.def` equal to the 218 opcodes of
  `System.Reflection.Emit.OpCodes` plus `no.`, which that table lacks.
- `cli-corpus-check.py --mode ilasm` shows that the listing does not depend on the assembler:
  the 20 programs of `msil/test/M1/11-programs` at `-O0` and `-O2`, assembled by the Framework
  ilasm and by the NuGet ilasm 10.0.12, give 40 of 40 equal listings, although every pair of
  images differs.

### Binary CIL (M18)

From M18 the backend emits CIL instructions and nothing else: each instruction that the
AsmPrinter emits is one MC instruction of one CIL opcode, and the ILAsm printer and a binary
encoder both read it, so the text and the binary CIL of M19's objects are two encodings of one
stream (plan M18; how to see the encoding is in GettingStarted.md section 3).

- **One record per opcode.** `llvm/lib/Target/MSIL/MSILInstrCIL.td` holds one record
  `CIL_<Opcode>` for each of the 219 opcodes of `CILOpcodes.def`, with the opcode's value, its
  ILAsm text as the mnemonic and the operand its kind takes. The machine instructions of
  instruction selection keep their records but no longer reach the streamer: the lowering
  expands each into CIL instructions (a 64-bit constant into `ldc.i4` or `ldc.i8` and `conv.i`,
  a global address into `ldsfld` plus an offset and `add`, `memmove` into `conv.i8`, `dup` and
  a `call` of `Buffer::MemoryCopy`, a jump table into `switch` and `br`, a trap into `ldnull`
  and `throw`, memory flags into `unaligned.` and `volatile.` prefixes, ...). The module
  initializer `<Module>::.cctor` and `'<msil>Main'` are built with the library's IL builder, in
  Phase 1's instruction order and with Phase 1's `.maxstack` (since M20 by `cli::buildTrailer`
  of `llvm/lib/CLI`, which `msil-ld` uses too).
- **The shortest forms (plan Q26).** Phase 1 already printed the short forms of 32-bit
  constants and of argument and local indices. Since M18 branches use their short forms
  (`br.s`, `brtrue.s`, `blt.s`, ...) where the target is in reach, and 64-bit constants
  (`ldc.i4.m1` then `conv.i`), global address offsets and the `.cctor` and `'<msil>Main'`
  bodies use the shortest `ldc.i4` forms. The branch forms of a method are chosen once, before
  it is emitted: every branch starts short, and a branch whose displacement from the next
  instruction leaves -128..127 is widened to its long form, until nothing changes; `switch`
  entries stay 32-bit. `msil-ld` will never relax branches (plan 5.8), so the text and the
  bytes always agree.
- **`nomangle`.** Every P/Invoke, in `-S`, llc and `msil-ld`'s text alike, is
  `pinvokeimpl("<module>" [as "<entry>"] nomangle cdecl)`: ImplMap flags 0x0201, Design.md
  5.3's `ExactSpelling`, so the runtime binds exactly the entry name and never tries another
  spelling of it. The D14 table itself did not change.
- **The encoder.** `MSILMCCodeEmitter` encodes each instruction from the opcode table: one byte
  or `FE` and one byte, then the operand, little-endian, with floating-point constants as their
  exact bits (signaling NaNs included). A metadata token is four zero bytes and a fixup that
  names the operand's class (`fixup_cil_method_token`, `fixup_cil_field_token`,
  `fixup_cil_sig_token`, and the type, `tok` and string kinds for later milestones), which M19's
  object writer turns into a token; a branch is a PC-relative fixup on its label, and so is
  each `switch` entry. `llc -show-mc-encoding` prints the bytes and fixups of every instruction
  as comments, and the text with those comments still assembles with ilasm while no instruction
  has more than 191 fixups: `MCAsmStreamer` prints fixup i as `char('A' + i)`, so entry 191 of
  a `switch` (the 192nd fixup) prints as a NUL byte, later ones also as LF (201) and CR (204),
  and ilasm cannot assemble the text of a `switch` of more than 191 targets (jump tables have up
  to 4096 entries, D35); plain `-S` text is not affected. Since M19 the CIL object writer
  writes these bytes into CIL objects and fills each token from the object's own metadata
  rows ("CIL objects" below).
- **Operand classes.** Each token operand records what it names, from the IR alone: a function
  defined in the module, or a declaration with `import_module` or `import_name` (plan 5.10.7);
  any other function, library calls included; the address field `'<msil>fn_<name>'` of a
  function; a global variable defined in the module (`common` ones included), or another one;
  the signature of a `calli`; a member of the .NET base class library. They print as Phase 1's
  text (`int32 'f'(int32)`, `native int 'g'`, `native int '<msil>fn_f'`, `void
  [mscorlib]System.Threading.Interlocked::MemoryBarrier()`), and llc's `-M object-form` prints
  the spelling of M19's CIL objects instead (plan 5.8.4): `int32
  [msil.extern]'<msil>Symbols'::'f'(int32)` for an undefined function, `native int
  [msil.extern]'<msil>Symbols'::'x'` for an undefined variable, `native int
  [msil.extern]'<msil>FnAddr'::'f'` for a function address, and the scope `[msil.bcl]` for a
  BCL member. A function or variable defined in the module prints alike in both.
- **The BCL list.** `llvm/include/llvm/CLI/BCLMembers.def` is the one list of base class
  library types and members that generated code uses (plan 5.11.7): `System.ValueType` (the
  base of the data image's value type) and the five members of D10 with their owner types,
  `Marshal::AllocHGlobal`, `Marshal::StringToHGlobalAnsi`, `Environment::GetCommandLineArgs`,
  `Buffer::MemoryCopy` and `Interlocked::MemoryBarrier`, all required and all in `mscorlib`.
  Every BCL name the backend and `msil-ld` print or write comes from it, and M20-M22 add the
  members they need: M20 added `Marshal::StringToHGlobalUni` and the constructor
  `EntryPointNotFoundException(string)` with its type, for the data-import helper, and
  `System.Object`, the base type of spill classes, all in `mscorlib` too. M21's reference
  binder binds them by it, and M21 added `System.Runtime.InteropServices.NativeLibrary` with
  `Load(string)` and `GetExport(native int, string)`, which the data-import helper uses when
  the references define them; these three are not mscorlib-safe, so the built-in table of
  links without references leaves them out (section 2, "Reference assemblies and the base
  class library"). New entries go after the existing ones, so no id changes.
- **The encoder equals ilasm.** `cli-corpus-check.py --mode encoder` (the `encoder-parity` leg,
  GettingStarted.md section 7) compiles each of the 99 C programs of `msil/test/M1` at `-O0`
  and `-O2` with `llc -show-mc-encoding`, assembles the same text with the .NET Framework
  ilasm, rebuilds each method's bytes from the encoding comments and compares them with
  ilasm's: 2,819 of 2,819 method bodies of the 198 modules are equal, with the same
  `.maxstack`, and each of their 24,099 token fixups names the member that ilasm's token names;
  their 23,316 branch and `switch` fixups resolve to ilasm's displacements. A float32 signaling
  NaN constant, which ilasm quiets (section 3, "Limits"), counts apart as `snan-quiet`; the
  corpus has none. A `switch` of more than 191 targets (see "The encoder") is found in the
  listing before it is parsed or assembled and fails its program and level with a message that
  names the `switch` and its target count, instead of ilasm's generic failure; the corpus's
  largest `switch` has 68 targets.
- **The text did not change otherwise.** The IL snapshot of M18's build, compared with that of
  M17's with `il-snapshot.py --normalize forms` (GettingStarted.md section 7), has the same IL
  and diagnostics for all 2,712 compiles of the 452 inputs of `msil/test/M1` and
  `llvm/test/CodeGen/MSIL` on four triples; 1,861 of the `.il` files differ only in the
  shortest forms and `nomangle`. The FileCheck tests of `llvm/test/CodeGen/MSIL`,
  `clang/test/CodeGen/MSIL` and `lld/test/MSIL` and the `msil-basic` test of
  `update_llc_test_checks` (83 files) changed only to follow those forms (rewritten, also
  inside FileCheck's regular expressions, and the checks that pinned the absence of a short
  form or `nomangle` deleted) and in comments, which `check-il-forms-diff.py` checks.

### CIL objects (M19)

How to write and read them, with examples, is in GettingStarted.md section 3 ("CIL objects");
plan 5.8 is the contract.

- **What writes them.** `clang -c` and clang-cl `/c` (one `cc1 -emit-obj` job: no assembler,
  no bitcode, no link; `<name>.o`, with clang-cl `<name>.obj`), `clang -cc1 -emit-obj` and
  `llc -filetype=obj`, on every MSIL triple of D6: x86_64 and aarch64, Linux, windows-msvc and
  windows-gnu. `-flto -c`, `-flto=thin -c` and `-emit-llvm -c` still write bitcode.
- **What an object is** (plan 5.8.2-5.8.7). An ECMA-335 netmodule in the envelope of the C#
  compiler's images: a PE32+ image for the triple's machine (0x8664 or 0xAA64) with
  characteristics 0x2022 and one `.text` section that holds the CLI header, the method bodies
  and the metadata. It has no entry point, no Assembly row, no `.cctor`, no `'<msil>Main'`, no
  data image and no FieldRVA row, so it cannot run, and nothing in it runs when it is loaded.
  The Module row is named after the base name of the source file (`main.c`; `<msil>module`
  when the module has none), never after `-o`. Each function the file defines is a static
  method of `<Module>` with M18's binary CIL (`public`, or `assembly` for a `static`
  function; bodies never set `InitLocals`), and each variable it defines is a `static
  initonly native int` address field that the linker will set. A function or variable that
  the file does not define is a member of `[msil.extern]'<msil>Symbols'`, called or loaded
  with the call's own signature; the address of a function is a field of
  `[msil.extern]'<msil>FnAddr'`, so a function keeps one address in the whole program; and
  the types of the base class library sit in the unbound scope `[msil.bcl]`, which `msil-ld`
  binds (M21). An undefined function declared with `import_module` gets one P/Invoke stub on
  that module per signature it is called with (`import_name` alone: on the placeholder module
  `msil.unresolved`, for `msil-ld` to bind natively under the import name), and one with its
  declared signature when the object only takes its address. Rows come in a fixed order (plan
  5.8.3, R6), the one ilasm gives the same object written as text, so both number every token
  alike.
- **The link-info record v1** (plan 5.8.8) sits in a custom attribute of the Module row and
  says what the symbol table, sections and relocations of a native object say: the triple, the
  ABI version and the data model (the sizes of `void *`, `long`, `wchar_t` and `long double`:
  8,8,4,8 on the Linux triples, 8,4,2,8 on the Windows ones); one symbol per global, in a fixed
  order (variables, functions, aliases, then the library calls of code generation), with its
  kind, binding (GLOBAL, WEAK, LOCAL or COMMON), visibility, `dllimport` and `dllexport`, its
  `llvm.used`, alias and import flags and its metadata row; one data segment per variable the
  file defines, named by its `section` or else `.data`, `.rodata` or `.bss`, with its bytes,
  alignment and flags (C strings, read-only, zero, kept by `llvm.used`); the data relocations
  (the address of a variable or of a function in 64 or 32 bits, and the difference of two
  addresses); COMDAT groups; the constructors of `llvm.global_ctors` in array order with their
  priorities; what a call's IL signature does not say (no prototype, an `sret` result, `byval`
  parameters with their sizes); and the linker options of `#pragma comment(lib)` and
  `!llvm.dependent-libraries`. `llvm-cil-dump --link-info` prints it, one line per entry. M19
  wrote version 1.0 without freezing it. M20 added one call flag, `NATIVE_INCOMPATIBLE` (0x8),
  on the entry of a definition or call whose result or parameters are not native scalars (a
  struct returned in registers, an `__int128`, a vector, a `_Float16`), so that `msil-ld` can
  refuse to bind such a function natively, and M20's commit froze version 1.0, after `msil-ld`
  had linked every M20 row of the link-semantics matrix with it. From then on a field never
  changes its meaning or encoding within major version 1; a minor version may add kinds, flag
  bits and enum values, which an older `msil-ld` reports as `invalid link-info record:
  v1.<minor> uses <feature>, which this toolchain does not support` where it must understand
  them, and `msil-ld` mixes objects of every minor version of major 1 (plan 5.8.9).
- **The COFF symbol view** (plan 5.8.6). A COFF symbol table at the end of the file, one
  symbol per record symbol in record order, and three empty marker sections `.data`, `.rdata`
  and `.bss` let symbol tools read an object like a native one: `llvm-nm` prints `T` for a
  function (aliases included), `D`, `R` or `B` for a variable in a writable, read-only or zero
  segment, `C` for a common symbol and `U` for an undefined one, weak or not (never `W`), in
  lower case for a local symbol; `llvm-ar rcs` indexes the defined global symbols and the
  commons; GNU `nm` and `ar` agree (in WSL); `llvm-objdump -t` and `llvm-readobj --symbols`
  list the symbols. `msil-ld` never reads the view, and a copy by ilasm or `llvm-cil-copy`
  drops it.
- **What object mode changes** (plan 5.8.10). Whole-program output (`-S`, llc text and
  `msil-ld`'s `--lto-emit-asm` text) is the same as before byte for byte; in an object the
  rules that need the whole program become symbols for `msil-ld`:

  | C or IR | In a CIL object | In `-S` and llc text |
  |---|---|---|
  | a function the file does not define (another file's, `malloc`, a library call such as `memcpy`, a `__` helper) | an UNDEFINED symbol, called through `'<msil>Symbols'` | an error unless the D14 table imports it |
  | an `extern` variable the file does not define | an UNDEFINED data symbol; with `import_module` or `import_name`, IMPORT with both names | `external global variable ... (phase 2 linker)` |
  | a `weak` (or `linkonce`) definition, an MSVC string literal, `__declspec(selectany)` data | WEAK, in its COMDAT group if it has one (selection `any` or `nodeduplicate`) | an ordinary definition |
  | a `weak` declaration | UNDEFINED WEAK | null, and a trap stub for calls (M12) |
  | a `common` variable | COMMON, with its size and alignment | a zero-initialized definition |
  | an alias of a definition (of a function at offset 0, of a variable at a constant offset) | an ALIAS symbol with its own linkage and visibility | the aliasee, plus a forwarding method (M12) |
  | `section` on a variable | the name of its segment | since M20 laid out as a one-object link lays it out (an error in M12-M19) |
  | `llvm.used` | NO_STRIP, and its segment is kept (RETAIN) | nothing |
  | constructors | INIT entries in array order, with their priorities | calls in `<Module>::.cctor`, by priority |
  | `#pragma comment(lib)`, `!llvm.dependent-libraries` | LINKER_OPTIONS | ignored |
  | visibility, `dllimport`, `dllexport` | the symbol's flags | ignored |
  | a call of a declaration without a prototype (`int f();`) | one MemberRef per IL signature of its calls, each marked NO_PROTOTYPE, and no wrapper | Phase 1's prototype from the calls, and wrappers |

  Phase 1's two prototype passes stop at undefined functions in object mode: a declaration
  without a prototype keeps its type and attribute, and no call of an undefined function gets
  a wrapper, so a K&R function called as `f(1, 2)` and as `f(1)` has two MemberRefs, and
  `msil-ld` checks each call against the definition (M20). Phase 1 derived one prototype
  from the first call and could lose an argument (`knr-two-arities` in the matrix above). Two
  calls with one IL signature that pass their arguments differently (a `byval` struct or an
  `sret` result in one, a plain pointer in the other) give the warning `calls to '<f>' pass
  incompatible arguments; the object records the first call's layout`. Thread-local
  variables, `llvm.global_dtors`, ifuncs and module `asm` stay the errors of section 3, as
  variadic functions did until M26. Object mode adds three errors: `alias '<a>' must
  point to a definition plus a constant offset for MSIL`, `comdat '<c>' uses selection kind
  '<k>', which MSIL does not support` (`largest`, `exactmatch`, `samesize`), and `symbol
  '<name>' starts with '<msil>', which MSIL reserves for the names it generates`.
- **Object-form text.** `clang -S -mllvm -msil-object-form` (llc: `-msil-object-form`)
  writes the object as ILAsm text instead of the runnable module: a header comment, the three
  placeholder `.assembly extern` lines, the methods with the operand spelling of `-M
  object-form` (M18), the fields and stubs, then `.module` and the record as a `.custom` blob.
  ilasm turns it into an object whose canonical listing (`llvm-cil-dump --canonical
  --params=drop --initlocals=ignore-without-locals --snan=quiet`, which ignores ilasm's
  parameter rows, its `InitLocals` on bodies without locals and its quieting of float32
  signaling NaNs) and record equal those of `clang -c`'s object; only the COFF view is
  missing. That comparison is the tests' oracle; `msil-ld` never reads the text.
- **Determinism.** The MVID and the time stamp are a hash of the file, and an object depends
  only on the IR and the options, so two compiles in different directories with different
  `-o` names write the same bytes.
- **Linking them.** `msil-ld` links CIL objects since M20 (next subsection), and a
  compile-and-link command compiles to them; until then it rejected them, `<file>: linking CIL
  object files and .NET assemblies is not supported yet`, so a compile-and-link command
  compiled to bitcode and a program of several files was compiled with `-flto -c`. An object
  that went through ildasm and ilasm is not guaranteed to link (plan 5.8.4). Native librarians
  and linkers refuse CIL objects as they refuse other netmodules: `lib.exe` with `LNK1302: only
  support linking safe .netmodules; unable to link pure .netmodule`, `llvm-lib` with `not a
  COFF object, bitcode, archive, import library or resource file`, and `lld-link` and `ld.lld`
  with `unknown file type`. `llvm-ar` and GNU `ar` archive them.
- **Reading them.** `llvm-cil-dump` (`--headers`, `--tables`, `--canonical`, `--link-info`),
  both ildasms, System.Reflection.Metadata (`mdcanon`), and the symbol tools above.
- **Tests.** The 12 `object-*.ll` tests of `llvm/test/CodeGen/MSIL` write objects with `llc
  -filetype=obj` and check them through `llvm-cil-dump`: the envelope (`object-envelope.ll`),
  every symbol row and the data model (`object-symbols.ll`), aliases, data segments and
  relocations, COMDAT groups, constructors, calls (the K&R case in both call orders), import
  stubs, the errors of object mode, the object-form text, the COFF view with `llvm-nm` and
  `llvm-ar`, and the matrix case `p7-flags`; most of them also compare the object with ilasm's
  object of its object-form text. They require the lit feature `llvm-cil-dump`, which the
  directory's `lit.local.cfg` sets when the build has that tool, so a tree without it reports
  them UNSUPPORTED (under a gate's `msil_require_verify=1` it is a configuration error).
  `clang/test/Driver/msil-object.c` checks `-c` and `/c`, their jobs and errors, that two
  compiles from different directories give the same bytes, and the `llvm-nm` letters and
  object-form text of what they write; `clang/test/CodeGen/MSIL/emit-obj.c`, which requires
  `llvm-cil-dump` too, checks `cc1 -emit-obj` and the headers and records of the objects that
  `-c` and `/c` write; and `msil/test/M2/08-semantics/knr-two-arities.test` ran through LTO
  until M20, which added its object row. The non-lit legs `obj-text` and `obj-text-wsl`
  (GettingStarted.md section 7) check every C program of `msil/test/M1` at `-O0` and `-O2`, and
  the programs of `11-programs` for the Linux triple too: the object of `clang -c` must list
  exactly like ilasm's object of its object-form text, record included, and have the same
  `--link-info` lines; two compiles from different directories must give the same bytes;
  `mdcanon` and both ildasms must open it; its envelope must be the one above; the consistency
  rules C1-C5 and C7 of plan 5.8.5 must hold between its metadata and its record, and between
  ilasm's object and the same record; and `llvm-nm`, the `llvm-ar` index and, in WSL, GNU `nm`
  and `ar` must list the symbols the record gives.

### CIL object links and the image (M20)

How to link CIL objects and read the map of an image, with examples, is in GettingStarted.md
section 3 ("Programs of several files"); plan 5.9 is the contract.

- **No ilasm.** `msil-ld` links CIL objects, archives of them, LLVM bitcode and native
  libraries in one link and writes the program's assembly itself: an IL-only PE32+ executable
  for the triple's machine in the envelope of the C# compiler's images (one `.text` section, no
  native code, characteristics 0x0022, a 4 MB stack reserve), whose entry point is
  `'<msil>Main'`. It is an EXE image whatever `-o` says (a name that ends in neither `.exe` nor
  `.dll` gets the warning `<path>: the output name ends in neither .exe nor .dll; msil-ld writes
  an EXE image`), so the one file runs under `dotnet exec` and directly on .NET Framework 4.8;
  since M22 `-shared` writes a DLL image instead (below).
  The Assembly row is named after the output's stem (or `--assembly-name`, `-soname`), with
  version 0.0.0.0 (since M22 `--assembly-version`), the hash algorithm SHA1 (0x8004) and no
  public key, and the Module row after
  the output file's name; the MVID and the time stamp are a hash of the image, so the same
  inputs give the same bytes (the `det` leg compares the objects, archives and images of two
  builds). clang's compile-and-link command compiles each source with `cc1 -emit-obj` and links
  the objects (`-flto` keeps bitcode and LTO). `--lto-emit-asm`, the ILAsm text of an LTO link,
  is optional and takes bitcode only: `<file>: --lto-emit-asm cannot link CIL objects; link
  without --lto-emit-asm`, `ThinLTO and --lto-partitions cannot write ILAsm text; link without
  --lto-emit-asm`.
- **Inputs (plan 5.9.4).** Each object is read with the ECMA-335 reader, and its link-info
  record is decoded and checked against its metadata (the consistency rules of plan 5.8.5); a
  file that breaks them is a named error (`<file>: malformed CIL object: <rule>: <detail>`,
  `<file>: not a CIL object (no link-info record)`, `<file>: invalid link-info record: ...`,
  `malformed method body in '<m>' at IL offset <n>`), never a crash. Every input must have the
  link's triple, toolchain ABI version and data model (`<file>: data model 8,8,2,8 differs from
  8,8,4,8 in <f0>`), the objects that LTO writes included, which is how a bitcode file compiled
  with another `wchar_t` size is found. Archive members are lazy, as for bitcode. A .NET
  assembly is, since M21, a reference assembly ("Reference assemblies and the base class
  library" below) and, since M22, a library input when this toolchain built it ("Libraries and
  assembly-to-assembly linking" below); in M20 it was `<file>: .NET assembly inputs are not
  supported yet`.
- **Symbols and tokens (plan 5.9.5, 5.9.7).** Object symbols resolve by M14's port of lld/ELF's
  rules: strong, weak and common definitions (common symbols of one name become the largest,
  with the largest alignment), aliases (of a function, or of a variable plus an offset), weak
  undefined references, and COMDAT groups, whose losing copies are discarded (a reference to a
  symbol of a discarded copy is `relocation refers to a symbol in a discarded section: <s>`).
  A LOCAL (`static`) symbol stays in its object, and a LOCAL method or field whose name another
  member already has is renamed `'<name><msil><n>'`. `msil-ld` decodes every method body and
  maps every token of it to a row of the output: definitions of any object, placeholders of
  `[msil.extern]` and import stubs bound to their definitions or P/Invokes, function addresses
  to one `'<msil>fn_<name>'` field per function, BCL members, local signatures, the classes of
  exception clauses and user strings. Bodies are copied byte for byte with only their tokens
  rewritten, so code size, branches, `.maxstack` and exception clauses never change.
- **Calls whose signatures differ (plan Q8, 5.9.8).** Each call that `msil-ld` binds by name to
  a definition (a call of `'<msil>Symbols'`, an import stub resolved to a definition, and the
  calls inside a losing weak or COMDAT copy, which now reach the winner) is compared with the
  definition through `cli::classifyCall`. Extra trailing arguments, missing ones (passed as
  zero), an `int32` where the definition takes a `native int` or the reverse (`conv.i`,
  `conv.i4`), and a result that one side has and the other does not, get an adapter
  `'<msil>adapt_<name>_<n>'` (one per definition, call signature and call flags) and a
  warning; integer against floating point, `float` against `double`, an `sret` result on one
  side only and differing `byval` parameters are errors, and a variadic side was `variadic
  functions are not supported yet: <f>` until M26 (since M26 equal variadic sides bind and
  others are `function signature mismatch`, "Variadic functions and acyclic dynamic allocas
  (M26)" below). The texts are wasm-ld's:

  ```text
  msil-ld: warning: function signature mismatch: add
  >>> defined as int32(int32, int32) in callee.o
  >>> called as int32(int32, int32, int32) in caller.o
  >>> adapter: drops 1 extra argument
  msil-ld: error: function signature mismatch: half
  >>> defined as int32(int32) in fcallee.o
  >>> called as float32(float32) in fcaller.o
  >>> argument 1 is float32 at the call but int32 in the definition (different native register classes)
  ```

  Calls through function pointers are not checked, as natively. Under LTO,
  MSILFixFunctionBitcasts applies the same table when `msil-ld` sets the module flag
  `msil-lto`, with the same warnings and errors without the ` in <file>` parts, for every
  mismatch across files at every LTO level: it runs before LTO optimization (the post-link
  early extension points) and again in code generation (plan 5.9.8 and D30 as amended for M20).
  Inside one file the compile step of `-flto` keeps its pre-link pipeline, so at `-O1` and above
  it may already fold a mismatched call (InstCombine when the argument has the size of the
  parameter, then the inliner), as `clang -c -O2` does on the object path, where `msil-ld` never
  sees a call inside one object; such a call links without a diagnostic on both pipelines. A
  file compiled at `-O0`, and a mismatch that the optimizer cannot fold (an `int` argument for
  a `long long` or pointer-sized parameter), get the warning or error exactly once at every LTO
  level (`msil/test/M2/02-lto/intra-tu-mismatch.test`). `clang -S` and `-c` keep Phase 1's
  silent wrappers inside one file. A direct call of an undefined weak function runs a trap stub
  `'<msil>undef_<name>'` (`ldnull`, `throw`), one per call signature.
- **The data image (plan 5.9.9).** `cli::layoutImage` lays out one data image for the program
  from the objects' segments, one per variable: `.data`, `.rodata` and `.bss` segments one by
  one, and every other section name as a group placed where its first segment is (on the Linux
  triples `.init_array.<N>` and `.fini_array.<N>` join their section, ordered by priority; on
  the Windows triples the part of the name before `$` names the group and the full names order
  its members, as in lld-link); initialized data first, then zero data and common symbols in
  input order; equal C-string segments share one copy. A program without named sections and
  common symbols gets Phase 1's layout. A difference of two addresses is folded into the image
  (`symbol difference '<a>' - '<b>' in <file> does not fit in a <w>-byte value` when it does
  not fit); the image is at most 2 GiB (`the data image of <n> bytes is larger than MSIL
  supports (2 GiB)`).
- **Named sections and constructor tables.** On the Linux triples an undefined
  `__start_<sec>` or `__stop_<sec>` is the address of the start or end of the output section
  `<sec>` when its name is a C identifier, as in ld.lld. On the Windows triples they stay
  undefined (`undefined symbol: __start_myreg`), as with link.exe and lld-link. The 8-byte
  entries of `.init_array*` (Linux) and `.CRT$XC*` (Windows) sections are constructors that run
  together with those of `__attribute__((constructor))`, in a native link's order: by priority
  (Linux) or section name (Windows; a constructor's priority gives the name clang's COFF
  lowering gives it), then in link order, and within one object its table entries before its
  constructors of equal key, which is what ld.lld and lld-link give a `clang -c` object. An
  entry that is not a function address is `constructor table entry at <section>+<off> in
  <file> is not a function address`. Since M22 a constructor on the Linux triples may take
  glibc's `(int argc, char **argv, char **envp)` or a prefix of it, and gets them ("Rust
  bitcode" below); any other constructor that takes arguments is `global constructor '<c>'
  takes arguments, which MSIL does not pass`. Since M21 a null entry (zero bytes, no
  relocation) of a
  `.CRT$XC*` table on the Windows triples is skipped, as the MSVC CRT's `_initterm` skips it,
  in `msil-ld`'s image and in whole-program text alike (`cli::skipsNullConstructorSlots`); on
  the Linux triples a null `.init_array` entry stays that error, because glibc calls every
  entry (in M20 it was the error on both). Since M23 a null function in `llvm.global_ctors`
  itself (IR such as `[@a, null, @b]`, or an element that is `zeroinitializer` as a whole) ends
  the list on every path, as LLVM's AsmPrinter ends it for every target: through objects and the
  LTO image `<Module>::.cctor` calls `a` only, as the `-S`, llc and `--lto-emit-asm` texts
  always did for a null function, where M22's object writer skipped the null entry and also
  called `b` (on a `zeroinitializer` element the text paths hit an assertion before M23);
  an entry that MSILPrepareIR replaced after its diagnostic is
  still skipped, and modules without a null entry are unchanged (`obj-ctors-null.test`). Since
  M21, too, a hidden or protected data
  reference to `__start_<sec>` or `__stop_<sec>` resolves alike in a link of CIL objects, an
  LTO link and `--lto-emit-asm` text, which in M20 alone reported `undefined hidden symbol`
  for it; when no input has the section, all three report `undefined hidden symbol:
  __start_<sec>`. Destructor tables (`.fini_array*`, `.CRT$XT*`) and
  destructors, `.ctors`/`.dtors`, `.preinit_array*` (Linux; ld.so runs it before every
  `.init_array` entry, a phase MSIL does not have yet) and the other `.CRT$X*` sections, and
  thread-local data, are named errors (destructors and thread-local data until phase 3), never
  dropped silently: `global destructors are not supported yet: <s> in <file>`, `section
  '<name>' in <file> is not supported` (for example `section '.preinit_array' in <file> is not
  supported`), `thread-local storage is not supported yet: <s> in <file>`.
- **`--gc-sections` (plan 5.9.11 as amended in section 12)**, the default, drops the methods
  and data segments that nothing live reaches. The roots are the entry point, the `-u`
  symbols, `used` and `retain` data (NO_STRIP symbols and RETAIN segments), every constructor
  and destructor, every segment of a section that `cli::classifySection` puts in the
  constructor-table, destructor-table or unsupported class (the image runs the first and
  reports the others; thread-local data is no such root), every segment of a section that a
  referenced `__start_`/`__stop_` symbol names (lld/ELF's `-z nostart-stop-gc`), and, on the
  Windows triples, every segment of an explicit section (any name but the default `.data`,
  `.rodata`, `.bss`, `.tdata` and `.tbss`) that belongs to no COMDAT group, as lld-link's
  `/OPT:REF` discards only COMDAT sections. Marking follows the tokens of live methods, the
  relocations of live segments and aliases, and a live segment of an explicit section keeps
  live every segment of its object with the same section name and COMDAT group (or none), as
  ld.lld keeps a whole input section (a CIL object has one segment per variable, a native
  object one input section per section name and group). So entries reached only by pointer
  arithmetic from a live marker in their section stay, as in a native link (`section-bracket`
  in the matrix above). Under `-flto`, LTO internalizes the entries that nothing references and
  drops them before `msil-ld` marks anything, as native LTO does (clang-cl `-flto` with
  lld-link gives the same result). An undefined symbol that only dead code references is not
  reported, as in lld. `--print-gc-sections` prints `removing unused section <file>:(<name>)`
  for each method and segment it drops, and `--no-gc-sections` keeps everything (the
  equivalence oracles link that way).
- **The module initializer (plan 5.9.10).** `<Module>::.cctor` comes from `cli::buildTrailer`,
  which `-S` uses too. It allocates and fills the data image and applies the data relocations:
  up to 32 of them (`--msil-reloc-loop-threshold=<n>`, hidden, for tests) as Phase 1's
  straight-line stores, and above that through a table `'<msil>relocs'` in the image's RVA data
  and one loop over it (unaligned stores, 4-byte sites, function addresses through 8-byte
  slots of the image), so a large initialized table costs a fixed amount of IL instead of
  several instructions per pointer. Native data imports run first, then the relocations, then the
  constructors. Since M22 a link with library inputs runs an `ldtoken` per library and the
  cross-assembly relocations between the relocations and the constructors, and a `-shared`
  library splits the steps over two initializers ("Libraries and assembly-to-assembly linking"
  below).
- **Calls of native functions (plan 5.10.11, 5.10.13, 5.10.14).** A function that binds to a
  native library becomes a P/Invoke stub, one per symbol and IL signature, `assembly static
  pinvokeimpl("<module>" as "<entry>" nomangle cdecl) ... preservesig` with the module string
  exactly as M15 finds it. The checks that M15 made on the merged module after LTO run in
  `msil-ld` for every object, LTO's in-memory objects included, with `>>> referenced by` lines,
  and report: a function of
  the callback list (`qsort`, `signal`, `pthread_create`, ...; explicit `import_module`
  exempt), a variadic call or definition (until M26; since M26 the variadic rules of "Variadic
  functions and acyclic dynamic allocas (M26)" below), a value that a P/Invoke cannot pass natively
  (an
  `sret` result, a `byval` parameter, the record's NATIVE_INCOMPATIBLE flag, the native `long
  double` functions on Linux and MinGW), and a prototype-less function used only by address
  (`the signature of prototype-less function '<f>' cannot be derived: its address is used, but
  it is never called directly; declare it with a prototype`), each with M15's text.
  `--print-imports` lists the P/Invokes of the image.
- **Per-type limits (plan 5.9.12).** The runtimes load at most 65,524 methods and 65,534 fields
  per type. Past that (or past `--msil-type-member-limit=<n>`, hidden, for tests) the members
  move, in row order, from `<Module>` into classes `'<msil>Spill1'`, `'<msil>Spill2'`, ...
  (`private abstract sealed auto ansi`, extending `[mscorlib]System.Object`); `<Module>` keeps
  `.cctor`, `'<msil>Main'` and the image fields, the address fields that move lose `initonly`
  (`.cctor` stores them from outside their class), and the `'<msil>fn_'` fields become
  `assembly` instead of `private`. A generated program of 65,600 functions and 65,600
  variables at `-O0` (two spill classes) links in about 3 seconds and runs on .NET 8, .NET 10
  and Framework 4.8; `msil/test/M2/00-link/spill-limits.test` runs one in the `net8` leg
  (`msil_scale_tests=1`; the `obj` leg before M23). Since M21 its program is two files of 32,800 functions and 32,800
  variables each, because one CIL object cannot pass the per-type limits (section 3,
  "Limits"); M20's single file did not compile with `clang -c`.
- **The base class library.** Objects name BCL types in the unbound scope `[msil.bcl]`. In
  M20 `msil-ld` bound them to `[mscorlib]` 4.0.0.0 with the public key token
  `b77a5c561934e089`, as `-S` names them (D10), so the image runs on .NET 8, 10 and Framework
  4.8 alike, and a reference to any other assembly was `<file>: reference to assembly '<n>'
  needs --reference, which this msil-ld does not support yet`. Since M21 the reference binder
  of the next subsection binds them; a link without references still writes exactly M20's
  rows.
- **LTO (plan 5.9.13).** LTO writes in-memory CIL objects, which `msil-ld` links like any other,
  so ThinLTO bitcode (`-flto=thin`), `--lto-partitions=<n>` and a link that mixes bitcode with
  CIL objects (also in one archive) work, and `--save-temps` also keeps the objects
  (`<output>.lto.o`, `<output>.lto.<n>.o` for further partitions, `<output>.lto.<stem>.o` for
  ThinLTO). The constructor rule above applies to an LTO object as to a `clang -c` object, so
  a program of one file gives the order of a native link without LTO.
- **The map (plan 5.9.14).** For an image, `-Map` adds after `Inputs:` and `Symbols:` (which
  now list the objects and their definitions) the sections `Image:` (the layout: each output
  section, its inputs' segments and their symbols with offset, size and alignment),
  `Methods:` and `Fields:` (each row's token, owner type, input and symbol, and each field's
  image offset) and `Imports:` (each P/Invoke's token, module and entry).
- **Whole-program output (plan Q5, D26 as amended).** `clang -S`, llc and the `--lto-emit-asm`
  text are a one-object link of their module through the same `cli::layoutImage` and
  `cli::buildTrailer`: named sections, `__start_`/`__stop_` symbols (on the Windows triples
  D26's error stays) and constructor-table entries work there too, the texts above name the
  source file, and M12's `global variable @<name> in section "<section>" is not supported for
  MSIL yet (phase 2 CIL objects)` is gone. A module without named sections keeps its text byte
  for byte while it has at most 32 data relocations (`-msil-reloc-loop-threshold`): M20's gate
  compares the IL and diagnostics of every C and IR input of `msil/test/M1` and
  `llvm/test/CodeGen/MSIL` with those of M19's build at an unreachable threshold. Five programs
  of `msil/test/M1`, with 36 to 47 relocations, use the loop at the default threshold:
  `07-globals/reloc-global-ptrs.c` and `string-table.c`, `08-fnptr/dispatch-table.c`, and
  `11-programs/dispatch-vm.c` and `string-table.c`. Whole-program output keeps two Phase 1
  rules where a link differs: it shares no equal C strings, and an initializer that mixes zeros
  and `undef` (`{ i32 0, i32 undef }`) is initialized data there but zero data in an object.
- **The equivalence oracles (plan 5.12.6).** O3: the image of a one-object link with
  `--no-gc-sections` lists exactly like ilasm's image of the same file's `-S` text, allowing
  only the hash algorithm, ilasm's parameter rows, ilasm's `InitLocals` on bodies without
  locals, ilasm's quieted float32 signaling NaNs and the P/Invoke modules and access, which D14
  and M15 decide differently. O4: the image of an LTO link lists exactly like ilasm's image of
  the same link's `--lto-emit-asm` text, with the first four of those allowances. O6: PEVerify
  `/md` reports no metadata message for the image that it does not report for ilasm's.
  `msil/utils/equiv-allowed.txt` lists the allowances and the tests whose difference none of
  them removes (`skip <oracle>[@<triple>][:<level>] <test path> <reason>` lines,
  msil/test/README.md; a line that names a triple or a level covers the test only for that
  triple or level), and the legs with `msil_equiv=1` (since M23 `net8`, `wsl-net10`,
  `refs-net48`, `lto` and `programs-lto`; before, the `obj` legs), `07-equiv/` and the harness
  self-tests of `msil/test/harness/equiv/` run them. Equal `unnamed_addr` C strings are one such difference,
  since `msil-ld` shares them inside one object too while `-S` keeps one copy of each (plan
  5.9.9 rule 6, clarified in section 12 on 2026-10-25), so `11-programs/crc32.c`, whose `-O2`
  build on the Windows triple holds two equal strings, skips O3 there only (`skip
  O3@x86_64-pc-windows-msvc-msil:O2`); at `-O0` and on the Linux triple both sides are equal
  and O3 runs. Since M21 a `skip O6` line exists too, which `msil-verify.py --md-baseline
  --equiv-skip <file> --test <path>` honours as the O3 and O4 lines are honoured:
  `07-globals/alias.c` and `weak-undefined.c` skip O6, because the image has, by plan 5.8.10,
  the address fields of the object's ALIAS symbols and the zero fields of its UNDEFINED WEAK
  ones, which the `-S` build lacks, and on a host where PEVerify `/md` reports every
  `<Module>` field (`0x8013129D`) those fields' messages have no counterpart in the baseline
  (M20's post-commit `obj` leg failed both at `-O0`). Each line covers its own oracle only,
  and O6 runs unchanged for every other test. The ildasm and ilasm round trip of `msil-ld`'s
  images (O2, `msil_pipeline=obj msil_roundtrip=1`) accepts, since M21, one difference, line
  for line: a float32 signaling NaN `ldc.r4` operand that ilasm quieted (`(01 00 80 7F)` back
  as `(01 00 C0 7F)`, `07-equiv/o3-single.test`), which the image keeps exact. Since M22 it
  also accepts, for a library, the top-level class block that a `.custom` of the `.assembly`
  block names (the `'<msil>SymbolTable'` attribute class of every `-shared` output) at another
  position: ilasm defines a TypeDef at its first reference, and the `.assembly` block precedes
  every class, so the class comes back first. The block's own lines and every other line must
  still be equal, and an EXE, whose `.assembly` block names no class, round-trips strictly
  (plan 5.12.6; `prog/roundtrip-moved-class.test` of the harness).
- **Tests.** The 25 `obj-*.test` of M20 in `lld/test/MSIL` link CIL objects from `llc
  -filetype=obj` and read the image with `llvm-cil-dump`: rows, entry points and names, every
  token class, resolution in both orders, common symbols, COMDAT groups, archives, every
  signature text, weak and undefined references, sections and constructors on both triples,
  `--gc-sections`, the relocation loop, spill classes, the map, the triple and data-model
  checks, linker options, P/Invokes and their checks, determinism, LTO and data imports.
  `msil/test/M2` adds the object rows of the matrix above, `00-link/reloc-loop` and
  `spill-limits`, the LTO images of `02-lto/` (`lto-pe`, `thinlto`, `lto-partitions`,
  `mixed-objects-bitcode`) and its signature checks under LTO (`intra-tu-mismatch` for
  mismatches inside one file; `lto-call-attrs`, Linux triples, for calls of one definition
  with one IR call type, each decided by its own `signext`, `zeroext` or `byval` attribute in
  both link orders at `-O0` and `-O2`; `lto-same-type-mismatch` for `sret` and `byval`
  mismatches whose IR call type equals the definition's, which stop the link with plan 5.9.8's
  errors, each once, at `-O0` and `-O2`, as on the object path, the `byval` case on Linux
  triples only), the data imports of `03-native/`, `06-det/det-obj` and `det-archive`, and the
  explicit O3 and O4 checks of `07-equiv/`. The zoo (two `clang -c` objects) exits 63 on .NET 8,
  .NET 10, Framework 4.8 and WSL .NET 8 and 10, with no ilasm.

### Reference assemblies and the base class library (M21)

How to link against reference assemblies, with examples, is in GettingStarted.md section 3
("Reference assemblies"); plan 5.11 is the contract.

- **What binds.** `msil-ld` binds every type and member of the .NET base class library that its
  output uses (the BCL requests of the objects, `[msil.bcl]`, and of `msil-ld`'s own
  synthesized code: the module initializer, `'<msil>Main'`, the data-import helper, the base
  types of the data image and of spill classes) by searching the link's reference assemblies,
  as the C# compiler does. A TypeRef of an object scoped to any assembly other than the
  placeholders `msil.extern` and `msil.link` binds by its type name the same way (M20's `needs
  --reference` error is gone). There is no target-framework option: the references alone
  decide what the output references (D10 as amended for Phase 2).
- **Inputs (plan 5.11.1).** `--reference=<path>` or `--reference <path>` (repeatable; no short
  form, because lld's `-r` is `--relocatable` and `-R` is `--rpath`) names an assembly or a
  directory, whose `*.dll` files with CLI metadata count, not recursively; its other files are
  skipped silently, while a file named explicitly that is no .NET assembly is `<path>: not a
  .NET assembly`. A positional .NET assembly input (a PE image with CLI metadata and an
  Assembly row, such as a `.dll` of a pack) is a reference assembly too, in command-line
  order, unless it carries this toolchain's symbol-table attribute: then it is
  a library input, which the driver hands to `createManagedLibraryFile` ("Libraries and
  assembly-to-assembly linking" below; in M21 it was `<path>: linking .NET libraries built by
  this toolchain is not supported yet`); such a library given with
  `--reference` is skipped with the warning `<path> is a library built by this toolchain; pass
  it as a link input instead`. A .NET assembly inside an archive (a reference assembly or a
  toolchain library) is neither a link input nor a reference: it gives the warning
  `<archive>(<member>): .NET assemblies in archives are not linked; ignored`, with or without
  `--whole-archive`, and the link goes on without it. clang needs no option of its own:
  `-Wl,--reference=<path>` and positional `.dll` inputs reach `msil-ld` as they are. Every
  reference is read through the driver, so `--reproduce` keeps it.
- **The reference set (5.11.2).** Each assembly's identity is its Assembly row (name, version,
  culture) and the token of its public key; diagnostics print it as `<name> <a.b.c.d>
  [<token>|null]`, such as `System.Runtime 8.0.0.0 [b03f5f7f11d50a3a]`. The same path twice
  counts once. Two files with the same identity are one reference when their bytes are the
  same: the later one is skipped with the warning `<path> has the same identity as <path>
  (<identity>); using the first` (either gives the same output). When their contents differ
  they are the error `references <path> and <path> have the same identity (<identity>) but
  different contents`, the two paths in the order of their normalized paths, so that neither
  the outcome nor the text depends on the order of the references: the .NET Framework's
  `v4.8/mscorlib.dll` and the .NET 8 pack's `mscorlib.dll` facade are both `mscorlib 4.0.0.0
  [b77a5c561934e089]`. The same simple name with another version or key is an error (no
  unification, as in Roslyn). The set is indexed lazily: the reader,
  the Assembly row and the names of the public TypeDefs and of the ExportedType forwarders,
  and the member tables only of the types that bind, so a whole `msil-ld` run against the
  .NET 8 pack (163 assemblies) takes about 0.1 s.
- **The core library (5.11.3)** is the unique reference that defines a top-level
  `System.Object` without a base type and references no other assembly (Roslyn's rule). Every
  link with references needs exactly one, because every image has a module initializer and
  `'<msil>Main'`: none is `the references contain no core library (an assembly that defines
  System.Object and references no other assembly); given: <list>`. The list names, in the
  order of their identities (never the order of the command line), each reference that
  forwards or defines `System.Object`, with a note (`(facade, forwards System.Object to
  System.Runtime)`, `(defines System.Object but references mscorlib)`, `(defines System.Object
  with a base type)`); when none does, every reference without a note; and `no references`
  when the `--reference` options added no assembly at all, as for an empty directory, a
  directory of native DLLs or of toolchain libraries only, or a pack's version directory
  (`.../Microsoft.NETCore.App.Ref/8.0.<n>`, which holds no `.dll` itself) instead of its
  `ref/net8.0`. Two are `the references mix two core libraries: <identity> (<path>) and
  <identity> (<path>)`, as for the .NET Framework's `mscorlib.dll` next to a .NET pack's
  `System.Runtime.dll`, and three or more are `the references mix <n> core libraries:
  <list>`, `<n>` in digits and `<list>` each candidate as `<identity> (<path>)` in the order
  of their identities, joined by `, ` with ` and ` before the last. A facade never qualifies:
  it references the assemblies it forwards to.
- **Types (5.11.4)** bind to their definition only: the one public TypeDef of that full name
  (a nested type when every enclosing type is public or nested-public, through its enclosing
  TypeRef; generic types by their arity name, such as ``Gen`1``). Two definitions are `type '<Ns.Type>'
  is defined in two references: <identity> (<path>) and <identity> (<path>)`, in either
  reference order, and three or more `type '<Ns.Type>' is defined in <n> references: <list>`,
  with the list of the core-library error above. A forwarder is followed inside the set to
  the definition, and the AssemblyRef then names the defining assembly with the version of
  its own Assembly row, never
  the facade with its AssemblyRef's version (0.0.0.0 in the .NET 8 pack); a destination that
  is missing is `type '<Ns.Type>' is forwarded by <identity> to <assembly>, which is not among
  the references`, and a name nothing defines or forwards `type '<Ns.Type>' is not defined in
  the references (<n> assemblies)`. A definition in a `System.Private.*` assembly that is not
  a reference assembly (the shared runtime's `System.Private.CoreLib.dll`) binds with the
  warning `<path> is not a reference assembly; binding '<Ns.Type>' to <identity> ties the
  output to one runtime build`, once per assembly.
- **Members (5.11.4)** match by name, then calling convention (static or instance, vararg,
  generic), generic arity, parameter count, return type and parameter types; only public ones
  count. A method other than a constructor that the requested type lacks is searched for in
  its base types, nearest first, up to a type without a base type, and the MemberRef keeps
  the requested type as its parent (plan 5.11.4), where Roslyn would name the declaring type;
  only a managed call's access of a method that a value type or an enum only inherits names the
  declaring type (MC-1, below).
  Constructors are not inherited (ECMA-335 II.10.5.1): `.ctor`, `.cctor` and every attribute
  constructor are looked up on the requested type only. Fields, like constructors, are looked
  up on the requested type only, because the runtime does not resolve a field MemberRef
  through base types: `ldfld` or `ldsfld` that names a derived type for a field of its base
  type throws `MissingFieldException` on .NET Framework 4.8, .NET 8 and .NET 10. For a
  constructor or a field the undefined-member error below then lists only that type's own
  constructors or fields of that name. The runtime resolves a method MemberRef whose parent is a
  reference type from that parent upwards to the first method of that name and signature, custom
  modifiers included, whatever its accessibility, and checks access afterwards
  (`MethodAccessException`), so a non-public method of the requested type, or of a type in
  between, with the public base match's name and signature, custom modifiers included, makes the
  request the undefined-member error, whose list names that method with ` (not public)`; one
  that differs from the match only in a custom modifier does not stop the binding. From a
  value-type or enum parent the runtime does not search the base types: such a MemberRef to a
  method that the type only inherits throws `MissingMethodException` (.NET Framework 4.8, .NET 8
  and .NET 10), so a managed call names the declaring type in the access of such a method (MC-1,
  below); the binder's search, and its errors, are the same for such a parent. Every base type
  that a method request's search needs binds by
  the type rules above (a field request never binds a base type): one that the references do
  not define, define twice or forward to an assembly that is not among them gives that type's
  own error (`type '<Ns.Type>' is not defined in the references (<n> assemblies)`, `... is
  defined in two references: ...`, `... is forwarded by <identity> to <assembly>, which is
  not among the references`), whatever the reference order; for an optional request (below)
  a missing or forwarded-to-missing base type falls back as a missing member does, and two
  definitions are an error whatever the strength.
  Custom modifiers are ignored for matching and copied from the definition
  into the MemberRef, because a call without the definition's `modreq` is a
  `MissingMethodException` at run time; two members that differ only in modifiers are the
  error `.NET member '<signature>' (requested by <file>[ for <switch>]) matches several
  members of '<Ns.Type>' in <identity> (<path>) when custom modifiers are ignored: <list>`. A
  missing member is `undefined .NET member '<signature>' (requested by <file>[ for
  <switch>]); '<Ns.Type>' is defined in <identity> (<path>) but has no such member; overloads
  present: <list>` (the members of that name, joined by `; `, each with ` (not public)` when
  it is not public, or `none`). The request's `<signature>` and each member of the list print
  the calling convention before the return type, as ILAsm does (`[instance ][explicit
  ][vararg ]`), and a generic method's arity after its name (`M<1>`), so a request and a
  definition that differ only in their convention read differently: a request of a default
  `void Fake.G::V()` against a `static vararg void V()` gives `overloads present: vararg void
  V()`, and the arguments of a vararg request follow the sentinel (`vararg void
  Fake.G::W(..., int32)`). A member marked
  `[Obsolete]` binds with the warning `'<member>' is obsolete in <identity>`, and one that
  requires preview features (`[RequiresPreviewFeatures]` on the member, its type or its
  assembly) is the error `'<member>' requires preview features`. Every type of a bound
  signature binds by the same rules, transitively. Diagnostics of the binder print reference
  paths with `/` separators.
- **Emission (5.11.6).** One AssemblyRef per defining assembly that binds something, in the
  order of first use: name, version and culture of its Assembly row, Flags 0, the 8-byte
  public key token, no hash. Nothing is emitted for a reference that binds nothing, rows are
  deduplicated, and `System.Type` values in custom-attribute blobs are rewritten as the
  assembly-qualified name of the definition (`System.Threading.Interlocked, System.Threading,
  Version=8.0.0.0, Culture=neutral, PublicKeyToken=b03f5f7f11d50a3a`). The output depends
  only on the set of references, never on their order or on whether they come positionally
  or by `--reference`, file or directory (the images are equal byte for byte).
- **What the packs give** (the program of the recon's `p1prog.c`, which uses every BCL member
  of Phase 1):

  | References | AssemblyRefs | Runs on |
  |---|---|---|
  | none (built-in table, below) | `mscorlib` 4.0.0.0 `b77a5c561934e089` | .NET 8, .NET 10, .NET Framework 4.8, WSL |
  | the .NET Framework 4.8 reference assemblies (`Reference Assemblies\Microsoft\Framework\.NETFramework\v4.8`, or the NuGet package `Microsoft.NETFramework.ReferenceAssemblies.net48`) | the same row: the canonical listing equals the link's without references | the same |
  | the .NET 8 pack (`<dotnet>/packs/Microsoft.NETCore.App.Ref/8.0.<n>/ref/net8.0`) | `System.Runtime`, `System.Runtime.InteropServices` (`Marshal`) and `System.Threading` (`Interlocked`) 8.0.0.0 `b03f5f7f11d50a3a`, in first-use order | .NET 8, .NET 10 and WSL; the .NET Framework stops with `System.IO.FileNotFoundException` for `System.Runtime` 8.0.0.0 |
  | the .NET 10 pack (`.../10.0.<n>/ref/net10.0`) | the same three at 10.0.0.0 | .NET 10; .NET 8 stops with `System.MissingMethodException` (`Entry point not found in assembly ...`, not a `FileNotFoundException`: the .NET 8 host cannot load the .NET 10 references of `<Module>` and reports the entry point missing), the .NET Framework with `System.IO.FileNotFoundException` |

  With the scopes stripped (`llvm-cil-dump --scopes=strip`), the listing of an image bound to
  the .NET 8 or 10 pack equals that of the link without references.
- **Without references (5.11.7, Q10)** `msil-ld` binds through its built-in `[mscorlib]`
  table, exactly when no `--reference` option and no positional reference `.dll` was given,
  whatever they contain. A `--reference` that adds no assembly (an empty directory, a
  directory of native DLLs or of toolchain libraries only, a pack's version directory instead
  of its `ref/net<N>.0`) turns the table off too: such a link fails with the core-library
  error above, `... given: no references`, and a `--print-bcl-binding` request reports that
  error instead of the `pass --reference` text below; it never binds to `mscorlib` without a
  word. It holds
  the mscorlib-safe entries of `llvm/include/llvm/CLI/BCLMembers.def`, bound to `mscorlib`
  4.0.0.0 `b77a5c561934e089` with flags 0, and its rows are exactly those M20 wrote, so every
  link without references gives M20's image byte for byte and O3 keeps holding. `msil-ld
  --print-bcl-table` prints its 24 entries in `.def` order (M21's 14:
  `type [mscorlib]System.ValueType`,
  the owner types `Marshal`, `Environment`, `Buffer` and `Interlocked`, Phase 1's five members
  `Marshal::AllocHGlobal(native int)`, `Marshal::StringToHGlobalAnsi(string)`,
  `Environment::GetCommandLineArgs()`, `Buffer::MemoryCopy(void*, void*, int64, int64)` and
  `Interlocked::MemoryBarrier()`, then M20's `Marshal::StringToHGlobalUni(string)`, the type
  `System.EntryPointNotFoundException` and its constructor `(string)`, and the type
  `System.Object`; then M22's six for the symbol-table attribute of libraries: the types
  `System.Attribute`, `System.AttributeUsageAttribute` and the value type
  `System.AttributeTargets`, `Attribute::.ctor()`, `AttributeUsageAttribute::.ctor(valuetype
  System.AttributeTargets)` and `AttributeUsageAttribute::set_AllowMultiple(bool)`; and since
  P-1a the four of the portable width guard: the type `System.PlatformNotSupportedException` and
  its constructor `(string)`, the type `System.BitConverter` and `BitConverter::GetBytes(int32)`)
  and exits.
  Anything else is `.NET member '<signature>' is not in msil-ld's
  built-in mscorlib table; pass --reference=<reference assemblies>`.
  `msil/utils/check-mscorlib-safe.py` proves every entry by running code: an ILAsm probe that
  takes the token of each entry through `[mscorlib]` must exit 42 on .NET Framework 4.8,
  .NET 8, .NET 10 and WSL .NET 10, and a failing entry is named with its exception
  (`TypeLoadException`, `MissingMethodException`); an entry joins the table only with a passing
  run. Since P-1a the probe also proves every entry public (plan 5.11.7 as amended), because
  the token alone skips the access check, so the .NET Framework 4.8.1's internal
  `Environment::get_TickCount64()` passed it while a call throws: reflection checks that each
  type is visible and each method and field public with a visible declaring type, a non-public
  entry fails with `MemberAccessException` and `check-mscorlib-safe: not public: <entry>`, and
  only `System.Attribute::.ctor()`, which is protected, is accepted as it stands
  (`msil/test/harness/mscorlib-safe.test`). M21's three new entries, `NativeLibrary` with `NativeLibrary::Load(string)` and
  `GetExport(native int, string)`, are not mscorlib-safe and never in the table.
- **Text is never bound (5.11.8).** `clang -S`, llc and `--lto-emit-asm` text keep their
  `[mscorlib]` scopes and the one `.assembly extern mscorlib`, whatever the references (a managed
  call's member and the classes and value types that its declaration names take the declaration's
  ASSEMBLY as their scope when it has one: "Managed calls from C and C++ (MC-1)" below); with
  `--lto-emit-asm`, `msil-ld` still reads the references and applies the identity and
  core-library checks, so a bad set fails there too, and binds nothing. Its native data
  imports therefore always use M20's helper (`kernel32.dll`, `dlopen`/`dlsym`), even with
  references that define `NativeLibrary`: a Linux link with references whose libraries define
  no `dlopen`/`dlsym` stops with `data symbol '<name>' in <module> cannot be imported:
  --lto-emit-asm text is never bound to the references, and the native libraries define no
  dlopen/dlsym` (without references the text of "Native libraries and P/Invokes" above), while
  the object and LTO PE links of the same inputs call `NativeLibrary`. An LTO link that
  writes the image binds as a link of CIL objects does. CIL objects and link-info record v1 do
  not change.
- **Request strengths (5.11.5, Q11).** Every request in Phase 2 is required: a member that the
  references lack is an error. The binder also carries the two optional strengths that phase
  3's codegen switches will use, *drop* (an optimization-only attribute is left out) and
  *substitute* (the call goes to a helper symbol instead), each reported under `--verbose` as
  `note: '<member>' is not defined by the references; <omitted|using helper '<symbol>'>
  (requested by <file> for <switch>)`. Phase 2 has no producer of them (record v1 keeps
  MANAGED_REQUESTS reserved), so they are tested through the hidden option
  `--print-bcl-binding=<request>` (`type:<Ns>.<Name>[/<Nested>]`,
  `member:<BCLMemberId>[:drop|:substitute]`, `typename:<name>`, and `attr:(<params>):<hex>`,
  which rewrites the `System.Type` values of the custom-attribute blob `<hex>` for a
  constructor `instance void .ctor(<params>)`, a rewriting that no Phase 2 input reaches),
  which prints `<request> -> <result>` lines (for `attr:` the rewritten blob in uppercase hex)
  and exits. With references that add no assembly a request prints the core-library error.
- **Native data through `NativeLibrary`** ("Native libraries and P/Invokes" above): the
  data-import helper uses `NativeLibrary.Load` and `GetExport` exactly when the references
  define both, so a program bound to the .NET 8 or 10 pack imports native variables without
  `kernel32.dll` or `dlopen`, on .NET 8, .NET 10 and WSL.
- **Not supported in objects yet:** a MemberRef whose parent is neither a TypeRef nor a TypeSpec
  `valuetype T` of a TypeRef T (an object gives a managed call's static member such a parent,
  MK3: `msil-ld` requests the member on T, and the image's MemberRef has T's TypeRef parent, as
  C# writes it), and a MethodSpec
  (a generic method instantiation, which C does not produce): `<file>: member reference
  '<name>' has a parent other than a type reference, which is not supported yet`, `<file>:
  token 0x<8X> names a generic method instantiation, which is not supported yet`.
- **Executable names (M23).** The image is an EXE image whatever its name, and the driver's
  default output stays `a.exe`, but a program bound to .NET's core library cannot start on
  the .NET Framework, and .NET names its executables `.dll`. So a link without `-shared` whose
  output name ends in `.exe` (in any case) and whose core library is `System.Runtime` (a .NET
  reference pack), `System.Private.CoreLib` (a runtime directory) or `netstandard` 2.1 or later
  warns `<path>: this executable is bound to <core library> <version>, so it runs only on .NET
  through 'dotnet' and cannot start on .NET Framework; .NET executables are named .dll (for
  example -o <stem>.dll)`, with `<stem>` the output path without `.exe`. A link without
  references (the built-in `[mscorlib]` table), with the .NET Framework reference assemblies or
  with `netstandard` 2.0 or earlier, whose images run on both, a `.dll` name and a `-shared`
  link do not warn. Images bound to `netstandard` 2.1 run only on .NET: the .NET Framework 4.8
  ships only `netstandard` 2.0.0.0 and stops such an `.exe` with a `FileNotFoundException` for
  `netstandard` 2.1.0.0 (`output-name-netcore.test` has a fake `netstandard` of each version).
  `msil-ld` still writes neither a runtimeconfig.json nor the native apphost `<name>.exe` that
  the .NET SDK adds: a program bound to a .NET pack and named `prog.dll` runs as `dotnet
  prog.dll` with the `prog.runtimeconfig.json` that the build system writes
  (`msil/test/M2/05-refs/netcore-dll-name`, which runs it that way on Windows and through the
  harness on both triples).
- **Verification.** PEVerify cannot load an image bound to .NET 8 or later reference
  assemblies (it stops with `The system cannot find the file specified` after metadata
  errors), so the `refs-net8` and `refs-net10` legs verify such images with ILVerify against
  the pack they were bound to and skip PEVerify, saying so (`msil-verify.py --skip-peverify
  "bound to .NET <n> references"`), as does a lit run whose `msil_references` path names a
  .NET pack (msil/test/README.md); the same programs get PEVerify in every other leg (section
  4).
- **Tests.** The 17 `bcl-*.test` of `lld/test/MSIL` bind CIL objects of `llc -filetype=obj`
  against synthetic reference assemblies, `Inputs/fakepack/` (15 ilasm sources, among them a
  core library made with ilasm's `.mscorlib` directive, minimal core libraries, a facade with
  nested forwarders, a fake `mscorlib`, a core library with an AssemblyRef, a base class in
  another assembly, a library with the toolchain's symbol table and hand-written objects with
  the field requests that llc never writes, from which `gen.py` builds 54 images, variants
  included, committed as `yaml2obj` YAML and checked against ilasm's images; no binary is
  committed): the options and the reference set, .NET assemblies in archives included
  (`bcl-reference-option`), identities, the same identity with the same and with other bytes
  included (`bcl-identity`), the core-library rule, three core libraries and references that
  add no assembly included (`bcl-corlib`), types (three definitions included), forwarders,
  members with their calling conventions in the texts and the base-type search (constructors,
  a nearer non-public member, and base types that are missing or defined twice included),
  fields, looked up on the requested type only (a base type's public field never binds, and
  the requested type's non-public fields of that name are listed), and modifiers
  (`bcl-types`, `bcl-forwarders`, `bcl-members`, `bcl-fields`, `bcl-modifiers`), the rows and
  their order (`bcl-emission`, `bcl-order`), the built-in table (`bcl-builtin`), request
  strengths (`bcl-strength`), `System.Type` names (`bcl-typename`) and their rewriting in
  attribute blobs (`bcl-attribute`, through `attr:` requests), the data-import helper
  (`bcl-dataimport`), `--lto-emit-asm`, its data-import error with references included
  (`bcl-lto-emit-asm`), and `--reproduce` (`bcl-reproduce`); every one also runs with
  `LLD_IN_TEST=2`. `msil/test/M2/05-refs/` (12
  tests) runs the real packs: `mscorlib-safe` (the probe on every runtime of the leg), `p1prog`
  (in every leg, with the AssemblyRefs that leg must give), `rows-none`, `rows-net8` and
  `rows-net10` (the rows, the runs and the negative runs of the table above),
  `net48-equals-none`, `positional-pack` (byte-identical to `--reference`), `facade-only` and
  `two-corlibs` (the core-library errors), `dataimport-nativelibrary`,
  `lto-text-mscorlib` and, since M23, `netcore-dll-name` (a program bound to the .NET 8 pack,
  named `prog.dll`, run with its runtimeconfig). The legs `refs-net48`, `refs-net8` and
  `refs-net10` run `11-programs`, `00-link` and `05-refs` bound to each pack, and since M23
  `refs-net8` also runs `04-shared` and the library rows of the matrix, on .NET 8 and .NET 10
  (GettingStarted.md section 7).

### Libraries and assembly-to-assembly linking (M22)

How to build a library, link programs and other libraries against it, deploy them and call one
from C#, with examples, is in GettingStarted.md section 3 ("Libraries"); plan 5.9.15 is the
contract and recon `p2/exports-multiasm.md` section 10 the design.

- **What `-shared` writes.** `msil-ld -shared` (clang's `-shared` and clang-cl's `/LD` and
  `/LDd` pass `--shared`) writes a *library assembly*: an IL-only PE32+ DLL image
  (characteristics 0x2022) with entry-point token 0 and no `'<msil>Main'`, also when an input
  defines `main`, which is exported like any function (D27 as amended for M22; `-e` with
  `-shared` warns `--entry is ignored with -shared`). Output names stay the driver's: `/LD
  foo.c` writes `foo.dll`, `-o` is used as given, and `-shared` without `-o` writes `a.exe`, a
  DLL image whatever its name (a name that ends in neither `.exe` nor `.dll` warns `<path>: the
  output name ends in neither .exe nor .dll; msil-ld writes a DLL image`). The Assembly row is
  named after the stem of `-o` (or `--assembly-name`, `-soname`; a name that differs from the
  stem warns `assembly name '<n>' differs from the output file name '<f>'; the CLR loads a
  library only as <n>.dll`), with no public key and the version of
  `--assembly-version=<a>[.<b>[.<c>[.<d>]]]` (parts 0-65535, default 0.0.0.0; it sets an
  EXE's version too; anything else is `invalid --assembly-version value '<v>'`).
- **Exports (plan Q22).** On the Linux triples every defined GLOBAL or WEAK function and
  variable of default or protected visibility, common symbols included, as `ld.lld -shared`
  exports them, so `-fvisibility=hidden` and `__attribute__((visibility("default")))` work as
  natively. On the Windows triples the `__declspec(dllexport)` definitions when any input has
  one, as link.exe does (`--export-all-symbols` exports every default-visibility definition
  anyway), and otherwise every default-visibility definition, as GNU ld's automatic export
  does. Never exported: names that start with `<msil>`, `.ctor` and `.cctor`, and the
  definitions of the members of the archives that `--exclude-libs=<archive>[,<archive>...]`
  names by file name (`libutil.a`; `ALL`: every archive), as in lld/ELF. A thread-local export is `thread-local storage is not
  supported yet: <s> in <file>` (phase 3). Exports are `--gc-sections` roots, and under LTO
  every bitcode definition that may be exported stays visible (irsymtab has no `dllexport`
  bit, so on the Windows triples the selection reads the flags of the objects that LTO writes).
- **The export class (Q23, Q24).** The exported functions are public static methods, with
  Param rows `A_<i>`, of one class, `public abstract sealed` (0x181) and extending
  `System.Object`, named by `--export-class=<Ns.Name>`, else by the assembly name parsed the
  same way: the last `.` separates the namespace (`zl` is a class without namespace,
  `Contoso.Zlib` the class `Zlib` in `Contoso`). An empty name, a `/`, more than 1,023 bytes,
  a namespace or name that starts with `<msil>` (D11's prefix for the toolchain's own names)
  and the value `<Module>` are `invalid --export-class value '<v>'`, for the default from the
  assembly name too, because such a class could repeat a TypeDef that `msil-ld` writes
  (`<Module>`, `'<msil>Data'`, `'<msil>SymbolTable'`, the spill classes), which ECMA-335
  forbids (`Ns.<Module>` is allowed), and a class of more than 65,524 methods is `export
  class '<c>' would hold <n> methods; the CLR allows 65,524`. After the functions come the
  accessors: per function `public static native int '<msil>addr_<f>'()`, which returns the
  function's one address (its `'<msil>fn_<f>'` field), and per variable `'<msil>addr_<x>'()`,
  which returns the variable's address, with a property `<x>` whose getter it is. A function
  alias is a forwarding method of its own name, and a data alias's accessor returns the
  aliasee's address plus the alias's offset. Hidden and `static` functions stay in `<Module>`,
  which no other assembly can name. C# therefore sees a static class with the C functions
  (pointers as `nint`) and an address property per variable.
- **Two-phase initialization (plan 5.9.10).** A library initializes in two module
  initializers. Phase 1 is the `.cctor` of the private `beforefieldinit` class `'<msil>Data'`,
  which holds `'<msil>data'`, the address fields, the `'<msil>fn_'` fields and the data-import
  fields: it imports native variables, allocates and fills the data image, sets the address
  fields and applies the library's own relocations, and names no other assembly. Phase 2 is
  `<Module>::.cctor`, left out when empty: an `ldtoken` and `pop` of each linked library's
  export class, in command-line order, used or not, so that every linked library initializes
  before the code that links it; the cross-assembly relocations, straight-line stores of
  accessor results; then the constructors. Phase-1 state is reached only through
  `'<msil>Data'` fields, so a library whose data point into another library's, in a cycle too,
  finds that data complete. An EXE with library inputs keeps one `<Module>::.cctor`, which runs
  the `ldtoken`s and the cross-assembly relocations after its own relocations and before its
  constructors, as Design.md 4.1 and 5.4 say since plan section 10 item 10 was resolved on
  2026-10-27 (no assembly links against a program, so nothing waits on its first phase). An EXE
  without library inputs, and every `-S` text, is byte for byte what M21 wrote. Since FX-1 a
  library whose `'<msil>Data'` fields spill into spill classes (more than 65,534 of them, or
  `--msil-type-member-limit`) and which has a phase 1 (a data image, a function address or a
  data import) always has `<Module>::.cctor` and starts it with the touch, a read of
  `'<msil>Data'::'<msil>data'` and a `pop`, after the guard on `msil64-unknown-dotnet` and
  before the `ldtoken`s: phase 1 runs inside the module initializer, on one thread, and every
  other thread that first uses the library waits for it. Before FX-1 the type initializers of
  `'<msil>Data'` and of a spill class depended on each other, so when two threads first used
  such a library at the same time one of them could read a spilled field before phase 1 had
  stored it. A library without a phase 1, whose spilled fields are all those of undefined weak
  symbols, which nothing stores, has nothing to race and keeps its output, as does a library
  whose fields do not spill (`shared-data-class.test` pins all three in listings, and
  `spill-race.test` checks the touch in its libraries' listings, runs two first uses on the
  gates' runtimes and runs a C program against each library; "The fix steps and the temporary
  warning after R-a (FX-1 to FX-4)" below).
- **The symbol table (Q25).** A private attribute class `'<msil>SymbolTable'` (extending
  `System.Attribute`, AllowMultiple, constructor `(uint8[])`) carries the table on the Assembly
  row: format 1.0 (magic `MSYM`), flags (0x01 INTERFACE), the toolchain ABI version, the triple
  without its environment version, the C runtime identity, the data model of the inputs (the
  sizes of `void *`, `long`, `wchar_t` and `long double`), the export class, the data symbols
  with size, alignment and flags (const, weak), and the functions that carry flags (weak, and
  ABI followed by the definition's call descriptor: no prototype, the `sret` size and
  alignment, the `byval` parameters), which the signature checks of importers need. The codec
  in `llvm/lib/CLI` refuses another major version, unknown flags and trailing bytes, and M22's
  commit freezes the format. The C runtime identity is the first `-l` of the link, the driver's
  default libraries included, named `c`, `msvcrt`, `ucrt`, `ucrtbase`, `crtdll` or `msvcr*`,
  written as given, else `none` (as with `-nostdlib`), which matches any; a windows-msvc
  library that clang links gets `ucrt`, a Linux one `c`. `llvm-cil-dump --link-info lib.dll`
  prints the table: `SymbolTable v1.0 triple=x86_64-pc-windows-msvc-msil abi=1 runtime='ucrt'
  datamodel=8,4,2,8`, then lines such as `ExportClass 'lib'`, `Data 'counter' size=4 align=4`
  and `Function ABI 'mk' SRET size=12 align=4` (a function that returns a struct
  through `sret`).
- **Linking against a library.** A library is a link input, positional (`zl.dll`) or found by
  `-l` as the managed kind of plan 5.10.9 ("Native libraries and P/Invokes" above); a .NET
  assembly without the symbol table stays a reference assembly (M21). Libraries are read in
  command-line order, the same file twice counts once, and two files of one assembly name are
  `<file>: library assembly '<n>' is also linked from <file>; the CLR loads one assembly of a
  name`. A library with the output's assembly name, compared without case (`foo.exe` linked
  against `foo.dll`, or a library linked against an older build of itself), is `<lib>: library
  assembly '<n>' has the name of the output; the CLR loads one assembly of a name`, because
  the CLR would resolve the library's references to the output. The link's triple comes from
  `--target` or the first CIL object or bitcode file, so a link of libraries alone without
  `--target` (clang always passes one) is `no target triple: pass --target or a CIL object or
  bitcode file`, with `--interface-only` too. A symbol table that does not decode, or has another format version, is an error when
  the library is read; once every input is loaded, each library is checked against the link,
  and its first failure is the error: the toolchain ABI version, the triple (`<file>: target triple <t> is incompatible with <t0>`; the
  vendor does not count), the data model, the C runtime (`<file>: C runtime '<c>' differs from
  '<c0>' of this link`; `none` matches anything, since windows-gnu may mix msvcrt and ucrt),
  the export table (`<file>: malformed export table: <what>`: no export class, a missing class,
  accessor or property, a symbol exported twice, no table), then the library's own AssemblyRefs against
  the link's references, or against `mscorlib` 4.0.0.0 without references (a newer version is
  an error, an absent name the warning `<lib> references <name>, which is not among the
  references`). That warning also names a library built by this toolchain that a linked library
  links and the program's link does not have: a program linked against `a.dll` alone, when
  `a.dll` links `c.dll`, warns about `c`, and giving `c.dll` to the program's link too silences
  it. An AssemblyRef that names, ignoring case, another library of the link or the output
  itself (the other half of a cycle) is not checked against the references. Since M23 a
  library is also checked against bitcode: when the link has no CIL object of its own, the
  model was the first bitcode file's pointer and `long` sizes only, so after LTO `msil-ld`
  compares each library's `wchar_t` and `long double` sizes with the first LTO object's and
  reports `<lib>: data model <m> differs from <m0> in <LTO object>`, where M22 linked such a
  library without a diagnostic (`shared-checks.test`). Undefined symbols bind late, as native ones do, but
  before them: to the first library in command-line order that exports the name, weak
  undefined references included (`--trace-symbol` prints `<lib>: managed definition of
  <s>`). A later exporter warns `symbol '<s>' is exported by <lib1> and <lib2>; using <lib1>`;
  a definition of the program that a library also exports wins for the program, with the
  warning `symbol '<s>' is defined in <file> and exported by <lib>; the output uses its own
  definition`, while the library keeps calling its own (no interposition, Q21); a function
  bound to data or the reverse is `symbol type mismatch: <s>`.
- **Calls, addresses and data.** A call of a library function is a `call` of the MemberRef
  `[lib]Ns.Class::f` with the library's signature, after the check of plan Q8 against the
  export's signature and call descriptor: a difference that an adapter can bridge gets an
  adapter `'<msil>adapt_<f>_<n>'` and the warning `function signature mismatch: <f>`, whose
  `>>> defined as` line ends in `in <lib>`, and the others are that error. The address of a
  library function or variable is a call of its accessor: the object's 5-byte `ldsfld` of an
  address field becomes a 5-byte `call` of `'<msil>addr_<s>'()`, so sizes, branches and
  `.maxstack` stay, and any other use is `<file>: unsupported use of imported symbol '<s>' in
  '<m>' at IL offset <n>`. Importers never take a library function's address with `ldftn`, so
  `&f` is the same in every assembly, on the .NET Framework too (`framework-identity`). A data
  relocation against a library symbol (`int *pc = &counter;`) is a cross-assembly relocation
  that phase 2 (an EXE's one initializer) applies, 8- and 4-byte sites, aligned or not; a
  difference of two addresses of which one is in a library is `symbol difference '<a>' -
  '<b>' in <file> refers to a symbol of <lib>`. Each library gets one AssemblyRef: its name, version and culture,
  flags 0, no key or token (a token makes the .NET Framework refuse such a library). `-Map`
  lists the libraries under `Inputs:`, and under `Symbols:` the symbols bound to their exports
  as `ManagedFunction` and `ManagedData` rows with the library as the input, after the
  natively bound symbols and before `__start_`/`__stop_`, by library in link order (plan
  5.9.14).
- **Every symbol resolved (Q21's `-z defs`).** An assembly has no global symbol scope, so a
  library, like a program, must resolve every symbol: `undefined symbol: <name>` stops a
  `-shared` link too, and a weak undefined symbol stays null. A cyclic pair therefore links
  through an *interface library*: `-shared --interface-only` writes the export class,
  accessors, properties, signatures, identity and symbol table of the real link of the same
  inputs, the table flagged INTERFACE, with stub bodies (`ldnull`, `throw`) and no data image,
  `'<msil>Data'` or initializer, and allows undefined symbols. Linking against an interface
  binds as against the real library (`--verbose`: `<file> is an interface library; deploy the
  library built from the same objects`); the real library is what gets deployed.
  `--interface-only` without `-shared` is `--interface-only requires -shared`.
- **No text.** `--lto-emit-asm` with `-shared` is `--lto-emit-asm cannot write a -shared
  library; link without --lto-emit-asm`, and with a library input `<file>: --lto-emit-asm
  cannot import from a .NET library; link without --lto-emit-asm`, so oracle O4 skips the tests
  that build or link libraries (the `skip O4` lines of msil/test/README.md).
- **Running.** The libraries go next to the program: `dotnet` and the .NET Framework load them
  from the application directory, and a library needs no runtimeconfig of its own. Every
  linked library initializes before `main`, dependencies first: the CLR runs a library's
  module initializer when a method that refers to the library is JIT-compiled, and the
  program's `ldtoken`s refer to each linked library before its constructors run (recon
  exports-multiasm 6.1; `init-order`). The C library state is shared, because every assembly
  calls the same native C runtime: `malloc` and `free`, a `FILE *` and `errno`, read right after
  the call that set it, work across assemblies (`c-state`; CoreCLR's own code may clobber a
  thread's `errno` later, a phase 3 item). C# programs call a library through its export class
  (`csharp-consumer`, compiled by csc for .NET 8 and the .NET Framework 4.8). A missing library
  stops the program before `main` with a `System.TypeInitializationException` around the
  `System.IO.FileNotFoundException` that names it, and a library that lost a function stops the
  method that calls it, when it is JIT-compiled, with `System.MissingMethodException`
  (`missing-library`, `missing-member`).
- **Known limits** (recon exports-multiasm 10.5 and 13; plan 5.9.15):
  - No symbol interposition across assemblies: a symbol that two assemblies define has one
    copy in each (warned), as with `-Bsymbolic`.
  - In a cycle, phase 1 of every library is complete before any constructor runs, but phase 2
    (the cross-assembly relocations and the constructors) of the library that was entered
    first may not have run when the other library's constructors call into it, and which
    constructor of a cycle runs first is unspecified, as natively. Two threads that enter a
    cycle from both ends rely on the CLR's deadlock breaking in type initialization (not
    tested).
  - The address of a *native* function differs between assemblies: each has its own P/Invoke
    stub.
  - A library whose member disappears fails at the caller's JIT time, not when the program is
    linked again; .NET 8 and later also refuse a library older than the version the program
    was linked against (`System.IO.FileNotFoundException`), which the .NET Framework accepts
    (section 5).
  - A library's assembly name must equal its file stem, and an application holds one assembly
    of a name: a managed `z.dll` cannot sit next to a native `z.dll`.
  - An imported variable whose declared type is larger than the exported size gets no warning,
    as ELF linkers give: link-info record v1 gives undefined data symbols no size (plan
    5.9.15).
  - Only `-shared` outputs are libraries: an EXE is never a library input, and only `-shared`
    outputs initialize in two phases.
  - That the CLR initializes a library before its first use at JIT time is observed
    behaviour: CoreCLR, the .NET Framework and crossgen2 (ReadyToRun) agree, and ECMA-335
    promises module initializers only "at, or sometime before, first access". Mono, NativeAOT
    and the interpreter were not tested.
- **Tests.** The 15 `shared-*.test` of `lld/test/MSIL` build libraries from objects of `llc
  -filetype=obj` and read them with `llvm-cil-dump`: the layout (`shared-layout`), export
  selection (`shared-export-selection`), the symbol table's golden bytes and printed lines
  (`shared-symbol-table`), both initializers and an EXE's one (`shared-two-phase`), a library's `'<msil>Data'` class
  with spill classes and a native data import (`shared-data-class`, which since FX-1 also pins
  the touch of a library whose fields spill and which has a phase 1, and its absence
  otherwise), MemberRefs,
  the accessor rewrite and cross-assembly relocations (`shared-import`), the identity checks
  on images that `Inputs/shared/gen.py` patches, a table without an export class among them
  (`shared-checks`), `-z defs` (`shared-zdefs`),
  signatures (`shared-signature`), duplicates and a library named like the output
  (`shared-duplicates`), interface libraries and a
  cyclic pair (`shared-interface`), `-l` (`shared-lsearch`), LTO (`shared-lto`), a library's
  AssemblyRefs against M21's fake pack (`shared-assemblyref`) and 1,000 exports
  (`shared-size`), each also with `LLD_IN_TEST=2`; `options.test` and
  `bcl-reference-option.test` pin the new options and built-in entries where M14's and M21's
  retired errors were (`options.test` also a link of libraries alone without `--target`). `clang/test/Driver/msil-shared.c` pins the driver and
  `CLISymbolTableTest` (19 tests) the INTERFACE flag and the ABI descriptors; since M23
  `shared-symbol-table.test`, `shared-interface.test` and `shared-zdefs.test` pin the exact
  printed lines (`Function ABI 'mk' SRET size=12 align=4`, ` flags=INTERFACE`) and option
  error (`msil-ld: error: --interface-only requires -shared`). The 14 tests of
  `msil/test/M2/04-shared/` (`lib-and-prog`, recon E7: calls, data, both relocation kinds,
  identity both ways, the library's constructor before `main` and a program function called by
  the library; `framework-identity`; `cycle-pair` and `cycle-three`, through interfaces;
  `init-order`, recon E4c, an unused library's initializer included; `c-state`;
  `archive-in-two-libs`, a copy of the same code in each library; `missing-library` and
  `missing-member`; `csharp-consumer`; `lib-det`, two builds byte for byte, libraries
  included; `roundtrip-library`, ildasm and ilasm keep the attribute and a program links
  against the copy, in the `roundtrip` leg and M22's gate (`msil_roundtrip=1`); `lsearch-managed`; and, since M23, `struct-abi`, a 40-byte struct returned through `sret` and passed by value across the assembly boundary and a K&R call that promotes a `float` to `double`) and the library rows of the matrix above run at `-O0`
  and `-O2` on .NET 8 (tiered and optimizing JIT), .NET 10, the .NET Framework 4.8 and WSL .NET
  10 and .NET 8, and bound to the .NET 8 pack on .NET 8 and .NET 10, against native builds of the same sources: DLLs with
  import libraries on Windows, ELF shared objects linked with `-Bsymbolic` and found through
  `-rpath $ORIGIN` for the E7 oracle. The harness builds the libraries from `%{msil_shlibs}`
  and verifies them with the program (msil/test/README.md); the tests that set it are
  UNSUPPORTED under `msil_pipeline=lto` with `msil_link_output=il`, because a library has no
  `--lto-emit-asm` text.

### Rust bitcode (M22)

An experiment of 2026-10-26 retargeted the bitcode of rustc 1.99 to the MSIL triples: `core`,
`alloc` and 13 crates.io crates, and `std` with stand-ins, ran on the .NET Framework 4.8, .NET 8
and WSL. It found four defects, which M22 fixed:

- **Code models under LTO.** rustc's bitcode for `x86_64-unknown-none` carries the module flag
  `"Code Model"` = kernel, which stopped `msil-ld`'s LTO with `LLVM ERROR: Target does not
  support the kernel CodeModel` and a stack dump, while llc and `clang -c` compiled the same
  module. The MSIL target has no code models (D8), so LTO now always configures the small one
  and links such bitcode (kernel or large code model) without a diagnostic, on the MSIL
  triples and as stock bitcode (`lto-code-model.test`).
- **Comment-only `asm` barriers** in LLVM IR count as empty ("C and LLVM IR" above;
  `asm-comment-barrier.ll`).
- **Native object files.** `msil-ld` stopped with `unknown file type: <path>` on a native
  object file on the command line, such as the empty `symbols.o` that rustc passes under
  `-Clinker-plugin-lto`. A COFF (Windows triples) or ELF (Linux triples) object is now read
  like a member of a native archive: a definition that nothing references is skipped
  (`--verbose`: `native object <file>: its definitions are machine code, which MSIL cannot
  link; a reference to one of them is an error`), a referenced one stays `symbol '<s>' is
  defined only in native object code (<file>); MSIL cannot link machine code`, also when a
  native library or a library assembly defines the same name, before or after the object (a
  native linker always links an object that the command line names, so no library binds the
  name instead), an oldnames-style alias object (`strdup` as a weak alias of `_strdup`) binds
  through its alias as it does inside `oldnames.lib`, and a file of a format that `msil-ld`
  recognizes but cannot link names it (`unknown file type: <file> (WebAssembly object)`)
  (`native-object-inputs.test`). A `/alternatename:<from>=<to>` linker option (Windows
  triples) does not redirect `<from>` when such an object defines it, and since M23 neither
  when a member of a native archive defines it in machine code, which lld-link extracts before
  it applies `/alternatename`: the reference stays `symbol '<from>' is defined only in native
  object code (<lib>(<member>)); MSIL cannot link machine code`, as without the option, in the
  object link, the LTO image and `--lto-emit-asm` alike (`native-alternatename.test`; in M22 the
  archive case redirected silently).
- **Constructor arguments.** glibc calls every `.init_array` entry as `void (int argc, char
  **argv, char **envp)`, and Rust std's `ARGV_INIT_ARRAY` reads its arguments that way. On the
  Linux triples a constructor (`__attribute__((constructor))`, `llvm.global_ctors` or an
  `.init_array` slot) whose parameters are those or a prefix of them gets the `argc` and `argv`
  that `'<msil>Main'` passes to `main` (built once, before the first such constructor) and, for
  `envp`, the process environment: the program's own import of libc's `environ`, else a data
  import of `environ` that `msil-ld` adds from the first native library that defines it
  (`global constructor '<c>' takes envp, but no native library of the link defines 'environ'`
  when none does). `clang -S`, llc and `--lto-emit-asm` text agree; they import `environ` from
  the C library (`libc.so.6`, on musl `libc.so`) through `dlopen` and `dlsym`. Link-info record
  v1 is unchanged: the number of arguments comes from the method's signature. Destructors and
  the Windows triples' `.CRT$XC*` entries take no arguments, and any other parameter list
  stays `global constructor '<c>' takes arguments, which MSIL does not pass`
  (`obj-ctors-args.test`, `obj-ctors-main-args.test`, `08-semantics/initarray-args`).

What runs (the recipe is in GettingStarted.md section 3, "Rust bitcode"): with `-C lto=fat`
rustc writes the bitcode of the whole crate graph, `core` and `alloc` included, which links like stock-clang
bitcode for the native triple. `core`, `alloc` and `no_std` crates such as serde_json,
hashbrown, miniz_oxide, sha2, crc32fast and libm ran, verified, with the native build's output,
through objects and through LTO, on both x86_64 triples. What needs phase 3: atomics (`Arc`,
hashbrown's default hasher), thread-local storage, calls of native variadic functions (`open64`,
`fcntl` and `syscall` in `std` on Linux), functions passed to native code (signal handlers), and
MSVC's `__fastfail` asm; architecture intrinsics (x86 SIMD paths, the `pause` of
`core::hint::spin_loop`) are errors until phase 4. `std` ran only with IR rewrites standing in
for the phase 3 items (single-threaded thread-locals, fixed-arity imports of the variadic
functions, and the like): printing, `Vec`, `HashMap`, the program's arguments and file reads
worked, threads did not. Phase 3 is what lets `std`, `Arc` and threads run without stand-ins.
With `-Clinker-plugin-lto` and no rustc LTO, the prebuilt `core` and `alloc` of the toolchain
are native code, which `msil-ld` reports as machine code.

### The Phase 2 exit (M23)

M23 changed the tests, the gate and CI more than the compiler (section 1 has the results):

- **Objects by default.** With no `--param msil_pipeline`, lit builds `%{msil_c}`,
  `%{msil_ll}` and `%{msil_prog}` through CIL objects and `msil-ld`'s image (`msil_pipeline=obj`,
  `msil_link_output=pe`); `asm` (`-S` or llc text and ilasm) is the `asm-oracle`, `modern-ilasm`
  and `wsl-ilasm` legs, and the reference side of O3 and O4. On a tree without `msil-ld` or the
  tree's `llvm-ar` the default only makes the execution tests UNSUPPORTED, with a note; an
  explicit `obj` or `lto`, and `msil_require_link=1`, make it a configuration error.
- **One build, several runtimes.** `--param msil_also_run=<major>[+tc0][,...]` repeats jitall
  and the run of every composite's verified image on each further .NET runtime (`+tc0` with
  `DOTNET_TieredCompilation=0`) against the same expected file, so the old `net10`, `net8-tc0`
  and `wsl-net10-tc0` legs became entries of `net8` (`10,8+tc0`) and `wsl-net10` (`8,10+tc0`).
  A test with explicit RUN lines REDEFINEs `%{msil_also_run_image}` to its image and appends
  `%{msil_also_run_check}` after its main FileCheck: one jitall, one run and one
  `FileCheck --match-full-lines` per entry, nothing without the parameter. The three trap tests of
  `msil/test/M1` use it in place of their own `DOTNET_TieredCompilation=0` and .NET 10 runs,
  so they follow each leg's folded runtimes.
- **The exit corpus** (`msil/utils/corpus/`): `manifest.json` pins ten entries,
  `fetch.py` fetches only over https, checks every hash before it extracts, extracts safely,
  refuses a cache inside the repository and writes a stamp that lit reads (parameters
  `msil_corpus_dir`, `msil_require_corpus` and `msil_corpus_skip`, features `msil-corpus` and
  `msil-corpus-<name>`). `msil/test/Programs/` holds the nine programs, their `det` tests and
  the c-testsuite format; `%{msil_copts}` gives a test's compile flags to both builds of
  `%{msil_prog}` and `%{msil_det}` and to every build of `%{msil_c}` on every pipeline (never
  to `%{msil_ll}`), and `%{msil_expect}` names another expected file.
- **Determinism manifests.** `msil/utils/ci/det-manifest.py build` compiles every C file of
  `msil/test/M1` with `clang -c` for both x86_64 MSIL triples at `-O0` and `-O2` from relative
  paths, archives each set with `llvm-ar`, and writes the sorted SHA-256 of every object and
  archive; `compare` fails on any difference. The gate compares two work directories of one
  host, the CI the two hosts.
- **Compiler and linker changes of the fix loop**, each with its tests: the warning about a
  `.exe` bound to .NET's core library ("Reference assemblies and the base class library"
  above), a null function in `llvm.global_ctors` ending the constructor list on every path
  ("CIL object links and the image"), `/alternatename` over machine code in a native archive
  ("Rust bitcode"), and the data model of a library checked against LTO's objects
  ("Libraries and assembly-to-assembly linking"). Outputs that none of them concerns are byte
  for byte M22's. M23 also pinned exact texts that M22's tests matched loosely, and added
  tests for constructors that take `argc`, `argv` and `envp` in whole-program text
  (`ctor-envp-text.ll`, glibc and musl), comment-only asm templates of line and block comments
  (`asm-comment-barrier.ll`) and structs across an assembly boundary (`04-shared/struct-abi`).

### Phase 3 foundations (M24)

M24, the first milestone of Phase 3 (plan section 6, M24), makes `msil-ld` refuse the native
bindings that later milestones replace, adds the trailer definitions they build on, fixes four
defects that Phase 2 left, and gives the tests and gates what Phase 3 needs:

- **Names that never bind to a native library** (plan 5.14.2). `msil-ld` resolves a name from
  the objects, then the archive members, then the lazy input `<trailer>` (below), then the
  native libraries, and it skips the native libraries for four classes of names, whichever
  library exports them (the predicates `isCompilerRuntimeName`, `isAtomicLibraryName`,
  `isSetjmpFamilyName` and `mayBindNatively` of `lld/MSIL/NativeLibraries.h`):
  - N1, the compiler-runtime helpers: the `__` names of LLVM's runtime library calls for the
    code-generation triple (`__floattidf`, `__fixdfti`, `__divti3`, `__extendhfsf2`,
    `__truncsfbf2`, the `__sync_*` functions, ...; in M24 not the `_Complex` helpers `__muldc3`
    and its kin, which clang calls itself and which bound like any other name until M25 made
    them N1 names too), less `__atomic_*` and the C library's own entry points among them
    (`__chkstk`, `__memcpy_chk`, `__memmove_chk`, `__memset_chk`, `__security_check_cookie`,
    `__security_cookie`, `__stack_chk_fail`, `__stack_chk_guard` and every `*_finite` name),
    which keep binding natively. Until M24 a link for a Linux triple could bind such a helper to
    the native `libgcc_s.so.1`; now it is `undefined symbol: <name>` with the line `>>> a
    compiler runtime helper: link the toolchain's helper archive clang_rt.builtins`; M25 builds
    that archive and gives the line a second form ("The helper archive (M25)" below).
  - N2, `__atomic_*` (libatomic's interface): on the Linux triples they bind to
    `libatomic.so.1` when the link names it (`-latomic`, as a native build does), and without
    it the line is `>>> an atomic operation: link with -latomic, as a native build does`; on
    the Windows triples they never bind natively: `>>> an atomic operation (libatomic's
    interface)`.
  - N3, the toolchain's own helpers (`__msil_*`): never from a native library or another
    assembly; `>>> a toolchain helper: link the toolchain's helper archive clang_rt.builtins;
    if it is linked, the object needs a newer toolchain`.
  - N4, the `setjmp` family (`__longjmp_chk`, `__sigsetjmp`, `_longjmp`, `_setjmp`,
    `_setjmp3`, `_setjmpex`, `longjmp`, `setjmp`, `siglongjmp`, `sigsetjmp`): an error once per
    referencing file and name, `<file>: '<name>' cannot be bound to a native library: setjmp
    and longjmp are lowered by the compiler` (under LTO `<file>` is the bitcode file); only a
    definition in an object resolves it. Until M24 the Linux object pipeline bound these names
    to `libc.so.6` without a word, and such programs ran by accident (section 3). Since M27 the
    compiler lowers every call and use of the family, so only an object built without the
    lowering, or a data reference to such a name, meets this error, and `--lto-emit-asm`
    neither binds nor reports a function of the family ("setjmp and longjmp (M27)" below).

  Each class line follows the `undefined symbol: <name>` line and comes before the `>>>
  referenced by` lines, once per symbol. A call of an N1, N2 or N3 name, or of a trailer
  definition, whose signature differs from the definition's gets no adapter and no warning but
  the error `function signature mismatch: <name> (a toolchain or compiler runtime helper)`, with
  `>>> defined as <signature> in <file>` (`<trailer>` for a trailer definition) and `>>> called
  as <signature> in <file>` (`<output>.lto.o` for a call that LTO's code generation made; when
  the call and the definition are both bitcode, LTO's merged module reports both lines without
  a file, `lld/test/MSIL/helper-mismatch-lto.test`): the toolchain owns these functions, so a
  call of another shape is a toolchain defect.
- **The callback list** (plan 5.15.11) has 53 names, seven more than in M23 (`FlsAlloc` and the
  registration functions behind `atexit`, `at_quick_exit` and thread-exit destructors), and
  its error is now `native function '<name>' (<module>) takes a C function pointer; passing C
  functions to native code is not supported for MSIL yet` ("Native libraries and P/Invokes"
  above lists the names). A function address that reaches any other native function stays
  undiagnosed until M28 (the user's decision of 2026-10-29).
- **Trailer definitions** (plan 5.14.4). `llvm/include/llvm/CLI/TrailerDefs.def` lists the
  methods that an output defines when its code calls them. Its one row in M24 is the compiler
  barrier, `.method assembly static void '__msil_compiler_barrier'() cil managed noinlining`
  with `.maxstack 0` and `ret`, a method of `<Module>`. Whole-program text (`clang -S`, llc,
  `msil-ld --lto-emit-asm`) defines it once, after every other method, when the module calls
  it. A CIL object instead has an UNDEFINED FUNCTION symbol and calls
  `[msil.extern]'<msil>Symbols'::'__msil_compiler_barrier'()`, and `msil-ld` defines the method
  from its lazy input `<trailer>`, which it searches after the archives and before the native
  libraries, also for the references that LTO's code generation makes. A definition in an
  object or an archive member wins and a native export loses; the method is never exported
  (with `-shared` it stays in `<Module>`), and the map file, `--trace-symbol` (`<trailer>:
  definition of __msil_compiler_barrier`) and `--why-extract` name `<trailer>`. A module or a
  link that calls no trailer definition gets the output it got before M24. In whole-program
  text (`clang -S`, llc, `msil-ld --lto-emit-asm`) a function of that name with another type is
  an error: a definition of another type is `library call '__msil_compiler_barrier' does not
  match the type of the function of that name in this module` in each function with a barrier,
  a call of a declaration of another type is the same error in the calling function, and a
  declaration of another type whose address is taken is the module's error `function '<name>'
  is declared as <declared IL signature> but the toolchain defines it as <trailer signature>`,
  for example `function '__msil_compiler_barrier' is declared as int32(int32) but the toolchain
  defines it as void()`. In a link that `msil-ld` writes as an image (from CIL objects, archive
  members or the objects that LTO writes), its call-site check reports a call whose type
  differs from the definition's as the `function signature mismatch` error above, with `>>>
  defined as void() in <trailer>` (or the signature and file of an object's definition of
  another type), and a declaration whose address is only taken is not checked, as for any
  function. The backend's text writer of the trailer moved into `MSILTrailerTextSink.{h,cpp}`
  without changing its output.
- **The compiler barrier** (D36 as M24 amends it). Every single-thread fence, every
  `atomic_signal_fence` and every empty `asm` barrier, with or without operands, is a call of
  `__msil_compiler_barrier`; Phase 1's `// MEMBARRIER` comment and its pseudo-instruction are
  gone. The JIT does not inline a `noinlining` method, so it keeps the plain load of a spin
  loop inside the loop: `msil/test/M3/08-atomics/barrier-spin.test` spins on a plain `int`
  behind each kind of barrier until a C# thread sets it, and both loops end after about 300 ms,
  where the tools before M24 spun until the test's limit on .NET Framework 4.8, .NET 8 without
  tiering, .NET 10 and WSL .NET 10. System fences keep `Interlocked.MemoryBarrier()`.
- **`__bf16` in signatures.** A scalar `__bf16` parameter or result is its 16-bit pattern in an
  `int32`, as a `_Float16` is, so passing, returning, loading and storing one needs no helper at
  any level; until M24 it crossed calls as a `float32`, so even a pass-through at `-O0` named a
  compiler-rt helper. A `<N x bfloat>` vector crosses calls as N `int32` lanes holding the bit
  patterns, as a vector of `_Float16` does, with no helper (`<1 x bfloat>` included). The
  extension to `float` is inline (`ldc.i4.s 16; shl`, stored to a frame slot and read back with
  `ldind.r4`; `conv.r8` for `double`). The rounding conversions from `float` and `double` still
  call `__truncsfbf2` and `__truncdfbf2` (from M25 the helper archive's). From M25, after
  `__truncsfbf2` the code sets bf16's quiet bit (0x0040) when the operand is a NaN, so every
  result equals native x86-64 and AArch64 code; the helper alone keeps a signaling NaN whose low
  16 bits are zero (`7fa00000` gives `7fa0`, natively `7fe0`). `__truncdfbf2`'s result is used
  as it is. A P/Invoke cannot pass a `__bf16` (an object marks such a signature
  NATIVE_INCOMPATIBLE).
- **Strict conversions of wide integers.** The constrained `sitofp`, `uitofp`, `fptosi` and
  `fptoui` between floating point and integers wider than 64 bits, scalar or vector, which
  `-ffp-model=strict` and `#pragma STDC FENV_ACCESS ON` produce, become their plain forms before
  anything else runs (`MSIL::relaxStrictInt128Conversions`), because CIL has one rounding mode
  and no floating-point exceptions; they compile in every mode to the IL of the plain forms. A
  `_Float16` source still needs `__extendhfsf2` (from M25 the helper archive's).
  `msil/test/M1/02-fp/strict-i128.c` runs them against the native oracle.
- **`__int128` helper calls on Win64.** On the x86_64 Windows triples each `__int128` argument
  of a compiler-rt helper call goes by pointer to a 16-byte temporary, as X86 passes it and as
  compiler-rt's Win64 helpers take it (`float64(native int)` for `__floattidf`); the aarch64
  Windows triple keeps the two halves.
- **Unused inline copies in `-O0` LTO links.** An `-O0` LTO link of an executable compiles no
  unused copy of a header's inline function. LTO keeps the copies of the C library functions
  that its optimizer knows (the UCRT's `sprintf` and `vsprintf`) external, as `weak_odr`
  definitions; `msil-ld` makes such a copy discardable again when no regular object needs it,
  its name is not one that the code generator calls, and LTO compiles one module (no ThinLTO
  module, one partition), so MSILPrepareIR drops it with the other unused inline functions.
  Until M24 a `-O0` LTO link of a Windows-triple program that includes `<stdio.h>` failed with
  the variadic-definition error for `sprintf`; a program that calls `sprintf`, and a `-shared`
  LTO link, which keeps every copy it may export, keep that error until M26
  (`lld/test/MSIL/lto-o0-discardable.test`).
- **Hosted mode and `msil/test/M3`** (plan 5.17.3, 5.17.13). A test directory whose
  `lit.local.cfg` calls `config.msil_enable_hosted(config)` is hosted: its tests include the
  triple's real C library headers (glibc's from the sysroot of `make-glibc-sysroot.sh` on the
  Linux triple, the UCRT's on the Windows one) without `-ffreestanding`, call the C library
  functions that bind natively today, and are compared with a hosted native oracle that runs the
  C library's own start-up and exit code: on Windows a build against the DLL C runtime
  (`-fms-runtime-lib=dll`), for the Linux triple E7h (glibc's `crt1.o`, `crti.o` and `crtn.o`
  with `-lm -lc`, linked by lld into a PIE that runs in WSL). `msil/test/M3`, new in M24, holds
  the execution tests of Phase 3's features, one directory per area, all hosted: the seven tests
  of `10-hosted` (`puts`, `fputs`, the standard streams, `errno`, `getenv`, `time` and file
  I/O), `08-atomics/barrier-spin.test` and `03-helpers/bitint-abi.test`.
- **Gates, legs and CI** (plan 5.17.6-5.17.11, 5.17.17). `lit-legs.ps1` gained the `-Quick`
  legs of Phase 3's standard milestone gate (`net-core`, `p3-full`, `harness`, `wsl-p3` and
  `scale`), the WSL leg `ctest-wsl` (c-testsuite for the Linux triple), the tag `-Exit` for the
  legs that only the post-commit runs and the phase-exit gate run (none in M24), `-Describe`
  (every leg as JSON, which `check-matrix.py --legs` checks against `matrix.txt`) and `-Run`.
  `net8`, `lto`, `wsl-net10` and `lto-wsl` also run `msil/test/M3`, `lto-wsl` also the other
  directories of `msil/test/M2` that link programs, the `expected` legs check `-O0` and `-O2`,
  `ctest` runs on .NET 10 as well as .NET 8, and every lit leg passes `msil_require_hosted=1`.
  A lit run whose only failures are tool timeouts re-runs those tests once each, alone (at most
  three; `lit-retry.py`), and its row says so, unless lit reported an error (exit 2, such as a
  crashed worker) or did not run every test, which fails the row; `calibrate.py` measures the
  host's load at the start and the end of a milestone gate, whose budget is in minutes of a
  quiet host; and `gate-select.py` names the steps that a change needs. `run-m1-gate.ps1 -Exit`
  is the post-commit run of every Phase 3 milestone, with a `matrix-legs` row. CI's
  `MSIL_CORPUS_SKIP` is empty (R23), so CI fetches and runs CoreMark and c-testsuite too.
  Whether CI's two test jobs finish within their `timeout-minutes: 330` and whether
  `det-manifest.py compare` finds the Linux and Windows manifests equal stay unknown until the
  user reports a complete run (R24; the first dispatch, on 2026-10-29, stopped at the corpus
  cache step). Since M25 a third thing stays unknown until a dispatch (plan 5.17.17): whether
  the clang that the Linux job installs with apt ships compiler-rt's builtins, which that job's
  hosted native oracle now links. lit's `msil_linux_rtlib=auto` asks the tree's clang (the CI
  build compiles no native compiler-rt) and then the clang on `PATH` for the file that
  `-rtlib=compiler-rt -print-libgcc-file-name` names, and `lit-legs.sh`'s `net8` and `lto` legs
  run `msil/test/M3` under `msil_native_oracle=required`, so without the archive lit stops both
  legs with a configuration error, and the `expected` leg fails each hosted test of the Linux
  oracle. If the user's report shows it missing, the CI work package of the milestone after the
  report adds it to the job's setup step as a pre-approved install, never a skip.
  GettingStarted.md section 7 has the commands.
- **A cheaper harness** (plan 5.17.10). Each level of a composite runs its steps after the build
  in one Python process (`msil-steps.py`, whose consecutive WSL runs share one `wsl.exe`), lit
  keeps the results of its probes in a cache, `%{msil_limits}` carries the tools' limits, and
  the local runner runs programs on .NET 10 unless a leg names another runtime. The composites
  of `msil/test/M1/03-control` took 47.8 s instead of 76.9 s, those of `msil/test/M2/00-link`
  28.8 s instead of 47.7 s, and `M1/03-control` in WSL 51.7 s instead of 90.7 s on the
  development host, with every check kept. The harness also gained the loud composite
  `%{msil_prog_loud_<L>}` for programs that must fail loudly at run time (the status
  `[failfast]`), `%{msil_netfx_skip}` and `%{msil_expected_rule}` (msil/test/README.md).

Tests in the tree after M24, against the Phase 2 exit (section 1): `llvm/test/CodeGen/MSIL` 142
(134 llc tests, 7 MIR tests and `irsymtab-linker-options.ll`; new: `trailer-defs.ll`,
`bf16-signatures.ll` and `strict-i128.ll`), `clang/test/CodeGen/MSIL` 23 (new:
`bf16-signatures.c`), `lld/test/MSIL` 117 (new: `never-bind.test`, `helper-mismatch.test`,
`helper-mismatch-lto.test`, `trailer-defs.test`, `lto-o0-discardable.test` and
`strict-i128-lto.test`), `msil/test/M1` 144 (100 C programs, with `02-fp/strict-i128.c`),
`msil/test/M3` 9, `msil/test/harness` 138 (`legs/` 24 and 76 at the top level), and `CLITests`
with 22 suites and 440 tests (the new `CLITrailerDefsTest`; the gates' floors are 431 tests, 19
of `CLISymbolTableTest` and 5 of `CLITrailerDefsTest`); the other suites kept their counts.

### The helper archive (M25)

M25 (plan section 6, M25) builds compiler-rt's builtins for each MSIL triple as an archive of
CIL objects, the helper archive `clang_rt.builtins`, which the driver passes to `msil-ld` as a
native link passes compiler-rt. Programs that call compiler-runtime helpers now link through
objects and LTO and print native compiler-rt's results:

- **The archive** (plan 5.14.3 A1, A2). It is the per-target file
  `<resource-dir>/lib/<T>/clang_rt.builtins.lib` on the `*-windows-msvc-msil` triples and
  `<resource-dir>/lib/<T>/libclang_rt.builtins.a` on the others, with the resource directory
  that `clang -print-resource-dir` prints, in the shared build under
  `build/lib/clang/24/lib/<T>/`; `build-builtins.py` (below) writes, checks and removes only
  that file, and with `--out <dir>` it writes `<dir>/<T>/<that name>` instead. Once the file
  exists, `clang --target=<T> -rtlib=compiler-rt -print-libgcc-file-name` names it. While it
  does not, a resource directory that has the old layout's native compiler-rt, from a
  compiler-rt build with `LLVM_ENABLE_PER_TARGET_RUNTIME_DIR=OFF` (the default on Windows hosts,
  and the layout of LLVM's Windows releases), makes clang name that file instead
  (`<resource-dir>/lib/<os>/[lib]clang_rt.builtins-<arch>.<ext>`): the script never touches such
  a file, and when clang still names it after a build into the resource directory, which would
  shadow the archive, the script fails with a usage error that names it (the builds that this
  repository configures build no compiler-rt). compiler-rt is the MSIL toolchain's runtime
  library, and the driver passes the file that `-print-libgcc-file-name` names to `msil-ld`
  after the default libraries, right before `-o`, when it exists; `-nostdlib` and
  `-nodefaultlibs` drop it, `-nolibc` keeps it.
  `msil/utils/build/build-builtins.py` builds the archive: it compiles each source that
  `msil/lib/builtins/sources.txt` lists for the triple, from the repository root, with one fixed
  command, `clang --target=<T> -c -O2 -std=c11 -ffreestanding -fno-builtin -fvisibility=hidden
  -DCOMPILER_RT_HAS_FLOAT16 -Wno-c2y-extensions -I compiler-rt/lib/builtins`, plus
  `-fms-compatibility-version=19.33` on the windows-msvc triples (clang records the MSVC version
  it finds in such a triple, so a build inside a Visual Studio environment would differ from one
  outside it), into one member `<stem>.c.o` per source, and writes the archive with `llvm-ar
  rcsD` in the list's order, so two builds are byte-identical. compiler-rt's sources are not
  changed. By default the script builds the two triples that the gates run,
  `x86_64-pc-windows-msvc-msil` and `x86_64-unknown-linux-gnu-msil`; `--all` adds
  `x86_64-w64-windows-gnu-msil`, `x86_64-unknown-linux-musl-msil`,
  `aarch64-unknown-linux-gnu-msil` and `aarch64-pc-windows-msvc-msil`, which are compiled and
  archived but never run (D6).
- **Families and exclusions** (A3-A5). The archive holds compiler-rt's `GENERIC_SOURCES` and
  `BF16_SOURCES` less what MSIL cannot use: of their 137 `.c` files `sources.txt` lists 88 and
  names each of the other 49 in a line `# excluded <path>: <category>: <reason>`, and
  `build-builtins.py --check-list` checks after every upstream merge that every `.c` file of the
  two lists is one or the other. The members give the `_Float16` conversions (`__extendhfsf2`,
  `__truncsfhf2`, `__truncdfhf2`, ...), the `__bf16` conversions (`__extendbfsf2`,
  `__truncsfbf2`, `__truncdfbf2`), C `_Complex` multiplication and division with Annex G's
  infinities and NaNs (`__mulsc3`, `__muldc3`, `__divsc3`, `__divdc3`), `__builtin_powi`
  (`__powisf2`, `__powidf2`) and compiler-rt's 32- and 64-bit integer and soft-float helpers,
  which cost nothing unless a program references them. The exclusions, by category: 32 `int128`
  sources, compiler-rt's `*ti*` functions, which pass `__int128` (MSIL expands 128-bit integer
  operations inline, and Win64 would pass the argument by pointer, unlike a legalizer libcall);
  one `fp128` source (`trunctfbf2.c`) and one `x87` source (`truncxfbf2.c`), formats that MSIL
  does not have; 8 `hosted` sources, which need a C library header or an operating-system
  service (`emutls.c`, `enable_execute_stack.c`, `eprintf.c`, `clear_cache.c`,
  `gcc_personality_v0.c`, `trampoline_setup.c`, `os_version_check.c` and `apple_versioning.c`);
  and 7 `atomic` sources: `atomic.c`, which no helper archive ever holds, because by the user's
  decisions R4 and R5 the lock path of atomics is the platform's process-wide library
  (`libatomic.so.1` on the Linux triples and, from M30, a Windows shim over the MSVC STL's
  `msvcp140_atomic_wait.dll`; plan 5.14.3 A5 and 5.14.2 N-3) and no archive defines an
  `__atomic_*` name on a Linux triple, and the six Apple-only `atomic_flag_*` and fence sources.
  `int_util.c` includes `<stdlib.h>` on `_WIN32`, which a freestanding compile lacks, so it and
  the `-ftrapv` helpers that call its `__compilerrt_abort_impl` (`absv`, `addv`, `mulv`, `negv`
  and `subv` for `si` and `di`) are listed for the Linux triples only.
- **Members and privacy** (A7). Every member is compiled with `-fvisibility=hidden`, so a
  `-shared` output never exports one, and each output that needs a helper links its own copy:
  two assemblies never share a helper's state (`msil/test/M3/03-helpers/shared-private.test`).
  Members that define C library names (the `long double` forwarders below, such as `sqrtl` and
  `strtold`, on the triples that have them) are private in the same way: each assembly that uses
  one has its own copy, so `&sqrtl` differs from one assembly to the next, as between modules
  built with MSVC's static C runtime (`/MT`), whereas in a native Linux process every module
  uses the C library's one `sqrtl`.
  The archives have 77 members on the two windows-msvc triples (184,200 bytes on x86_64), 258 on
  the three Linux triples (the 88 compiler-rt objects and the 170 `long double` forwarders
  below; 583,472 bytes on x86_64 glibc) and 247 on x86_64 MinGW (77 and the 170 forwarders).
  Building the two default triples takes about 15 seconds with `--jobs 4` (M25's gate step).
- **The rebuild rule** (A2, A10). Next to each archive, `<archive>.stamp` holds the SHA-256 of
  the script, of the clang and llvm-ar binaries, of `sources.txt`, of every member's source and
  of every `.h` and `.inc` file beside them, and the command lines; `build-builtins.py` rebuilds
  a triple whose stamp differs and does nothing otherwise, and `--check` builds nothing and
  fails when an archive is missing or its stamp differs. Since clang and the backend shape every
  member, the archives are rebuilt after every build: `msil/utils/ci/build.ps1` and `build.sh`
  (the CI jobs and `run-m1-gate.ps1`) run the script after ninja as the row `builtins`, and a
  milestone gate's step G1 runs it after `msil-build.ps1 -Standard`, then `--check` and
  `--check-list`. A failed compile removes that triple's archive and stamp, so a link
  fails loudly instead of using a stale archive, and the link-info record's ABI version check
  catches an archive built before an ABI change (plan 5.8.9). The script takes the build
  directory's shared lock, as the test runs do, so it waits while `msil-build.ps1` builds there.
  A missing archive is a note of lit, never a feature: a test that calls a helper then fails to
  link with `msil-ld`'s line (below).
- **Native `long double` functions** (plan 5.10.10 and 5.10.14 as amended, R15). On the triples
  whose native `long double` is wider (`hasWideNativeLongDouble`: the Linux triples and x86_64
  MinGW) the archive also holds `msil/lib/builtins/msil_longdouble.c`, whose functions each sit
  under `#if MSIL_MEMBER(<name>)` and are compiled one per member, `msil_longdouble.<name>.c.o`,
  so that a member defines one function and references only its counterpart. It forwards 170 of
  the 174 names of `msil-ld`'s list to the `double` function: `sqrtl` calls `sqrt`, `strtold`
  calls `strtod`, `__finitel` calls `__finite`; `daddl`, `dsubl`, `dmull` and `ddivl` call
  glibc's `f32xaddf64`, `f32xsubf64`, `f32xmulf64` and `f32xdivf64` (a `double` from two
  `double`s, which `libm.so.6` exports from GLIBC_2.28, as it exports `daddl`), `dfmal` calls
  `fma` and `dsqrtl` `sqrt`, `nexttowardl` and `nexttoward` call `nextafter`, `nexttowardf`
  compares in `double`, and `pow10l` calls `exp10` (glibc exports `pow10` only to old
  binaries). The four `f32x` functions round once and set `errno` as native `daddl` does
  (C17 7.12.1; glibc's `math_errhandling` includes `MATH_ERRNO`): `ERANGE` on overflow, on
  underflow to zero and on division by zero, `EDOM` on an invalid operation such as infinity
  minus infinity, while one operation in `double` gives the same bits and never sets `errno`.
  These four forward on every triple the file is built for, as `faddl` forwards to `fadd`: musl
  and MinGW have neither `daddl` nor its counterpart, so there a call fails to link, naming the
  counterpart, as native code fails naming `daddl`.
  `msil/test/M3/03-helpers/longdouble-archive.test` checks the `errno` cases against E7h.
  `qecvt` and `qfcvt` return the static buffers of `ecvt` and `fcvt`, which glibc keeps apart from
  their own, so a `qecvt` call overwrites the string that an earlier `ecvt` call returned (and
  `qfcvt` that of `fcvt`), where natively both stay (items 8 and 9 of 'Silent states with the user's
  OK' below). On glibc, `qecvt`, `qfcvt`, `qgcvt`, `qecvt_r` and `qfcvt_r` give at most 17 digits,
  as their `double` counterparts do (for `qfcvt` and `qfcvt_r`, 17 after the point, so a value below
  about 1e-17 gets none), where native glibc gives up to 21 digits of the same value on x86_64 and
  up to 36 on aarch64 (aarch64 by Claude's reading of glibc's code); `qecvt` and `qecvt_r` give the
  digits of `ecvt` and `ecvt_r`, which scale the value in `double` (Claude's reading of glibc's
  code), and so differ from native's within those 17 too, from 15 digits on for values like k/7000
  and at the tie digit for decimals like 0.15 (`qecvt(0.15, 1)` gives 2, native 1); and `qfcvt` and
  `qfcvt_r` with a negative count round an exact tie to even, where native rounds it up
  (`qfcvt(25, -1)` gives 20, native 30), and near such a tie can round the wrong way where native
  rounds right (`qfcvt(4.35 * 100, -1)` gives 440, native 430; Claude's runs). On musl, whose C
  library has none of the five, `ecvt` gives at most 16 digits, 15 when 17 or more are asked, and
  `gcvt` has no such limit (Claude's reading of musl's code, not run); on MinGW, the C runtime's
  `ecvt` and `fcvt` give 17 significant digits, then zeros, with msvcrt.dll, or the exact digits
  with the UCRT, and each C runtime breaks exact ties its own way: in Claude's runs, msvcrt.dll
  rounded the exact ties at the 17th digit down and `qecvt(25, 1)` up, to 3, and the UCRT rounded
  each exact tie up; there `qecvt`, `qfcvt` and `qgcvt` give those digits. These digits are silent
  with the user's OK (item 10 below), except the exact ties on MinGW, which that OK does not cover;
  nor does it cover the other faults of musl's and MinGW's own functions that ours pass on, wrong
  digits and buffer overruns among them (Claude's reading and runs). Those, the exact ties included,
  are silent with the user's OK until FX-9 drops the five on musl and MinGW (item 13 below). Archive
  members resolve before the native libraries, whatever the order of `-lm` and the archive on the
  command line, so the native function is never bound. A forwarder whose counterpart MSIL cannot
  call yet (`cexpl` and the other complex functions that return a structure) links to that
  counterpart's own error. `fromfpl`, `fromfpxl`, `ufromfpl` and `ufromfpxl` have no forwarder,
  because C23 changed the result type of `fromfp` and its kin and glibc 2.43 exports both forms;
  they, the `_Float64x` and `_Float128` functions, and every name of the list in a link without the
  archive, are the permanent error `native function '<f>' (<module>) takes or returns a native 'long
  double', which is not supported for MSIL; the helper archive clang_rt.builtins forwards the 'long
  double' functions that have a 'double' counterpart` ("Native libraries and P/Invokes (M15)"
  above). windows-msvc binds as before. `msil/test/M3/03-helpers/longdouble-coverage.test` checks
  that every name of the list has a forwarder or stays this error.
- **Predefines** (plan section 10 item 9, R12). The Linux MSIL triples define `__ELF__`, as
  their native object format is ELF (compiler-rt's `int_lib.h` needs it for its aliases), and
  the Windows triples do not. Every MSIL triple caps `MaxAtomicInlineWidth` at 64 bits and keeps
  the native `MaxAtomicPromoteWidth`, so `_Atomic` layouts do not change:
  `__atomic_always_lock_free(16, 0)` is false, and a 16-byte `_Atomic` load, store or lock-free
  query calls `__atomic_load`, `__atomic_store` or `__atomic_is_lock_free(16, ...)` (MSIL's
  16-byte atomics take the lock path), while the lock-free macros of the types up to 8 bytes
  stay 2. `__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16`, which the native AArch64 target always defines
  and the x86-64 one with `cx16` (`-mcx16`, `-march=x86-64-v2`), is undefined after the native
  predefines, `__MSIL__` and `__ELF__`; a `-D` on the command line still wins
  (`clang/test/Preprocessor/init-msil.c`, `clang/test/CodeGen/MSIL/atomic-lock-free.c`).
- **Runtime helpers in text output** (plan 5.10.13 as amended, A9). `clang -S` and llc link
  nothing, so D14's frozen import table stays, and a call of a compiler-runtime helper (a `__`
  name of LLVM's runtime library calls other than `__atomic_*` and the C library's entry points
  among them, below, or one of the ten `_Complex` helpers that clang calls by name, `__mulhc3`,
  `__mulsc3`, `__muldc3`, `__mulxc3`, `__multc3`, `__divhc3`, `__divsc3`, `__divdc3`, `__divxc3`
  and `__divtc3`) or of a toolchain helper that only the archive defines (an `__msil_` name with
  no trailer definition) is the error `runtime helper '<name>' needs the helper archive
  clang_rt.builtins, which only msil-ld links`, in standalone and linked text alike; an
  `__atomic_*` call is `runtime helper '<name>' is an atomic operation that only msil-ld links`.
  clang calls `__mulhc3` and `__divhc3` for `_Float16 _Complex` products and quotients when it
  does not promote half arithmetic to `float` (on the aarch64 triples, and on the x86_64 ones
  with `-fexcess-precision=16`); no archive defines them, as none defines the x87 and binary128
  helpers (`__mulxc3`, `__divxc3`, `__multc3` and `__divtc3`), and `msil-ld` never binds them to
  a native library (`libgcc_s.so.1` exports both), so a program that calls one fails to link
  with `msil-ld`'s undefined-symbol report (below). `msil-ld --lto-emit-asm` resolves the
  bitcode's own references before code generation, as an image link does, so it gives the two
  texts only for the calls that code generation creates after LTO (the `_Float16` and `__bf16`
  conversions, `__builtin_powi`'s `__powidf2`, the atomics). A helper that the program itself
  calls, such as the `__muldc3` of a complex product, is resolved first: with the archive on the
  link line (the driver passes it whenever it exists) `msil-ld` extracts the member, a CIL
  object, and stops with `msil-ld: error: <archive>(<member>): --lto-emit-asm cannot link CIL
  objects; link without --lto-emit-asm`, and without the archive the helper gets N1's
  undefined-symbol report. Either way there is no text: compile with `-c` and link with clang.
  MSIL expands `__int128` division and remainder and the conversions between floating point
  and `__int128` inline before instruction selection, so only llc options leave them to a
  helper. The `__int128` nodes that the backend's type legalization reports (an `__int128`
  division or remainder under `-expand-div-rem-bits=128`, a conversion from floating point to
  `__int128` under `-expand-fp-convert-bits=128`) are `runtime helper '<name>' is not supported
  for MSIL: the helper archive clang_rt.builtins has no 128-bit integer helpers` (`__divti3`,
  `__fixdfti`, ...) in every output mode, objects included. In standalone and linked text the
  same text also reports a library call, or a declared and called function, whose name is a
  compiler-runtime helper of compiler-rt's `ti` (`__int128`) mode, which no archive defines
  (`__floattidf`, `__floatuntisf`, `__divti3`, `__multi3`, ...): a conversion from `__int128`
  to floating point under `-expand-fp-convert-bits=128` is such a library call, and a module
  may declare and call one by name. In a CIL object such a call is an undefined symbol, which
  `msil-ld` reports with N1's line (`>>> a compiler runtime helper: link the toolchain's helper
  archive clang_rt.builtins`, or, when the archive takes part, `>>> a compiler runtime helper
  that the toolchain's helper archive clang_rt.builtins does not define`; below). Every `is not
  available for MSIL yet (phase 3)` helper text is gone. No other `__` name changes its text: as
  undefined functions, the C library's entry points that the runtime library call sets list too,
  `__memcpy_chk`, `__memmove_chk`, `__memset_chk`, `__stack_chk_fail`, `__stack_chk_guard`,
  `__chkstk`, `__security_check_cookie`, `__security_cookie` and glibc's `__<function>_finite`
  names, which `msil-ld` binds natively ("Phase 3 foundations (M24)" above), and `__start_x` are
  D14's error in standalone text and `undefined function '<name>' was not resolved by msil-ld`
  in linked text.
  A CIL object lists each helper as an undefined function symbol for `msil-ld`, as before.
  `llvm.clear_cache` (`__builtin___clear_cache`) lowers to nothing, as on x86: a CIL program
  writes no machine code, and the runtime keeps the code it compiles coherent
  (`llvm/test/CodeGen/MSIL/clear-cache.ll`).
- **`msil-ld`'s report** (plan 5.14.2 as M25 extends it). While an input archive named
  `clang_rt.builtins.lib` or `libclang_rt.builtins.a` takes part in the link, whether or not a
  member of it is extracted, a compiler-runtime helper that stays undefined gets the line `>>> a
  compiler runtime helper that the toolchain's helper archive clang_rt.builtins does not define`
  (a `*ti*` helper that a program calls by name, say) instead of M24's `>>> a compiler runtime
  helper: link the toolchain's helper archive clang_rt.builtins`, which an archive of another
  name keeps. The first form also appears when the program itself defines every name that the
  archive's CIL members define, since then no member is extracted and none stays lazy, and
  `msil-ld` keeps no trace of the archive. The ten `_Complex` helpers are compiler-runtime names now: they never bind to a
  native library (until M25 they bound like any other name, to `libgcc_s.so.1` for one when the
  link named it), and a call whose signature differs from the definition's is `function
  signature mismatch: <name> (a toolchain or compiler runtime helper)`, never an adapter
  (`lld/test/MSIL/helper-report.test`); `__mulhc3` and `__divhc3`, which no archive defines,
  get the "does not define" line whenever the archive takes part. `__atomic_*` names and the
  toolchain helpers keep M24's lines.
- **Follow-ups of M24.** In an LTO link a program's bitcode definition of a trailer definition's
  name (`__msil_compiler_barrier`) stays visible to the code generator's calls, so it wins over
  `<trailer>` in the image and in `--lto-emit-asm` text, as an object's or archive member's
  definition does; until M25 the image link failed with `undefined symbol:
  __msil_compiler_barrier` and the text printed the trailer's empty method
  (`lld/test/MSIL/trailer-defs.test`). `update-expected.py` reports a path on its command line
  that does not exist, `update-expected.py: error: <path>: no such file or directory`, with
  status 2, before it builds or writes anything (until M25 a missing `.test` path was a `skip`
  line with status 0).
- **The tests' native compiler-rt** (plan 5.17.2, 5.17.3; R19). A hosted test that calls a
  helper compares with native code that gets compiler-rt's results too: on Windows the hosted
  oracle links Visual Studio's compiler-rt builtins, as before, and the Linux triple's E7h now
  links `-lm <archive> -lc`, where the archive is native compiler-rt's
  `libclang_rt.builtins-x86_64.a` (lit's `--param msil_linux_rtlib=auto|none|PATH`, feature
  `msil-linux-rtlib`, `msil-prog.py --linux-rtlib`); E7 keeps `libgcc_s.so.1`, which agrees with
  compiler-rt on the integer helpers that `msil/test/M1` uses. `auto` is, on Windows,
  `usr/lib/x86_64-linux-gnu/libclang_rt.builtins-x86_64.a` in the Linux sysroot, which
  `make-linux-sysroot.py --builtins` writes with `build-builtins.py --native-oracle` (165
  members, 203,120 bytes: the listed compiler-rt sources plus the `int128`, `fp128` and `x87`
  ones and compiler-rt's TF, x87 and x86_64 lists, never a hosted or atomic source, for native
  `x86_64-unknown-linux-gnu`; E7h has no libgcc), and on a Linux host the file that `clang
  -rtlib=compiler-rt -print-libgcc-file-name` names for the native triple, asking the tree's
  clang and then the clang on `PATH`. Without it a hosted directory of the Linux triple loses
  its native oracle with a note, or is a configuration error under
  `msil_native_oracle=required`. `det-manifest.py build` also builds and lists the archives of
  both default triples (`<sha256>  <triple>/builtins/<archive>`), so the determinism row and the
  CI's cross-host comparison cover them; the archives are freestanding, so their bytes do not
  depend on the host's headers. `equiv-allowed.txt` skips O4, one line per test, for the
  `msil/test/M3/03-helpers/` programs that call helper-archive functions, which have no
  `--lto-emit-asm` text (above): `bf16-hashes`, `complex-matrix`, `f16-hashes`, `helpers`,
  `longdouble-archive` and `shared-private` on every triple, `powi` and `longdouble` on
  `x86_64-unknown-linux-gnu-msil` only, since on windows-msvc they call the UCRT, as native code
  does. `bitint-abi`, which calls no helper, keeps O4, and no line skips O3 or O6, which run
  only for `%{msil_c}` and `%{msil_ll}` (section 4).
- **Tests.** `msil/test/M3/03-helpers` gained ten tests: `helpers` (Annex G complex products and
  quotients, `_Float16` arithmetic and rounding, `__bf16`, `_Float16` <-> `__int128`,
  `__builtin_powi` and `__int128` `__builtin_mul_overflow`), `f16-hashes` and `bf16-hashes` (the
  conversions on every `_Float16` or `__bf16` value, on rounding boundaries and on named cases,
  as hashes), `complex-matrix` (`__muldc3`, `__divdc3`, `__mulsc3` and `__divsc3` on named cases
  and on a 14^4 matrix of special operands), `powi` (through `__powidf2` and `__powisf2` on the
  Linux triple, through the UCRT's `pow` and `powf` on windows-msvc, as native code calls them),
  `longdouble` (the forwarders against native `long double` code, printed as `double` bits),
  `longdouble-archive` (on the Linux triple `sqrtl`, `strtold`, `nexttoward`, `daddl`, `dsubl`,
  `dmull` and `ddivl` are methods of the image that call `sqrt`, `strtod`, `nextafter` and the
  four `f32x` functions, and the last four set `errno` as native code does, against E7h's
  transcript), `longdouble-coverage` (every name of `msil-ld`'s list is forwarded
  or named as not forwarded), `archive-contents` (the archive at the driver's path holds A4's
  minimum and nothing that A5 keeps out) and `shared-private` (A7). The programs among them run
  against the hosted native oracles, and not with `msil_link_output=il`, which assembles the
  `--lto-emit-asm` text that they do not have (`UNSUPPORTED: msil-link-output=il`), except
  `powi` and `longdouble` on windows-msvc, where they call no helper (`UNSUPPORTED:
  msil-link-output=il && msil-triple-linux`).
  `llvm/test/CodeGen/MSIL/helper-archive-errors.ll` pins the three texts, `clear-cache.ll` the
  empty `llvm.clear_cache` and `bf16-signatures.ll` the quiet bit after `__truncsfbf2` in
  object IL; `clang/test/Driver/msil-link.c` pins the archive's place on the link line and
  `-print-libgcc-file-name`; `lld/test/MSIL/helper-report.test` pins the report; and the
  harness gained `linux-rtlib.test` (with lit's notes on the helper archive, and a FAIL with
  N1's line, never UNSUPPORTED, when the archive is missing), `build-builtins.test`, and
  `legs/ci-build-builtins.test` and `legs/ci-build-builtins-sh.test` for the `builtins` row
  of `msil/utils/ci/build.ps1` and `build.sh`.

Tests in the tree after M25: `llvm/test/CodeGen/MSIL` 144 (136 llc tests, 7 MIR tests and
`irsymtab-linker-options.ll`; new: `helper-archive-errors.ll` and `clear-cache.ll`),
`clang/test/CodeGen/MSIL` 24 (new: `atomic-lock-free.c`), `lld/test/MSIL` 118 (new:
`helper-report.test`), `msil/test/M1` 144, `msil/test/M3` 19 (11 in `03-helpers`),
`msil/test/harness` 142 (78 at the top level, `prog/` 16, `legs/` 26, `pipeline/` 6,
`pipeline-obj/` 5 and `equiv/` 11; new: `linux-rtlib.test`, `build-builtins.test`,
`legs/ci-build-builtins.test` and `legs/ci-build-builtins-sh.test`), and `CLITests` with
M24's 22 suites and 440 tests.

### Variadic functions and acyclic dynamic allocas (M26)

M26 (plan section 6, M26) implements plan contract 5.15.2, variadic functions, and H0 of 5.15.8,
the dynamic allocas that lie on no loop (D19 and D13 as plan section 12's rows of 2026-10-28
amend them). The canonical IR pipeline (plan 5.13.6) gained its slots P6 (`MSILPrepareVariadics`),
P7 (upstream's ExpandVariadics) and P9 (`MSILLowerDynamicAlloca`), and moved LowerInvoke and
UnreachableBlockElim up to P3-P4, without changing the IL of a program that uses neither feature
(`il-snapshot.py --compare` of `msil/test/M1` and `llvm/test/CodeGen/MSIL` against HEAD's IL):

- **The model.** ExpandVariadics, in its `Lowering` mode with three MSIL ABIs that M26 adds to the
  upstream file (`MSILSysV64`, `MSILAAPCS64` and `MSILCharPtr`, a `hook` block of
  `msil/utils/upstream-hooks.txt`), turns every variadic definition into a function of its fixed
  parameters plus one `va_list` parameter, whose method takes `(<fixed>, native int)`, and every
  variadic call into a call that passes a `va_list` over a packed buffer in the caller's static
  frame (aligned to at least 16; no shadow stack). The `va_list` has the native layout of the
  triple, so it crosses every boundary unconverted, to native `v*` functions and back, and
  `va_copy` copies it (`va_end` does nothing). The CLR's `vararg` convention is never used (it
  throws on .NET 8 and .NET 10 on Linux). A K&R call of a variadic function whose arguments
  cover its fixed parameters becomes a variadic call of the function's own type; any other K&R
  call of it (fewer arguments, another return type, or a fixed argument that no bitcast or
  pointer cast converts) is the error `mismatched call signature`.

  | Triples | `va_list` | Initial state | Variadic slots |
  |---|---|---|---|
  | x86_64 linux-gnu, linux-musl (System V) | `[1 x {i32, i32, ptr, ptr}]`, 24 bytes, passed by pointer | `gp_offset` 48 and `fp_offset` 176 (registers used up), `overflow_arg_area` the buffer, `reg_save_area` null | 8 bytes, or the type's alignment when that exceeds 8 (16, 32 or more), where clang's `va_arg` reads it; aggregates up to 16 bytes as clang coerces them, larger ones copied by value, and an unnamed aggregate aligned above 8 always `byval` with its alignment (clang on these MSIL triples; `clang/test/CodeGen/MSIL/variadic-overaligned.c`) |
  | aarch64 linux (AAPCS64) | `{ptr, ptr, ptr, i32, i32}`, 32 bytes, passed by pointer | `__stack` the buffer, `__gr_top` and `__vr_top` null, both offsets 0 | 8 or 16 bytes; composites above 16 bytes arrive as pointers |
  | x86_64 windows-msvc, windows-gnu (Win64) | `char *` | the buffer | 8 bytes; a value of a size other than 1, 2, 4 or 8 bytes by pointer |
  | aarch64 windows-msvc | `char *` | the buffer | 8 bytes; a value above 16 bytes by pointer |

  The AArch64 rows follow the ABI documents and stay unverified until an ARM64 runtime exists;
  the System V and Win64 rows run on every runtime of the two execution triples.
- **Native functions without a `va_list` variant** are called with fixed arity: each call of a
  declaration on the fixed-arity list of the triple's C runtime becomes a call with the IL
  signature of its own arguments, one P/Invoke per call-site signature. The lists hold the
  exported variadic functions that have no variant: glibc 25 (`open`, `open64`, `openat`,
  `openat64`, `fcntl`, `fcntl64`, `ioctl`, `mremap`, `semctl`, `ulimit`, `sem_open`, `mq_open`,
  `prctl`, `ptrace`, `syscall`, `execl`, `execle`, `execlp`, `error`, `error_at_line`,
  `argp_error`, `argp_failure`, `strfmon`, `strfmon_l` and `__asprintf`), musl the 20 of them
  that musl exports (unverified: linux-musl is not an execution triple), the UCRT 30 (its 20
  exports `_open`, `_sopen`, `_wopen`, `_wsopen` and the `_exec*`, `_wexec*`, `_spawn*` and
  `_wspawn*` functions, and the POSIX names of 10 of them that its headers declare variadic and
  `oldnames.lib` maps to them: `open`, `sopen`, `execl`, `execle`, `execlp`, `execlpe`, `spawnl`,
  `spawnle`, `spawnlp` and `spawnlpe`; zlib's `gz_open` calls `open`) and `msvcrt.dll` (windows-gnu) the 62 of its 126 that have no variant (the `scanf`
  family among them); `clone` and `makecontext`, which take callbacks, are on no list. A variadic
  declaration with an explicit import (`import_module`) counts as listed, because `msil-ld`
  never renames an explicit import's entry: in `clang -S` and llc text too it gets one P/Invoke
  per call-site signature, where D14's standalone table refuses other variadic callees. On the
  Windows triples every `double` variadic argument is passed as its 64-bit pattern, where the
  callee's `va_arg` reads it (`msvcrt.dll`'s `sprintf` in `05-variadics/winfp.test`). On the
  System V triples a floating-point variadic argument cannot be passed, because a P/Invoke cannot
  set the vector-register count in `AL`, and a structure passed by value cannot be passed on any
  triple; both are compile errors (below). AAPCS64 Linux passes them unchanged (unverified).
- **Link-info record v1.1** (plan 5.14.7, 5.14.8). The SIGNATURES entry of an expanded
  definition, and every reference to it, set VARARG with FixedParams, the number of IL parameters
  before the `va_list` (a hidden `sret` counts); a fixed-arity call site sets the call flag
  FIXED_ARITY (0x10; `"msil-fixed-arity"="<n>"` in the IR), new in record version 1.1. The
  backend writes minor version 1 only into a record that uses FIXED_ARITY, so every other record
  stays version 1.0 byte for byte, and a reader rejects a 1.0 record that uses it, `invalid
  link-info record: v1.0 record uses FIXED_ARITY of v1.1`. The toolchain ABI version stays 1, and
  `llvm-cil-dump --link-info` prints both items (`VARARG fixed=<n>`, `FIXED_ARITY fixed=<n>`). In
  object mode the address-only reference of an undefined variadic function, which M19 refused,
  now carries VARARG, and `msil-ld` decides (rule 4 below).
- **`msil-ld`'s rules** (plan 5.15.2, "Link time"):
  1. A VARARG reference binds directly to a VARARG definition (object, LTO object, archive
     member, or the export of a `-shared` library, whose symbol table carries the Variadic flag)
     with equal FixedParams and IL signature. Different FixedParams, or VARARG on one side only,
     is `function signature mismatch: <f>` with `>>> defined as <sig> (variadic, <n> fixed) in
     <file>`; the text `variadic functions are not supported yet: <f>` is retired.
  2. A VARARG reference bound natively becomes a P/Invoke of the function's `va_list` variant,
     with the expanded signature: glibc's `printf` is `pinvokeimpl("libc.so.6" as "vprintf"
     nomangle cdecl) int32 'printf'(native int, native int)`. The variant is looked up in the
     native libraries only, so a program's own `vprintf` never captures `printf`. The tables
     (`lld/MSIL/Variadics.cpp`) have 44 variants for glibc (the `printf`, `scanf` and wide
     families, `dprintf`, `asprintf`, the `__isoc99_` and `__isoc23_` `scanf` functions, the
     `_chk` entries, `syslog`, `err`, `errx`, `warn`, `warnx`, `obstack_printf`), 21 for musl
     (glibc's without the `__isoc*` and `_chk` names; unverified) and 64 for `msvcrt.dll`; the
     UCRT has none, because its `printf` family is inline C in its headers (below). Without a
     table entry the link fails with `native function '<f>' (<module>) is variadic and has
     neither a va_list variant nor an entry in the fixed-arity list` (`clone`, say, or `printf`
     in a windows-gnu link against the UCRT, `-lucrt`), and with a variant that no native library
     defines, `native function '<f>' (<module>) is variadic, and its va_list variant '<vf>' is
     not defined by the native libraries`. The text `native function '<f>' (<module>) is
     variadic; calls of native variadic functions are not supported for MSIL yet (phase 3)` is
     retired.
  3. A FIXED_ARITY reference binds natively with one stub per IL signature and no variant
     (unchecked for an explicit import, which keeps its module and entry). Bound to an MSIL
     variadic definition or export it is `fixed-arity call of '<name>' in <file> binds to the
     variadic definition in <file2>, which MSIL cannot call with fixed arity`.
  4. The address of a natively bound variadic function (a pointer to glibc's `printf`) is `the
     address of native variadic function '<f>' (<module>) is not supported for MSIL yet`, until
     M28 gives it an adapter.
  5. The C runtime of the link follows the triple: glibc on every Linux triple but musl and
     Android, musl, the UCRT on windows-msvc, and `msvcrt.dll` on windows-gnu, or the UCRT when
     the link's C runtime is `ucrt` or `ucrtbase` (plan 5.9.15).
  6. `--print-imports` names the variant, `printf -> libc.so.6!vprintf [function, GLIBC_2.2.5]`,
     and `--lto-emit-asm` text prints the bound declaration `as "vprintf"`.
- **Compile-time errors.** MSILPrepareIR no longer reports variadic definitions. It reports
  every `musttail` call, `musttail calls are not supported for MSIL`, and on the System V and
  AAPCS64 triples every IR `va_arg` instruction, once per function, `the va_arg instruction is not
  supported for MSIL on this triple; clang lowers C's va_arg itself` (on the `char *` triples
  ExpandVariadics expands an IR `va_arg`); `MSILPrepareVariadics` reports `passing a
  floating-point value to native variadic function '<f>' is not supported for MSIL: it has no
  va_list variant, and .NET cannot set the vector-register count (AL) of the x86-64 System V
  variadic convention` and `passing a structure by value to native variadic function '<f>' is not
  supported for MSIL`. The old diagnostics stay as backstops, without `(phase 3)`, for the two
  kinds of declaration that remain variadic, prototype-less and fixed-arity ones, for the
  AArch64 Darwin triples, for which ExpandVariadics has no MSIL ABI, and for a variadic
  definition or call of a calling convention other than C (`win64cc`, `x86_64_sysvcc`,
  `preserve_mostcc`, ...), which ExpandVariadics leaves alone: `calls to variadic functions are
  not supported for MSIL yet`, `variadic functions are not supported for MSIL yet`, `variadic
  function definitions are not supported for MSIL yet`, `undefined variadic function '<f>' is
  not supported for MSIL yet` and, in linked text, `call of native variadic function '<f>'
  (<module>) was not expanded for MSIL`, while the address of a native variadic function gets
  rule 4's text (`05-variadics/native-errors.test`, `llvm/test/CodeGen/MSIL/variadic-errors.ll`;
  plan section 12, row 'M26 texts amended (linked-mode variadic backstops)').
- **The UCRT's `printf` family** (windows-msvc; plan 5.15.2, hosted-libc recon 5.1-5.3). The UCRT
  exports no `printf`: its `<stdio.h>` defines the family as inline functions over
  `__stdio_common_vfprintf` and its kin, which take a `va_list`, so a program that includes it
  compiles them as ordinary variadic definitions. For code that declares `printf` itself, the
  windows-msvc helper archives gained 33 members: `msil_ucrt_stdio.c`, one member per function
  (`printf`, `fprintf`, `sprintf`, `snprintf`, `scanf`, `fscanf`, `sscanf`, their `v` and wide
  forms, `_snprintf`, `_vsnprintf`, `_scprintf`, `_vscprintf`, `_snwprintf` and `_vsnwprintf`),
  written from the UCRT's documented entry points with the options word that UCRT 10.0.26100's
  header passes for each, and `msil_ucrt_stdio_options.c`, which defines
  `__local_stdio_printf_options` and `__local_stdio_scanf_options` for programs that include no
  `<stdio.h>`. Every definition is weak, so a member never collides with the inline copies of
  another object (`05-variadics/ucrt-noinc.test`).
- **The stdio option bits** (hosted-libc H3). The native C runtime's start-up ORs default bits
  into the options words of `__local_stdio_printf_options` and `__local_stdio_scanf_options`
  before any C code runs; without them the UCRT rounds exactly representable halves away from
  zero (`%.0f` of 0.5 and 2.5 gives 1 and 3, natively 0 and 2). When the link defines either
  function, the module initializer now does `*__local_stdio_printf_options() |= 0x24`
  (`LEGACY_WIDE_SPECIFIERS | STANDARD_ROUNDING`) and `*__local_stdio_scanf_options() |= 0x2`,
  after the cross-assembly relocations and before the constructors, in `msil-ld`'s images
  (`llvm/lib/CLI/TrailerStdio.cpp`) and in whole-program text alike. As natively, a link that
  names `legacy_stdio_float_rounding` clears the printf bit 0x20, and one that names
  `iso_stdio_wide_specifiers` (`_CRT_STDIO_ISO_WIDE_SPECIFIERS`) clears the printf bit 0x4 and
  the scanf bit 0x2, whether by `-l`, `/DEFAULTLIB:` or `#pragma comment(lib)`, with or without
  `.lib`; `legacy_stdio_wide_specifiers` names the UCRT's default mode and changes no bit.
  `msil-ld` ignores these four libraries, `legacy_stdio_definitions` included, with the
  `--verbose` notes `ignoring C runtime library '-l<name>'` and `ignoring C runtime library
  request '<name>' from <file>`. `msil-ld`'s linked text (`--lto-emit-asm`) gets the link's bits
  through the module flags `msil-ucrt-printf-bits` and `msil-ucrt-scanf-bits`, so that its
  initializer matches the image's; standalone whole-program text has no link and keeps the
  default bits. In LTO links on windows-msvc the bitcode definitions of both functions are
  visible to regular objects, so LTO neither internalizes them nor folds reads of the words to
  constants (plan 5.9.13 as amended; `05-variadics/ucrt-rounding.test`,
  `lld/test/MSIL/ucrt-stdio-options.test`).
- **`%L` formats** (R15; keyed by FX-5 to the C library's `long double`). `long double` is the
  8-byte `double` on every MSIL triple, but the C library reads and stores its own `long
  double` for an `L` conversion. Since FX-5 clang's checks fire on the MSIL triples whose C
  library reads another format than the compiler's `long double`, and on no other: the four
  Linux triples, x86_64 and aarch64 with glibc or musl, whose C libraries read 16 bytes (the
  x87 format on x86_64, IEEE binary128 on aarch64); `getMSILLongDoubleMismatchSize` in
  `SemaChecking.cpp` holds the table of the C libraries' formats and compares it with the
  compiler's. There clang's format checker reports, in group `Format` (`-Wformat`), an `L`
  length modifier before a floating conversion in a format that is a string literal, the
  `va_list` forms included: for the `printf` family the warning `the 'L' length modifier makes
  the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on
  this MSIL target`, and for the `scanf` family `the 'L' length modifier makes the C library
  store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target`, an error by
  default (`-Wno-error=format` makes it a warning). For a format that is not a string literal
  FX-5 added two more in the same group: at each `long double` argument of a `printf`-family
  call the warning `'long double' argument with a format that is not a string literal; an 'L'
  conversion makes the C library read a 16-byte native 'long double', but 'long double' is an
  8-byte 'double' on this MSIL target` (T-FX5-1), and at each `long double *` argument of a
  `scanf`-family call `'long double *' argument with a format that is not a string literal; an
  'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte
  'double' on this MSIL target` (T-FX5-2), an error by default. All four are reported in system
  headers too, where clang hid M26's two before FX-5. And the calls of glibc's
  `_FORTIFY_SOURCE` wrappers without a format attribute, which escaped every format check
  before FX-5, are checked with the format attributes of the C library's own declaration of the
  function that they stand in for: from glibc 2.40 its overloads for clang (all of them but
  `asprintf`'s, to which clang gives a format attribute by its name, so that its calls were
  checked before FX-5 too), and before glibc 2.40 `__printf_chk` and `__fprintf_chk`, which its
  macros call in place of `printf` and `fprintf` at `_FORTIFY_SOURCE` levels 2 and 3. x86_64
  windows-gnu, whose native `long double` is the 16-byte x87 type, got M26's two reports until
  FX-5, but its C runtimes `msvcrt.dll` and the UCRT read and store `%L` as an 8-byte `double`
  (`05-variadics/msvcrt-ldfmt.test`: through both, `%.3Lf|%d` of 2.5 and 7 prints `2.500|7` and
  `%Lf %d` stores 2.5 and 7, with the guards around the `long double` intact), so those reports
  were false and they ended; windows-msvc, `aarch64-w64-windows-gnu` and the portable triples get
  none, as before (`clang/test/Sema/msil-long-double-format.c`; "`%L` in formats built at run
  time: clang's check of `long double` arguments (FX-5)" below).
- **Dynamic allocas outside loops** (H0). A dynamic alloca (a VLA, or `alloca` with a run-time
  size) whose block lies on no cycle of its function's CFG stays an alloca, and instruction
  selection makes it a `localloc` in the middle of the method, after the static frame's
  `localloc` at entry, with a native-int size (the record `LOCALLOC_I64`; the 32-bit `LOCALLOC`
  would truncate). An alignment above the assumed 8 bytes (D13) over-allocates `align - 8` bytes
  and masks the address up; the size keeps the DAG's rounding up to 16 bytes, which DAGCombiner
  merges with a program's own rounding of the same shape (`alloca((n + 15) & ~15)`), and a size
  that may be zero allocates at least one byte, so a zero-size VLA or `alloca(0)` has a valid,
  non-null address (CIL's `localloc` of 0 bytes may return null). In functions without
  a cyclic dynamic alloca, `llvm.stacksave` and `llvm.stackrestore` (clang brackets every VLA
  scope with them at `-O0`) are deleted, since a `localloc` lives until its method returns, as
  the frame does. A dynamic alloca on a cycle (a VLA declared in a loop, `alloca` in a loop) is
  the error `a dynamic stack allocation that can repeat within one call (a VLA or alloca in a
  loop) is not supported for MSIL yet`, once per function, until M32's shadow stack (H1). Since
  M27 a dynamic alloca that a `longjmp` can re-enter, that is, one after a `setjmp` site with a
  wrapped call, counts as one that can repeat within one call and gets the same error even with
  no loop in the source ("setjmp and longjmp (M27)" below). The other
  frame texts lose their phase: `llvm.stacksave is not supported for MSIL yet` and its
  `llvm.stackrestore` twin (backstops that the pass leaves nothing to reach), `llvm.frameaddress
  is not supported for MSIL yet` and `llvm.stackaddress is not supported for MSIL yet`; `dynamic
  alloca / VLA ...` is retired (`msil/test/M3/00-frames/`,
  `llvm/test/CodeGen/MSIL/dynamic-alloca.ll` and `dynamic-alloca-error.ll`).
- **Boundaries** (plan 5.15.2). A C variadic function called through a pointer by native code
  or by another assembly (a program calling a `-shared` library's variadic function through a
  pointer, or the reverse) fails fast on every runtime from M28, which gives such pointers their
  trap thunks; until then native code meets the callback gap of section 3. Direct calls across
  assemblies bind (rule 1), and a C# caller of an exported variadic function builds a native
  `va_list` for its last parameter. A native `va_list` with a live `reg_save_area`, such as the
  one glibc hands to a callback, is read correctly (`05-variadics/regs.test`). Stock-clang System
  V bitcode with indirect K&R calls gets the stock-bitcode warning (plan 5.9.13). A call of a C
  library variadic function through a prototype-less declaration (`int printf();`, legal through
  C17 and undefined behaviour for a variadic function, C17 6.5.2.2p6) is not variadic in IR:
  `MSILFixFunctionBitcasts` makes it an ordinary call of the call's own signature, which no
  rule of plan 5.15.2 covers (its link-time rules see only variadic, fixed-arity and address
  references). On x86_64-unknown-linux-gnu-msil `msil-ld` binds it as a fixed-arity P/Invoke
  of `printf` itself (`--print-imports`: `printf -> libc.so.6!printf`, not `vprintf`), so on the
  System V triples a floating-point argument depends on whatever `AL` holds, since a P/Invoke
  cannot set the vector-register count; on windows-msvc the link fails with `function signature
  mismatch: printf` against the helper archive's variadic member (`only the definition is
  variadic`). clang warns at the source (`-Wincompatible-library-redeclaration`,
  `-Wdeprecated-non-prototype`); declare C library functions with their prototypes (include the
  header).
- **Follow-ups.** In a `-shared` LTO link a prevailing definition that may be exported stays
  visible to regular objects, but on the Windows triples a COMDAT copy that is not `dllexport`
  (the UCRT's inline `sprintf`) is never an export candidate, as for a CIL object, so the link
  drops the unused copies (plan section 12, row 'M26.d extended (M24 leftover: unused inline COMDAT
  copies in `-shared` LTO links)'); `msil-ld`'s import analysis under
  `--lto-emit-asm` skips the functions that D26 drops, so it no longer reports `undefined symbol:
  __stdio_common_vsprintf` for a copy that the backend drops (row 'M26.d extended (M24 leftover:
  the import analysis and D26's drop under `--lto-emit-asm`)'); and M24's `-O0` LTO
  link of a program that calls the UCRT's `sprintf` compiles it (`lto-o0-discardable.test`). The
  CI run on M24's commit found three defects that M26 fixed: the Linux job's clang 18 with
  libstdc++ 14 rejected `MSILTargetObjectStreamer.cpp` (a struct with default member
  initializers nested in its class, now at namespace scope; `msil/utils/ci/linux-syntax-check.py`
  checks changed C++ files with that toolchain in WSL, a step of every milestone gate from M26),
  two `lld/test/MSIL` tests named a file `com4`, a reserved device name on Windows, and
  `msil-env.ps1` entered one hard-coded Visual Studio edition under lit (it now trusts a loaded
  x64 developer environment, else takes the newest Visual Studio with the x64 C++ tools that
  vswhere finds). The Linux CI job also installs `libclang-rt-18-dev`, so its hosted native
  oracle finds compiler-rt's builtins.
- **Tests.** `msil/test/M3/05-variadics` holds eight split-file programs: `va` (definitions and
  calls, `va_copy`, structures and `__int128` in `...`, an `sret` result, `va_list`s handed to
  the C library), `regs` (Linux), `natives` (the fixed-arity list and the variants), `winfp`
  (Windows), `ucrt-noinc`, `ucrt-rounding`, `native-errors` and `shared-variadic` (a `-shared`
  library's variadic exports called directly by the program, an over-aligned structure among the
  arguments and a `va_list` handed on to `vsnprintf`); `00-frames` holds `vla.c` and
  `alloca.c`; `10-hosted` gained `printf`, `fprintf` and `sprintf`. The matrix row
  `variadic-def-xtu` is `transcript: 42` (section 1). `msil/test/Programs/zlib-full` builds zlib
  1.3.2 in full as a hosted program (all 15 library files in `libz.a`, gzip file I/O and the
  variadic `gzprintf` included): `example` against the native transcript, the same under glibc's
  `-D_FORTIFY_SOURCE=2` on the Linux triple (`fortify`), and `minigzip` on a generated 2 MiB
  input, whose gzip stream must equal the native one byte for byte, and whose `-d` of the native
  stream must restore the input; `Programs/det/zlib-full.test` builds it twice. c-testsuite gained
  `libc.txt` (section 1). The new legs are `programs-hosted` and `programs-hosted-wsl`
  (`-Quick`, the hosted programs at `-O2`) and `ctest-lto` (`-Exit`), and the `programs` legs
  take the hosted programs, with `msil_also_run=10,10+tc0` (GettingStarted.md section 7).
  FileCheck tests: `variadic-def.ll`, `variadic-call.ll`, `variadic-fixed-arity.ll`,
  `variadic-errors.ll`, `pipeline-knr-variadic.ll`, `ucrt-stdio-options.ll` and `dynamic-alloca.ll`
  in `llvm/test/CodeGen/MSIL`, `llvm/test/Transforms/ExpandVariadics/msil-abi.ll`, the Sema test
  above, `clang/test/CodeGen/MSIL/variadic-overaligned.c` (an unnamed aggregate aligned above 8
  passed `byval` with its alignment off Windows), and in `lld/test/MSIL` `obj-variadic.test`, `shared-variadic.test`,
  `ucrt-stdio-options.test`, `variadic-tables.test` and a rewritten `native-variadic.test`; the
  tests that pinned a retired text pin the new one.

Tests in the tree after M26: `llvm/test/CodeGen/MSIL` 151 (143 llc tests, 7 MIR tests and
`irsymtab-linker-options.ll`), `llvm/test/Transforms/ExpandVariadics/msil-abi.ll`,
`clang/test/Sema/msil-long-double-format.c`, `clang/test/CodeGen/MSIL` 25 (new:
`variadic-overaligned.c`), `lld/test/MSIL` 122, `msil/test/M3` 32 (two in
`00-frames`, eight in `05-variadics`, ten in `10-hosted`), `msil/test/Programs` 243 lit tests (the
nine programs, the three of `zlib-full`, ten `det` tests and `check-recipe.test`, and c-testsuite's
220), `msil/test/harness` 145 (80 at the top level, `legs/` 27; new: `gtest-vsenv.test`,
`linux-syntax-check.test` and `legs/p3-tests-stop.test`), and `CLITests` with 454 tests (15 new
cases of `CLILinkInfoTest`, `CLICallAdapterTest` and `CLITrailerTest`, one retired; the gates'
floors add 5, 3 and 2 of them).

### The portable target msil64-unknown-dotnet (P-1a)

P-1a (plan section 6, P-1a), the first step of the portable work that the user's decisions of
2026-11-01 inserted after M26, implements the parts of plan contract 5.18 that need no C library:
the triple `msil64-unknown-dotnet`, whose assemblies name no CPU, no operating system and no
native library and run unchanged on every 64-bit little-endian .NET (Windows, Linux, the .NET
Framework). Its C library, llvm-libc built as the shared library assembly `c.dll`, comes with
P-1b; until then a portable program is freestanding (`-ffreestanding`, linked with `-nolibc`)
and checks itself, because it has no output channel before P-2 (GettingStarted.md, "The
portable target"). The host triples are unchanged: `il-snapshot.py --compare` of `msil/test/M1`,
`msil/test/M2` and `llvm/test/CodeGen/MSIL` and `det-manifest.py compare` of both x86_64
triples' CIL objects and archives prove the IL and the bytes the same as before (plan 5.18.5
LR4).

- **Triples (plan 5.18.1).** `llvm::Triple` has the arches `msil64` and `msil32` and the OS
  `dotnet` (`Triple::isMSIL()`, `Triple::isOSDotNet()`). The canonical spellings are
  `msil64-unknown-dotnet` (LP64) and `msil32-unknown-dotnet` (ILP32); `msil64-dotnet` and
  `msil64-unknown-dotnet-msil` normalize to the first, which `clang -print-target-triple`
  prints. The default object format of an msil arch is MSIL, so the triples take no `-msil`
  suffix and `__ELF__` stays undefined; another vendor is read as `unknown`. Refused by
  clang as `unknown target triple '<triple>'` (compiles and link-only invocations alike) and by
  `TargetRegistry::lookupTarget` (llc, and msil-ld with the same reason) as `unable to get
  target for '<triple>': <reason>`: a non-msil arch with OS `dotnet` (`x86_64-unknown-dotnet`),
  an msil arch with another OS (`msil64-unknown-linux`), an environment component
  (`msil64-unknown-dotnet-gnu`, `-musl`, ...) and an explicit non-MSIL format
  (`msil64-unknown-dotnet-elf`). The
  portable triples have no native triple (`getNativeFormatTriple` returns the triple itself).
  Data layouts: msil64 `e-m:e-p:64:64-i64:64-i128:128-n8:16:32:64-S128`, msil32
  `e-m:e-p:32:32-i64:64-i128:128-n8:16:32:64-S128`. `RuntimeLibcalls.td`'s `MSILSystemLibrary`
  offers the compiler-rt, libatomic, libm and libc names (libatomic's too, beyond the plan
  text, so that an atomic operation names its `__atomic_*` function as on the host triples), no
  f80 or f128 row and no `*ti*` name.
- **msil32 is refused until P-4 (plan 5.18.11).** clang accepts `--target=msil32-unknown-dotnet`
  for `-fsyntax-only`, `-E` and LLVM IR (`-emit-llvm`) (32-bit `long` and pointers,
  `__msil32__`, no `__int128`; its data model stays amendable until P-4), but code generation,
  the PE writer and msil-ld refuse it with T-P1, `target 'msil32-unknown-dotnet' is not
  supported yet: only msil64-unknown-dotnet is implemented`; `clang -c` prints it once (the
  object writer adds no second error).
- **The data model (plan 5.18.2 PC2, frozen at P-1b's commit).** `MSILPortableTargetInfo` in
  `clang/lib/Basic/Targets/MSIL.h` derives from `TargetInfo` itself, not from a native target,
  so no host behaviour leaks in:

  | Type | msil64 | msil32 (P-4) |
  |---|---|---|
  | `char` | signed | signed |
  | `short`, `int`, `long long` | 16, 32, 64 bits | 16, 32, 64 bits |
  | `long`, pointers | 64 bits | 32 bits |
  | `size_t`, `ptrdiff_t`, `intptr_t` | `unsigned long`, `long`, `long` | the same spellings |
  | `int64_t`, `intmax_t` | `long long` | `long long` |
  | `wchar_t` | `int` (32-bit signed; `-fshort-wchar` is an error) | `int` |
  | `wint_t` | `int` (32-bit signed, the wasm choice: no `__WINT_UNSIGNED__`, so llvm-libc's `WEOF` is `-1` of type `int`) | `int` |
  | `char16_t`, `char32_t` | `uint_least16_t`, `uint_least32_t` | the same |
  | `long double` | IEEE binary64, size and alignment 8 (`-mlong-double-80`/`-128` are errors) | the same |
  | `__float128`, `_Float128` | none | none |
  | `_Float16` | yes (arithmetic through the helper archive) | yes |
  | `__int128` | 16 bytes, aligned 16 | none |
  | `_BitInt(N)` | up to 8388608 bits (`__BITINT_MAXWIDTH__`, as on x86), direct up to 128 and by address above, aligned at most 16 | up to 8388608 bits, direct up to 64 and by address above, aligned at most 8 |
  | `max_align_t` | 8 | 8 |
  | `__BIGGEST_ALIGNMENT__`, new-alignment | 16, 16 | 8, 8 |
  | atomics | lock-free and inline up to 8 bytes (`__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16` undefined) | the same |
  | `va_list` | `char *` | `char *` |

  The spellings follow the wasm targets, so C++ mangles the same on both widths. Only the C
  calling convention, the generic CPU (`-mcpu=` other than `generic` and every `-march=` are
  errors naming the triple) and no target features; an `asm` statement with an operand is a
  Sema error (no constraint is valid), an empty one without operands is the compiler barrier,
  and any other `asm` text is clang's `inline assembly is not supported` error, as on the host
  triples. `IsMathErrnoDefault()` stays true, so `__NO_MATH_ERRNO__` is not defined.
- **Predefines (plan 5.18.3).** `__MSIL__` (any MSIL triple), `__msil64__` (or `__msil32__`),
  `__dotnet__`, `__LP64__`/`_LP64` (or `_ILP32`/`__ILP32__`), `__LITTLE_ENDIAN__` and
  `__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__`, the `__SIZEOF_*__` of the table
  (`__SIZEOF_LONG_DOUBLE__` 8, `__SIZEOF_INT128__` on msil64 only), `__WCHAR_TYPE__` and
  `__WINT_TYPE__` `int`, the `__GCC_ATOMIC_*` lock-free values up to 8 bytes. Never defined:
  `__ELF__`, `__unix__`, `__linux__`, `_WIN32`, `_WIN64`, `_MSC_VER`, `__MINGW32__`, `__APPLE__`,
  `__x86_64__`, `__aarch64__`, `_M_X64`, `__SSE*__`, `__FLOAT128__`, `__WINT_UNSIGNED__` and the
  other host macros that `clang/test/Preprocessor/init-msil-portable.c` lists. There is no
  `__msil__`: portable code tests `__dotnet__` for the platform and `__msil64__`/`__msil32__` for
  the width, never `__MSIL__`, which the host triples define too. `__ELF__` stays undefined so
  that llvm-libc selects no baremetal OS layer (the user's decision).
- **The ABI (plan 5.18.2 PC4, PC5).** `MSILPortableABIInfo` (`clang/lib/CodeGen/Targets/MSIL.cpp`):
  empty records are ignored as arguments; aggregates are passed `byval` and returned `sret`;
  `__int128` is direct; a `_BitInt` wider than 128 bits on msil64 (64 on msil32) is indirect.
  Variadic arguments go in 8-byte slots aligned to max(8, the type's alignment) behind a
  `char *` `va_list`, aggregates as a pointer in the slot; clang's `va_arg` and the
  `MSILPortable` ABI of ExpandVariadics (tested before the host ABIs) agree, so M26's variadic
  definitions and calls work on msil64, and a `va_arg` instruction in LLVM IR is expanded, as on
  the `char *` Windows triples. Function pointers are managed (`ldftn`, `calli`), on msil64 also
  across a `-shared` library and its program; the backend has no native-ABI case for the
  portable triple (no `__int128` by pointer, no native `va_list` structure, no `ldexpf`
  promotion). Freestanding C++ (`-fno-exceptions -fno-rtti`, no C++ runtime) compiles and links
  too, with the GenericItanium ABI: Itanium names, dynamic initializers that run in the module
  initializer after the guard, templates and virtual calls across translation units
  (`clang/test/CodeGen/MSIL/portable-cxx.cpp`,
  `msil/test/Portable/00-freestanding/cxx-freestanding.test`); what needs a C++ runtime
  (`operator new`, the `__cxa_*` functions) is an undefined symbol.
- **The driver (plan 5.18.4).** `DotNetToolChain` links with msil-ld. The sysroot is `--sysroot`
  or `<InstalledDir>/../lib/clang-runtimes/<triple>`; headers come from the resource directory's
  `include`, then `<sysroot>/include/<triple>` and `<sysroot>/include`; the only library path is
  `-L<sysroot>/lib/<triple>`. The default libraries are `-lc`, then the helper archive
  `clang_rt.builtins` when it exists; `-nolibc` drops `-lc` and keeps the archive, `-nostdlib`
  and `-nodefaultlibs` drop both. Nothing provides `-lc` before P-1b, so a link without
  `-nolibc` stops at `msil-ld: error: unable to find library -lc`. `-shared` gives `--shared`;
  `-static` is T-P9; `-print-libgcc-file-name` prints the portable archive's path; the default
  image name stays `a.exe`.
- **The envelope (plan 5.18.7 PE1-PE3).** Every portable image and CIL object is a PE32 image for
  machine I386 with CorFlags `ILONLY` only (AnyCPU, neither `32BITREQUIRED` nor
  `32BITPREFERRED`), with no import table, IAT, `_CorExeMain` stub or `.reloc` and
  AddressOfEntryPoint 0: ImageBase 0x400000 for an executable and 0x10000000 for a library or
  object, COFF characteristics 0x0022 (exe) or 0x2022 (dll), DllCharacteristics 0x8540, stack
  0x400000/0x4000 and heap 0x100000/0x1000. Such an image runs as a 64-bit process under .NET 8
  and 10 on Windows and Linux and on a .NET Framework 4.8 direct start. `checkContent` refuses
  I386 with PE32+ or with a 32-bit CorFlags bit, `cli-corpus-check.py`'s O1 accepts the portable
  envelope, and msil-ld compares every CIL object's format and machine with the target's on
  every triple (T-P12), so a portable object never links into a host link or the reverse.
- **The width and byte-order guard (plan 5.18.7 PE4-PE8).** AnyCPU also loads into a 32-bit
  process, where 64-bit `native int` arithmetic silently computes wrong results, so the first
  code of `<Module>::.cctor`, present in every portable output, executable and `-shared` alike,
  checks the process: `ldc.i4.m1; conv.i; conv.u8; ldc.i8 -1; bne.un` for the width and
  `BitConverter::GetBytes(1)[0] != 0` for the byte order, each failure throwing
  `System.PlatformNotSupportedException` with T-P10's message. The module initializer runs
  before any other code of the assembly, also when a host calls an export of a library directly,
  and its failure is sticky. An executable that the guard refuses prints the unhandled
  `TypeInitializationException` with the `PlatformNotSupportedException` inside (the 32-bit .NET 10 host reports the `PlatformNotSupportedException` itself)
  and exits 0xE0434352 on Windows and 134 on Linux; a host that loads a library catches the
  `TypeInitializationException`. Measured refusals: the 32-bit .NET 8 and .NET 10 hosts
  (`%ProgramFiles(x86)%\dotnet\dotnet.exe`) and a .NET Framework direct start of a copy with
  `32BITREQUIRED` set (`Portable/00-freestanding/guard-x86`). The guard also refuses these
  hosts, **none of them measured** (each is loud, never a wrong result):
  - .NET on Windows on ARM64 without .NET Framework 4.8.1: an AnyCPU Framework executable may
    start there under x86 emulation, a 32-bit process, so the guard refuses it on a 64-bit
    machine;
  - 32-bit linux-arm .NET;
  - browser-wasm .NET (32-bit);
  - big-endian runtimes (s390x), whose byte order the trailer's image copy and every `ldind`
    would get wrong (plan 5.18.7 PE4): the byte-order message.

  The guard is a part of its own (`llvm/lib/CLI/TrailerGuard.cpp`, `cli::emitPortableGuard`),
  filled by msil-ld's writer and by the text sink, so `clang -S` text carries it too. Its four
  base class library rows (`PlatformNotSupportedException`, its `.ctor(string)`,
  `BitConverter` and `GetBytes(int32)`) are `Required` and mscorlib-safe (section 2, "Reference
  assemblies and the base class library"), which brings `--print-bcl-table` to 24 entries.
- **The link rules (plan 5.18.5, 5.18.6).** `cli::SectionRules` has a third rule set, `Dotnet`,
  selected by `cli::getSectionRules(TT)` for OS `dotnet`; every rule decision goes through named
  predicates of `ImageLayout.h` (`definesStartStop`, `groupsDollarSections`,
  `constructorsTakeArgs`, `rejectsNullConstructorSlots`, `allowsFiniSections`) and native
  binding through `cli::bindsNatively(TT)`, false on dotnet, so no `switch` over the rule sets
  has a `default` and no code outside `ImageLayout.h` and `ImageLayout.cpp` names a rule set
  except as a `case` label (gate step 34's grep). On dotnet:
  - constructors (`llvm.global_ctors` and `.init_array`/`.init_array.N` slots) run in the module
    initializer after the guard, sorted stably by priority, ties in input order; they take no
    arguments (T-P6), and a null slot is T-P7;
  - `.fini_array`, `.dtors`, `.preinit_array`, `.ctors` and `.CRT$X*` are T-P8;
    `__attribute__((destructor))` keeps Phase 2's compile-time error until P-2;
  - `__start_<X>`/`__stop_<X>` keep the ELF rule (defined for a C-identifier section only when
    referenced, never exported, per assembly), sections group by verbatim name with only
    `.init_array.N` collapsed, and embedded linker options use GNU tokenization;
  - no native code binds: a native library, an import library or an archive with no CIL or
    bitcode member is T-P4 (an archive with no members at all links as an empty static library),
    `import_module`/`import_name` are T-P2 in the backend and in msil-ld, `-S` text has no
    P/Invoke for an external function (T-P3), and there are no data-import helpers, no `environ`
    binding and no envp constructor;
  - an undefined C library name, one that `TargetLibraryInfo` knows or that
    `lld/MSIL/CLibraryNames.def` lists (llvm-libc's 1154 public names that TLI lacks), gets the
    class line N6 after `undefined symbol: <name>`; an `__atomic_*` name gets N2's portable line,
    `>>> an atomic operation (libatomic's interface), which msil64-unknown-dotnet does not
    provide yet`;
  - `-l<name>` searches each directory for `<name>.dll`, then `lib<name>.dll`, then
    `lib<name>.a`, an assembly before an archive unless `-Bstatic` (the host triples keep
    static-first);
  - a `-shared` output exports every default- or protected-visibility definition, plus the
    symbols that the new options `--export=<sym>`, `--export-if-defined=<sym>` and
    `--export-list=<file>` name (also hidden ones; `--export` and `--export-list` extract the
    archive member that defines the name, as `-u` does, and override `--exclude-libs`; a missing
    one is `symbol exported via --export not found: <sym>`). The options exist on every triple;
  - the C runtime identity is `c` for the `--shared` output named `c` and for an output that
    links `-lc`, else `none`; the name `c` is reserved for that library (T-P14), an output that
    has a referenced assembly's simple name is T-P13, and a static C library (an archive whose
    index defines `__llvm_libc_errno`) is T-P11.

  `'<msil>Main'` keeps the host shape until P-2 (argv from `Environment.GetCommandLineArgs`,
  `main`'s result as the exit code). The link-info record's triple key keeps portable objects
  and assemblies apart from host ones; no record minor was taken.
- **The texts (plan 5.18, shared texts).** `<f>`, `<file>` and the like stand for the names in
  the message:

  | Text | Where | Message |
  |---|---|---|
  | T-P1 | backend, PE writer, msil-ld | `target 'msil32-unknown-dotnet' is not supported yet: only msil64-unknown-dotnet is implemented` |
  | T-P2 | backend, msil-ld | `'<f>' is declared with import module '<module>', which msil64-unknown-dotnet does not support: the portable target binds no native code` |
  | T-P3 | `-S`, llc | `function '<f>' is not defined in this module: standalone text for msil64-unknown-dotnet imports nothing (link with msil-ld)` |
  | T-P4 | msil-ld | `'<file>' is a native library, which msil64-unknown-dotnet cannot link: the portable target binds no native code` |
  | N6 | msil-ld, after `undefined symbol: <name>` | `>>> a C library function that the C library c.dll (msil64-unknown-dotnet) does not provide` when an input named `c.dll` takes part, else `>>> a C library function; link the managed C library c.dll (-lc)` |
  | T-P6 | backend, msil-ld | `constructor '<f>' takes arguments, which msil64-unknown-dotnet does not pass` |
  | T-P7 | backend, msil-ld | `null constructor slot in '<section>' of '<file>': msil64-unknown-dotnet calls every slot` |
  | T-P8 | backend, msil-ld | `section '<name>' is not supported for msil64-unknown-dotnet: <reason>`, where `<reason>` is `the portable target runs no destructor sections` (`.fini_array`, `.dtors`), `the portable target has no pre-initialization stage` (`.preinit_array`) or `the portable target runs constructors only from .init_array` (`.ctors`, `.CRT$X*`) |
  | T-P9 | clang driver | `'-static' is not supported for 'msil64-unknown-dotnet' yet: the managed C library links only as the shared assembly c.dll` |
  | T-P10 | the guard, at run time | `<assembly> is built for msil64-unknown-dotnet and needs a 64-bit .NET process; this process is 32-bit`, and `<assembly> is built for msil64-unknown-dotnet and needs a little-endian .NET process` |
  | T-P11 | msil-ld | `the C library cannot be linked statically for msil64-unknown-dotnet yet: link the shared C library c.dll (-lc)` |
  | T-P12 | msil-ld, every triple | `'<file>' is a <format> CIL object for machine <machine>, which <triple> does not link (it links <format> objects for machine <machine>)` (`PE32` or `PE32+`, the machine in hex) |
  | T-P13 | msil-ld | `output assembly '<name>' has the simple name of the referenced assembly '<file>': the .NET host can load one in place of the other` |
  | T-P14 | msil-ld | `the assembly name 'c' is reserved for the C library on msil64-unknown-dotnet: only a --shared link may produce c.dll` |

  There is no T-P5. `-fshort-wchar`, `-mcpu=` other than `generic`, `-march=` and
  `-mlong-double-*` are clang's `unsupported option '<option>' for target
  'msil64-unknown-dotnet'`.
- **What stays loud on msil64, and until when (plan 5.18.9).** Every row is a named error,
  never a wrong result:

  | Feature | Loud until | Then |
  |---|---|---|
  | Any C library function | P-1b: `undefined symbol` with N6's `link the managed C library c.dll (-lc)` | `c.dll`'s freestanding entry points |
  | OS-dependent C library functions (stdio streams, `printf`, `malloc`, `exit`, `abort`, `getenv`, `time`, clocks, ...) | P-2: absent from `c.dll` (N6's `does not provide` line) | P-2's OS layer over the base class library |
  | `localtime`, `localtime_r`, `ctime`, `mktime`, `strftime` | P-2: absent (they would answer in UTC) | P-2 |
  | `atexit`, `at_quick_exit`, `__cxa_atexit`, `__cxa_finalize`; C++ static destructors, `__attribute__((destructor))` | P-2: absent; `llvm.global_dtors` keeps Phase 2's error; `__cxa_atexit` and `__dso_handle` are undefined symbols | P-2: `__cxa_atexit` in `c.dll`, msil-ld's `__dso_handle`, destructors lowered to `__cxa_atexit` |
  | `hsearch`, `hcreate`, `hcreate_r` | P-2: absent | P-2 |
  | `rand`, `srand` | P-3: absent | P-3 |
  | Sized atomics (1-8 bytes) | M30: `__atomic_*` calls, undefined with N2's portable line | M30's inline lowering |
  | Lock-path atomics (16-byte, generic, misaligned) | P-3: undefined with N2's portable line | P-3 |
  | User `thread_local` | M31: Phase 2's error | M31, under the Dotnet rule set |
  | Threads (`pthread_*`, `thrd_*`) | P-3: absent | P-3 |
  | `-static` | P-3: T-P9 and T-P11; the sysroot holds no `libc.a` | P-3: the static C library with the shared C state |
  | setjmp/longjmp | M27: N4 for an object's call, T-P3 in whole-program text | lowered since M27, with the signal mask; a `sigsetjmp` site whose mask is not the constant 0 references `sigprocmask`, `undefined symbol` with N6's line until a signal design; first tested by MC-1 ("setjmp and longjmp (M27)" below) |
  | Cyclic dynamic allocas, `__builtin_frame_address` | M32: M26's error | M32's shadow stack |
  | `strsignal`, `signal.h`, `raise`, `sigprocmask` | absent until a signal design | |
  | fenv (`fe*`) | absent (`math_errhandling` is `MATH_ERRNO` only) | no step plans it |
  | Managed calls from C | work since MC-1, through the built-in table only until P-2's links pass `--reference` | the fuller managed calls after Phase 3 ("Managed calls from C and C++ (MC-1)" below) |
  | .NET references in C (`T ^`) | work since R-a as on the host triples, with the same refusals (function addresses and function pointers with references among them, T-R11, T-R12), and through the built-in table only until P-2's links pass `--reference` | R-b, which may lift the function-address refusals on the portable triples through a managed `calli` ("Real .NET references in C (R-a)" below) |
  | `msil32-unknown-dotnet` code generation and links | P-4: T-P1 (MC-1's T-M19 text names `msil64-unknown-dotnet` there) | P-4 |
  | Native libraries and import attributes (T-P4, T-P2); constructors with arguments, null slots and the T-P8 sections; `-S` externals (T-P3); inline assembly with operands or text, architecture intrinsics; `__float128`, `-mlong-double-*`, `-fshort-wchar`; running in a 32-bit or big-endian process (T-P10) | permanent | |

  Variadic definitions and calls work from P-1a; native-callable function pointers and M28's
  thunks never apply, because portable function pointers are managed.
- **Known limits (until P-2).**
  - *argv bytes depend on the host.* `'<msil>Main'` keeps the host shape in P-1a and P-1b
    (plan 5.18.5 LR11), so it converts each argument with `Marshal.StringToHGlobalAnsi`, and the
    same portable image hands `main` different bytes on different hosts. On Windows (.NET 10
    and the .NET Framework) they are the ANSI code page's: `é` is `0xE9`, and a character
    outside the code page, such as `Ω`, becomes `?` and is lost. On Linux .NET they are UTF-8:
    `é` is `0xC3 0xA9`. Plan 5.19.10 (P-2) expects UTF-8 argv from 5.18's trailer, so the
    entry point's P-2 shape (LR11) must change the encoding; until then a portable program
    that must behave the same everywhere uses ASCII arguments only.
- **The helper archive (plan 5.18.8).** `python msil/utils/build/build-builtins.py --triple
  msil64-unknown-dotnet` builds `<resource dir>/lib/msil64-unknown-dotnet/libclang_rt.builtins.a`
  (88 sources, 207,556 bytes at P-1a), the path `-print-libgcc-file-name` prints; the triple is
  in neither the default set nor `--all`, and `--check` covers it only when named. compiler-rt's
  `int_lib.h` takes the alias branch for `__dotnet__` too (an upstream hook); `sources.txt` gives
  `int_util.c` and the `-ftrapv` helpers the glob `*-linux-*,*-unknown-dotnet`; the archive has
  the f16, bf16, complex, `powi` and 32- and 64-bit integer and soft-float helpers, never
  `msil_longdouble.c`, `atomic.c`, a `*ti*` source or a host family, and, without `__ELF__`, no
  `__cmpdf2`/`__cmpsf2` aliases (the backend compares inline). Members are hidden, so every
  portable `-shared` output keeps its own copy.
- **The harness and the legs (plan 5.18.10).** `--param msil_triple=msil64-unknown-dotnet` runs
  lit for the portable triple (features `msil-triple-portable`, `msil-triple-msil64`; no native
  triple, so no native oracle and no hosted mode); every run probes `msil-portable` (the build
  links a freestanding portable program), `msil-portable-builtins` (the archive) and, on
  Windows, `msil-dotnet-x86` (the 32-bit .NET 8 and .NET 10 hosts and the 32-bit Framework).
  `msil_require_portable=1` and `msil_require_x86=1` turn their absence into configuration
  errors. `msil/test/Portable/00-freestanding` holds thirteen self-checking programs (fourteen
  since FX-2, whose `memset-loop` is the portable copy of `M3/15-memory/memset-loop.test`) whose
  expected files are hand-written `[exit 0]` under plan 5.17.4's portable allowance
  (`msil/test/README.md`); under a host triple they are UNSUPPORTED, and `gate-select.py`
  leaves `Portable/` out of the expected-file checks. `msil-run.py` gained `--runtime-major N`
  (a runtimeconfig for `Microsoft.NETCore.App` N.0.0 with `rollForward` `LatestPatch`) and
  `--set-32bitreq IN OUT`. The legs `portable-smoke` (objects on .NET 10, also with
  `TieredCompilation=0`, the .NET Framework direct start and the 32-bit starts) and
  `portable-smoke-wsl` (WSL .NET 10) carry the tag `Portable`, never `Exit`: `lit-legs.ps1
  -Portable`, `lit-legs.sh --portable` and `run-m1-gate.ps1 -Portable` select them, and each
  first builds the portable archive (stamped; log `build/lit-results/<leg>.setup.log`). No
  Phase 3 milestone gate and not the exit gate runs them.

Tests in the tree after P-1a: `llvm/test/CodeGen/MSIL` 157 (new: `portable-basic.ll`,
`portable-errors.ll`, `portable-libcalls.ll`, `portable-sections.ll`, `portable-triples.ll`,
`portable-varargs.ll`),
`llvm/test/Transforms/ExpandVariadics/msil-abi.ll` (a portable RUN line),
`clang/test/CodeGen/MSIL` 28 (new: `portable-abi.c`, `portable-cxx.cpp`,
`portable-undefined.c`), `clang/test/Preprocessor/init-msil-portable.c`,
`clang/test/Driver/msil-dotnet.c`, `lld/test/MSIL` 131 (new: `portable-ctors.test`,
`portable-exports.test`, `portable-guard.test`, `portable-identity.test`,
`portable-libc-static.test`, `portable-libsearch.test`, `portable-link.test`,
`portable-machine.test`, `portable-startstop.test`; `bcl-reference-option.test` and the
`--print-bcl-table` pins re-pinned), `msil/test/Portable` 13, `msil/test/harness` 154 (81 at
the top level, `legs/` 29, `portable/` 6; new: `mscorlib-safe.test`, `portable/lit-config.test`,
`portable/x86-runner.test`, `portable/clibrary-names.test`, `portable/update-expected.test`,
`portable/skip-lines.test`, `portable/corpus-o1.test`, `legs/portable-tag.test`,
`legs/portable-tag-sh.test`), `CLITests` with 461 tests (7 new: 3 of `CLIPEWriterTest`, 2 of
`CLITrailerTest`, 2 of `CLIImageLayoutTest`), and new MSIL cases of `TripleTest`
(`TargetParserTests`) and `TargetRegistry` (`MCTests`).

### The managed C library c.dll (P-1b)

P-1b (plan section 6, P-1b) gives the portable triple its C library, stage 1 of plan contract
5.19: the fork's own LLVM libc (`libc/`), built by llvm-libc's CMake for
`msil64-unknown-dotnet` and linked by `msil-ld` into the shared library assembly `c.dll`. Stage
1 is the freestanding part of the library only: every function that needs an operating system
is absent, never a stub (plan 5.19.1 rule 2). A portable program now includes the C headers and
links `c.dll` by default (the driver's `-lc`); it still has no output channel, because stdio
comes with P-2, so it formats into buffers and reports through its exit status
(GettingStarted.md, "The portable target"). No source file of LLVM, clang or lld changed, and
the host triples' behaviour is unchanged.

- **What ships (plan 5.19.4).** 529 C functions, the measured freestanding closure: every
  candidate entry point whose object and support objects reference no heap, atomics, exit
  path, clock, `FILE` stream, environment, signal names or hash-table global. By header:
  `complex.h` 16, `ctype.h` 30, `inttypes.h` 6, `locale.h` 6 (`duplocale`, `freelocale`,
  `localeconv`, `newlocale`, `setlocale`, `uselocale`: the C locale only, so the `*_l`
  functions ignore their `locale_t`), `math.h` 235 (no f16, bf16, f80 or f128 function), `search.h`
  7 (`insque`, `lfind`, `lsearch`, `remque`, `tfind`, `twalk`, `twalk_r`), `stdbit.h` 70,
  `stdio.h` 4 (`snprintf`, `sprintf`, `vsnprintf`, `vsprintf`: buffers only), `stdlib.h` 37
  (`strto*`, `ato*`, `strfrom*`, `qsort`, `qsort_r`, `bsearch`, `abs`, `div` and their
  siblings, the multibyte functions, `a64l`, `memalignment`), `string.h` 39,
  `strings.h` 12, `time.h` 5 (`asctime`, `asctime_r`, `difftime`, `gmtime`, `gmtime_r`),
  `wchar.h` 46 and `wctype.h` 16. The installed headers are `assert.h`, `complex.h`, `ctype.h`,
  `errno.h`, `features.h`, `float.h`, `inttypes.h`, `limits.h`, `locale.h`, `math.h`,
  `search.h`, `setjmp.h`, `stdbit.h`, `stdckdint.h`, `stdint.h`, `stdio.h`, `stdlib.h`,
  `string.h`, `strings.h`, `time.h`, `uchar.h`, `wchar.h` and `wctype.h`, generated by
  llvm-libc, so each declares only the shipped functions; `fenv.h`, `pthread.h`, `signal.h`,
  `threads.h` and the POSIX headers are not installed. Every exported function is declared by
  an installed header: `iscanonical`, `iscanonicalf`, `iscanonicall`, `issignaling`,
  `issignalingf`, `issignalingl` and `l64a` build upstream but are not shipped, because
  llvm-libc's `math.yaml` and `stdlib.yaml` declare none of them, so no installed header would
  reach them (and `l64a` also answers wrongly: `l64a(0)` gives six padding characters where
  POSIX requires an empty string); a later stage may add them once a header declares them.
  The configuration
  (`libc/config/dotnet/config.json`): errno mode `LIBC_ERRNO_MODE_EXTERNAL`, thread mode
  `LIBC_THREAD_MODE_SINGLE`, printf with floating point, index mode, `%n`, `%m` and wide
  characters (no fixed point, no `_BitInt`, no `*_modular` variant), scanf with floating point
  and index mode, `strtod`'s Eisel-Lemire and Clinger fast paths, quick-sort `qsort`, math
  `LIBC_MATH_NO_EXCEPT | LIBC_MATH_ASSUME_ROUND_NEAREST_ONLY` only (so the math functions keep
  errno and stay correctly rounded), null checks on, no stack protector. Release builds define
  `NDEBUG`, so no shipped function reaches `LIBC_ASSERT`. A debug build (without `NDEBUG`)
  fails to link by construction, not by a test: `LIBC_ASSERT` then calls `write_to_stderr` and
  `internal::exit`, which only have declarations for dotnet (`OSUtil/dotnet/io.h` and the
  generic `OSUtil/exit.h`) and no definition, so the `c.dll` link reports them as undefined
  symbols. The P-1b gate's step 8 proves only that the release archive `libc.a` references
  neither.
- **What is absent, and why (plan 5.19.4, 5.19.16).** `libc/config/dotnet/msil64/entrypoints.txt`
  names each absent candidate in a comment with its reason and the step that brings it:

  | Absent | Why | Comes with |
  |---|---|---|
  | `malloc`, `calloc`, `realloc`, `free`, `aligned_alloc`, `strdup`, `strndup`, `wcsdup`, `tsearch`, `tdelete`, `tdestroy`, `asprintf`, `vasprintf`, `sscanf`, `vsscanf` | no heap | P-2 |
  | `exit`, `_Exit`, `quick_exit`, `abort`, `atexit`, `at_quick_exit`, `__cxa_atexit`, and `assert` without `NDEBUG` (`__assert_fail`) | no exit path | P-2 |
  | the stdio streams (`printf`, `puts`, `fopen`, ..., the wide stream functions, `fwide`) | no `FILE` layer | P-2 |
  | `getenv`, `setenv`, `time`, `clock`, `clock_gettime`, `timespec_get`, `tzset` | no environment or clock | P-2 |
  | `localtime`, `localtime_r`, `ctime`, `ctime_r`, `mktime`, `strftime`, `strftime_l` | they would answer in UTC (brief Q18 (a)) | P-2 |
  | `hcreate`, `hsearch` and the rest of the `search.h` hash table | heap, and a raw `thread_local` | P-2 |
  | `rand`, `srand` | atomics (`__atomic_*_8`) | P-3 |
  | `pthread_*`, `thrd_*`, `mtx_*`, `cnd_*`, `call_once` | threads | P-3 |
  | `strsignal`, `signal`, `raise`, `sigprocmask` | no signal design (brief Q21 (a)) | a signal design |
  | the 16 `fe*` functions | they would succeed silently and `fetestexcept` would always answer 0: the CLR has no floating-point status (brief Q20 (a)) | no step plans them |
  | `swprintf`, `strptime` | upstream stubs that only fail (`ENOSYS`; a null pointer) | when upstream implements them |
  | `memset_explicit` | its `asm` statement has an operand, which the portable triple refuses (P-1a) | no step plans it; it may be appended (plan 5.19.7) once the portable triples accept that operand |
  | `acosh`, `asinh`, `atanh`, `erf`, `lgamma`, `lgamma_r`, `tgamma`, `tgammaf`, `powi`, `powif` | no generic implementation in llvm-libc | upstream |

  Some objects are declared and absent too: llvm-libc's header generator writes a header's yaml
  `objects` whatever `entrypoints.txt` lists, so the installed `stdio.h` declares
  `extern FILE *stdin`, `stdout` and `stderr`, `time.h` declares `daylight`, `timezone` and
  `tzname`, and `errno.h` declares `program_invocation_name` and
  `program_invocation_short_name`, and `c.dll` defines none of them. A use compiles, unlike an
  absent function, and fails at link time with `msil-ld`'s plain `undefined symbol: stdout`
  (an undefined data reference gets no N6 line and no native binding). `stdin`, `stdout` and
  `stderr` become lvalue macros over exported accessors at P-2 (plan 5.19.6, 5.19.9).

  Some `<math.h>` macros of C are missing or fail to compile, because the installed `math.h`
  is upstream llvm-libc's. It lacks C99's comparison macros `isgreater`, `isgreaterequal`,
  `isless`, `islessequal`, `islessgreater` and `isunordered`, so a use is clang's `call to
  undeclared function 'isgreater'` error; clang's builtins `__builtin_isgreater`,
  `__builtin_isgreaterequal`, `__builtin_isless`, `__builtin_islessequal`,
  `__builtin_islessgreater` and `__builtin_isunordered` are the workaround. C23's
  `iscanonical` and `issignaling` macros (`llvm-libc-macros/math-function-macros.h`, as upstream
  ships it) expand to the functions above, which no header declares and `c.dll` does not
  export, so a use is an undeclared-identifier compile error too. `absent.test` pins the
  missing comparison macros.

  `setjmp.h` declares `setjmp`, `longjmp`, `sigsetjmp` and `siglongjmp`, and nothing defines
  them: the compiler lowers the calls (since M27; until then a call was `msil-ld`'s `'setjmp'
  cannot be bound to a native library: setjmp and longjmp are lowered by the compiler`).
- **How an absent function fails (plan 5.19.1 rule 2).** Through the installed headers it is
  undeclared, so C99 and later stop at clang's `call to undeclared library function 'malloc'
  with type 'void *(__size_t)' ...; ISO C99 and later do not support implicit function
  declarations` (clang's note to include `<stdlib.h>` does not help: that header does not
  declare it). Through the program's own prototype it is a link error with N6's line naming
  `c.dll`:

  ```
  msil-ld: error: undefined symbol: malloc
  >>> a C library function that the C library c.dll (msil64-unknown-dotnet) does not provide
  >>> referenced by main.o:(main)
  ```

  `assert` with `NDEBUG` unset is the exception: `<assert.h>` declares `__assert_fail`, so the program compiles and its link stops at `undefined symbol: __assert_fail` with the same N6 line (`absent.test`). A header that is not installed (`<fenv.h>`, `<pthread.h>`) is clang's `file not found`. No
  function traps, returns an error code or answers in UTC in place of a missing OS layer.
- **c.dll and its exports (plan 5.19.7).** The assembly and file name are `c` and `c.dll`, the
  export class is `c`, the assembly version is 1.0.0.0, and `c.dll` is not strong-named. It
  exports exactly the 530 names of `msil/lib/libc/msil64-unknown-dotnet.exports`: the 529
  functions and `__llvm_libc_errno`. `build-libc.py --write-exports` generates the list from the
  `TARGET_LIBC_ENTRYPOINTS` block of `entrypoints.txt`, and `--check-exports` compares it. The
  list is `c.dll`'s C ABI and append-only: a later step appends names and raises the version's
  minor, and never removes, renames or reorders one (`build-libc.py --check-append-only OLD
  NEW`, a gate step of every libc step). Every libc symbol is hidden in the objects (llvm-libc's
  hidden namespace plus `-fvisibility=hidden`); `msil-ld --export-list` forces the exports out,
  `__llvm_libc_errno` included, so no upstream visibility attribute changed. `c.dll` holds no
  P/Invoke and no module reference, references only `mscorlib`, and neither defines nor
  references `write_to_stderr` or `internal::exit`, which no release object of the shipped set
  needs (`llvm-cil-dump --stats-only`: no `ImplMap` or `ModuleRef` table, `AssemblyRef rows=1`).
  Programs call it through its symbol table as any `-shared` library (M22): a comparator that a
  program passes to `qsort` is called back across the assembly boundary by `calli`, `&strlen`
  is the same address in the program, in another library and in `c.dll`, and a `-shared`
  library's variadic call of `c.dll`'s `snprintf` works (M26).
- **errno (plan 5.19.5).** `errno` is llvm-libc's `(*__llvm_libc_errno())`; the function is
  defined in `libc/src/__support/OSUtil/dotnet/errno.cpp` over one cell and exported by
  `c.dll`, so the program, every `-shared` library and `c.dll` see the same errno. **Thread
  caveat, a documented exception to fail-loudly until P-3** (brief Q16 (a)): there is one cell
  for the whole process and nothing checks the calling thread, so a .NET host that calls
  `c.dll` from several threads races on errno silently, as it does on `strtok`'s state, the
  hidden `mbstate_t` of `mbrtowc` and its siblings, `setlocale` and the static results of
  `asctime` and `gmtime`. Until P-3 creates per-thread C state, `c.dll` is a single-threaded C
  library, as every `LIBC_THREAD_MODE_SINGLE` build of llvm-libc is; no loud check is possible
  before MC-1, and a per-call thread check would cost every C program.
- **The errno numbers (frozen at P-1b; brief Q15 (b)).** The portable triple takes llvm-libc's
  generic errno set, extended in place in
  `libc/include/llvm-libc-macros/generic-error-number-macros.h` with the 44 POSIX names it
  lacked and the aliases `EWOULDBLOCK` (= `EAGAIN`) and `EOPNOTSUPP` (= `ENOTSUP`): 82 names,
  80 numbers, plan 5.19.5's list. They equal Linux's numbers with two differences: **`EOVERFLOW`
  is 35 and `EDEADLK` is 75**, the other way round from Linux, because the generic set already
  gave 35 to `EOVERFLOW`. `ENOSYS` is 38, `ERANGE` 34, `EDOM` 33, `EILSEQ` 84. A program that
  prints or stores errno numbers must not assume Linux's for these two. The extension is an
  upstream change that every generic-family llvm-libc build (baremetal, GPU) sees; no existing
  number changed. `strerror`, `strerror_r`, `%m` and `%#m` name every number
  (`tables/dotnet_platform_errors.h`: the C and POSIX tables plus `ENOTBLK`), and an unknown
  number gives `Unknown error <n>`.
- **The frozen C ABI (plan 5.19.6, frozen at P-1b's commit).** With P-1a's data model (the
  table above, frozen for msil64 too), these libc items never change again:

  | Item | msil64 |
  |---|---|
  | errno | `(*__llvm_libc_errno())`, the numbers above |
  | `wint_t`, `WEOF` | `int`; `WEOF` is `-1` of type `int`, `WINT_MIN` and `WINT_MAX` are `INT_MIN` and `INT_MAX` |
  | `time_t` | `int64_t` |
  | `struct timespec` | `tv_sec`, then `tv_nsec` at 8: 16 bytes |
  | `struct tm` | the nine ISO fields (offsets 0-32), `long tm_gmtoff` at 40 and `const char *tm_zone` at 48: 56 bytes, aligned 8; `gmtime` stores 0 and `"GMT"` |
  | `clock_t` | `long`, 8 bytes |
  | `mbstate_t` | 8 bytes, aligned 4 |
  | `MB_CUR_MAX` | 4, equal to `MB_LEN_MAX`: `c.dll`'s C locale stores UTF-8, so `wctomb`, `wcrtomb` and the `wcs*tombs` functions write up to 4 bytes per character (a `__dotnet__` branch of `stdlib-macros.h`; other targets keep upstream's 1) |
  | `div_t`, `ldiv_t`, `lldiv_t`, `imaxdiv_t` | 8, 16, 16 and 16 bytes, `quot` first |
  | `locale_t`, `LC_*`, `struct lconv` | a pointer; `LC_CTYPE` 0 .. `LC_MESSAGES` 5, `LC_ALL` 6; `struct lconv` 96 bytes, aligned 8 |
  | `FILE` | an incomplete type |
  | `jmp_buf`, `sigjmp_buf` | opaque, 200 bytes, aligned 8, with room for plan 5.15.4's MSJ1 prefix at 0-15, the mask flag at 64 and the saved mask at 72 (M27) |
  | `setjmp`, `longjmp`, `sigsetjmp`, `siglongjmp` | declared, never defined |

  `math_errhandling` is `MATH_ERRNO` alone (no `MATH_ERREXCEPT`: the CLR has no floating-point
  exception flags, brief Q20 (a)); `log(0)` sets `ERANGE` and `log(-1)` `EDOM`.
  Two deviations inherited from upstream llvm-libc remain: `sqrt`, `sqrtf` and `sqrtl` of an
  argument less than zero (`-inf` included; `-0` is no error) return a NaN without setting
  `EDOM`, and `pow` (like `powf`) of a zero base and a negative exponent sets `EDOM` where C17
  7.12.1p4 calls it a pole error, which sets `ERANGE`. With no `MATH_ERREXCEPT` channel on the
  CLR, nothing else reports these two errors, so they are listed here to keep
  `math_errhandling` honest; `msil/test/Portable/01-libc/math-bits.test` pins both.
- **The empty `libm.a` (brief Q14 (a)).** The math functions are in `c.dll`. So that build
  systems that pass `-lm` link, the sysroot holds a `libm.a` that is an archive with no members
  (the 8 bytes `!<arch>\n`) and defines nothing; a program linked with `-lm` takes its math from
  `c.dll`.
- **Deployment (brief Q22 (a)).** The driver links `c.dll` from the sysroot, and the program
  records a reference to the assembly `c`, version 1.0.0.0. Running it needs `c.dll` in the
  application directory, and copying it there is the user's or the build system's job, as the
  C# compiler leaves references to the build system; the toolchain writes no `c.dll` beside its
  output. A program started without it stops with an unhandled
  `System.TypeInitializationException` of `<Module>` whose inner exception is
  `System.IO.FileNotFoundException: Could not load file or assembly 'c, Version=1.0.0.0, ...'`,
  on .NET and on the .NET Framework. Modern .NET loads a newer `c.dll` for an older program and
  refuses an older one; the .NET Framework does not compare the versions of an assembly that is
  not strong-named, so there a missing export is a `MissingMethodException` when the caller is
  compiled.
- **No static C library before P-3 (plan 5.19.8).** Three loud layers: the driver refuses
  `-static` (T-P9); the sysroot holds no `libc.a`, so `-Wl,-Bstatic -lc` and `-l:libc.a` find
  nothing; and `msil-ld` refuses the intermediate archive that `c.dll` is linked from,
  `<build>/runtimes/msil64-unknown-dotnet/libc/lib/libc.a`, whose index defines
  `__llvm_libc_errno`, when a program takes any member of it, by path or through `-L` (T-P11,
  `the C library cannot be linked statically for msil64-unknown-dotnet yet: link the shared C
  library c.dll (-lc)`): a static copy would have its own errno and statics.
- **The build (plan 5.19.3).** `python msil/utils/build/build-libc.py`
  ([msil/utils/build/README.md](../../../msil/utils/build/README.md)) configures llvm-libc's
  CMake from `runtimes/` in a tree of its own, `<build>/runtimes/msil64-unknown-dotnet`
  (`LLVM_ENABLE_RUNTIMES=libc`, `LLVM_LIBC_FULL_BUILD=ON`, `LIBC_TARGET_TRIPLE=msil64-unknown-dotnet`,
  `LLVM_DEFAULT_TARGET_TRIPLE=msil64-unknown-dotnet`, the build's clang, `llvm-ar` and
  `msil-ld`, `CMAKE_BUILD_TYPE=Release`, `-fvisibility=hidden`),
  builds it, adds the errno provider's object to `libc.a` (llvm-libc's archive rule does not
  follow the header library that would pull it in), links `c.dll` with `msil-ld --shared
  --export-list=msil/lib/libc/msil64-unknown-dotnet.exports --exclude-libs=ALL
  --assembly-version=1.0.0.0` and the portable helper archive, and installs the headers,
  `c.dll` and the empty `libm.a` into the sysroot
  `<build>/lib/clang-runtimes/msil64-unknown-dotnet` (`include/` and
  `lib/msil64-unknown-dotnet/`) with a stamp, which also hashes the intermediate `libc.a` and
  clang's resource headers, so a missing or changed archive or resource header reruns the
  build and fails `--check`. `c.dll`'s reproducibility is gated: the P-1b gate
  checks it with `build-libc.py --check-reproducible DIR`, which relinks it from the
  intermediate `libc.a` and the portable helper archive with the installed link's arguments and
  requires a byte-identical result, while the compiles' determinism is covered by P-1a's double
  build of the portable `clang_rt.builtins` (the same clang and `llvm-ar`). The libc's
  CMake finds its configuration from the triple: `LLVMLibCArchitectures.cmake` maps the arch
  `msil64` and reads the OS `dotnet` from the triple's last component, so it loads
  `libc/config/dotnet/config.json` and `libc/config/dotnet/msil64/`. No `LIBC_CONFIG_PATH` is
  passed: one naming `config/dotnet/msil64` would skip `config.json`, and `entrypoints.txt`
  stops such a configure. A whole build (the configure, 658 build steps, the link and the install)
  took 3 minutes 32 seconds on the development host. `build-libc.py` is no CI build row: the portable legs run it as their second setup
  step, after the portable helper archive, and the P-steps' gates run it explicitly.
- **The upstream libc changes (plan 5.19.14).** Thirteen upstream files change, each with an `#elif`
  or `||` branch keyed on dotnet's own macros (`LIBC_TARGET_OS_IS_DOTNET` from `__dotnet__`,
  `LIBC_TARGET_ARCH_IS_MSIL` from `__msil64__` or `__msil32__`, or `__dotnet__` and `__msil64__`
  in the public headers), never on `__MSIL__` or `__ELF__`, with two exceptions: the
  generic errno names, which every generic-family build sees, and
  `libc/src/locale/uselocale.cpp`, an unconditional defect fix that every llvm-libc target
  sees, so that `uselocale` returns the
  previous locale (`LC_GLOBAL_LOCALE` while none was set) and stores its argument only when it
  is not null, as POSIX requires (llvm-libc's own `locale_test.cpp` already treats the result
  as the old locale). The files: `os.h`, `architectures.h`,
  `LLVMLibCArchitectures.cmake`, `generic-error-number-macros.h`, `platform_errors.h`,
  `OSUtil/io.h` (to a dotnet `io.h` that declares `write_to_stderr` and defines nothing),
  `math-macros.h` (`math_errhandling`), `stdlib-macros.h` (`MB_CUR_MAX` 4 under `__dotnet__`),
  `__jmp_buf.h` (msil64 only; msil32 keeps the `#error`
  until P-4), `struct_tm.h`, `time_utils.h`, `fenv_t.h` (an opaque msil branch, only so
  that FPUtil compiles: no fenv function is an entry point and `fenv.h` is not installed,
  brief Q20 (a)) and `uselocale.cpp`. Each has a `hook` block in
  `msil/utils/upstream-hooks.txt` with `none llvm-libc's tests are not built by the fork` and
  the `01-libc` test that pins it, and each of the seven new files
  (`libc/config/dotnet/config.json`, `msil64/entrypoints.txt` and `msil64/headers.txt`,
  `libc/src/__support/OSUtil/dotnet/io.h`, `errno.cpp` and `CMakeLists.txt`, and
  `libc/src/__support/StringUtil/tables/dotnet_platform_errors.h`) a `fork-only` line. An
  upstream merge rebuilds the portable libc and runs P-1b's tests.
- **The tests.** `msil/test/Portable/01-libc` (18 tests) runs self-checking programs against
  the installed sysroot on .NET 10, .NET 10 with `TieredCompilation=0`, a .NET Framework 4.8
  direct start and WSL .NET 10, with `c.dll` copied beside each image: the conversions and
  errno, errno across three assemblies, comparators called from `c.dll`, `&strlen` identity,
  math against correctly rounded bit patterns, the printf core, variadic calls across
  assemblies, the string, ctype, wchar and other families, every errno message, the frozen ABI
  as `_Static_assert`s, `-lm`, P-0's probe programs re-run on msil64, the absent functions in
  both forms (with the missing comparison macros), and `c.dll` itself (ILVerify, jitall and its
  listing); two more compile only: every exported name declared by an installed header, and
  P-1b's header hooks invisible to `x86_64-unknown-none`, `riscv32-unknown-elf` and
  `powerpc-unknown-elf`. `msil/test/Portable/90-loud`
  (5 tests) pins the texts that stay until P-3: T-P9 and the missing sysroot `libc.a`, T-P11 on
  the real archive, N2 for lock-path atomics, N6 for `pthread_create` and `thrd_create`, and
  T-P4 for a native `.so`. lit's `--param msil_portable_sysroot=<dir>` (default: the build's
  sysroot), the feature `msil-portable-sysroot` (required under `msil_require_portable=1`) and
  `%{msil_portable_libc_cflags}` (`--sysroot=<dir>`) serve them (`msil/test/README.md`).

Tests in the tree after P-1b: `llvm/test/CodeGen/MSIL` 158 (new: `portable-cxx-libc.ll`,
llvm-libc's C++ shapes at -O0 and -O2: the `LLVM_LIBC_FUNCTION` aliases, COMDAT inline
functions, the hidden `__llvm_libc_errno` declaration and its provider, in objects and
whole-program text; `portable-varargs.ll` now pins `va_copy`'s 8 bytes), `lld/test/MSIL` 133
(new: `portable-forced-export.test`, the hidden provider exported only through
`--export-list` in `c.dll`'s own link, and `portable-import-module.test`, T-P2 for bitcode
inputs and for CIL objects; `portable-link.test`, `portable-guard.test`,
`portable-machine.test` and `portable-identity.test` pin their texts whole),
`clang/test/Preprocessor/init-msil-portable.c` (now also `__BITINT_MAXWIDTH__` and the
`__FLT16_*` macros), `clang/test/Driver/msil-dotnet.c` (no host include directory, and PV5's
whole text), `msil/test/Portable` 36 (13 + 18 + 5) and `msil/test/harness` 156 (83 at the top
level; new: `build-libc.test`, `build-libc.py`'s self-test, usage errors and `--check` on an
empty build directory, and `libc-exports.test`, `--check-append-only` on synthetic lists,
`--check-exports` and the checked-in list against the absent families; `legs/describe.test`,
`legs/describe-sh.test`, `legs/portable-tag.test` and `legs/portable-tag-sh.test` cover the
legs' second setup step).

### setjmp and longjmp (M27)

M27 (plan section 6, M27) implements plan contract 5.15.4, `setjmp` and `longjmp` (Design.md
4.6; Phase 3 decisions R8 and R11), on the host triples, and gives the backend IL exception
clauses once, for M28's thunk filter, M32's fault clauses and MC-1's `msil_catch` to reuse. A
module without a reference to the `setjmp` family is left untouched and keeps its IL
(`il-snapshot.py --compare` of `msil/test/M1` and `llvm/test/CodeGen/MSIL` against HEAD's IL):

- **The model (E1).** `MSILLowerSjLj` (`llvm/lib/Target/MSIL/MSILLowerSjLj.cpp`, pass
  `msil-lower-sjlj`, 'MSIL Lower setjmp and longjmp'), at slot P8 of the canonical IR pipeline
  between ExpandVariadics (P7) and `MSILLowerDynamicAlloca` (P9), adapted from the Emscripten
  half of WebAssembly's `WebAssemblyLowerEmscriptenEHSjLj.cpp` at `1838cefa99c0`, rewrites every
  function that calls `setjmp`. Each call after a `setjmp` site that may `longjmp` goes through
  an internal wrapper whose whole body is an IL `.try` with a fixed filter. `longjmp` becomes
  the per-module helper `__msil_longjmp`, which arms a status block `{i32 label, i32 val}` in
  the target frame, named by a 16-byte prefix of the `jmp_buf`, and throws
  `System.Runtime.InteropServices.ExternalException(null, (int)<status block>)`. The filter of
  the wrapper whose block is armed accepts it; that wrapper returns, and its caller branches to
  its dispatch block, which reads `val`, disarms the block, restores the stack
  (`llvm.stackrestore` of the site's `llvm.stacksave`, which `MSILLowerDynamicAlloca` (P9)
  deletes under H0 until M32's shadow stack, since no dynamic alloca that a `longjmp` can
  re-enter compiles before then) and, after a `sigsetjmp` site, the
  signal mask, and continues after the site with `val` as `setjmp`'s result. No exception type
  is shared between assemblies: the protocol is the BCL type, the `HResult` and the prefix.
  Nothing is keyed by the buffer's address, so a jump through a `memcpy`'d buffer works. The
  signal mask is the exception: the restore block of a mask-saving site reads offsets 64 and
  72 through the buffer its `sigsetjmp` or `__sigsetjmp` call received, not through the one
  passed to `siglongjmp` (the status block stays `{i32 label, i32 val}`), so a jump through a
  copy restores the mask the original buffer holds at the time of the jump, where glibc
  restores the copy's. The two differ only when the original is changed after the copy
  (cleared, or filled again by a site that saves no mask). SSA is rebuilt
  (`SSAUpdaterBulk`), so no value is demoted. After a `longjmp` the values held in memory keep
  their latest value: volatile locals, address-taken locals and globals. A non-volatile local
  modified between the `setjmp` and the `longjmp` has an indeterminate value, as C17
  7.13.2.1p3 says: at `-O1` and above it can show its value from before the `setjmp`, because
  the SSA values on the edge from the site to its continuation come from code that is already
  promoted (a local set to 2 after the site and printed after the jump prints 2 at `-O0` and 1
  at `-O2`). Tests check only volatile or unmodified locals after a `longjmp` (plan 5.17.13).
  A dynamic alloca or VLA that a `longjmp` can re-enter, that is, one after a `setjmp` site
  with a wrapped call, counts as one that can repeat within one call: it is the error `a dynamic
  stack allocation that can repeat within one call (a VLA or alloca in a loop) is not supported
  for MSIL yet` even with no loop in the source, until M32's shadow stack (H1).
- **The names.** `setjmp` sites are calls of `setjmp`, `_setjmp` (with one or two arguments: the
  second, `llvm.frameaddress(0)` on windows-msvc or `llvm.sponentry` on aarch64 Windows, is
  erased when nothing else uses it, so `setjmp` on windows-msvc no longer stops at
  `llvm.frameaddress is not supported for MSIL yet`), `__sigsetjmp`, `sigsetjmp`, `_setjmpex`
  and `_setjmp3`. Every call and every other use (a taken address) of `longjmp`, `_longjmp`,
  `siglongjmp` and `__longjmp_chk` becomes `__msil_longjmp`. Only declarations are intercepted.
- **The `jmp_buf` prefix**, which fits glibc's 200 bytes, the UCRT's 256 on x64, the 192 of
  arm64 and P-1b's opaque 200 on `msil64-unknown-dotnet`:

  | Offset | Size | Field | Written by |
  |---|---|---|---|
  | 0 | 4 | magic `0x314A534D` (`'MSJ1'`) | the `setjmp` site |
  | 4 | 4 | the site's label, 1..N within its function | the `setjmp` site |
  | 8 | 8 | the address of the function's status block | the `setjmp` site |
  | 64 | 4 | mask saved: the mask argument is not 0 (glibc's and musl's offset) | a `sigsetjmp` or `__sigsetjmp` site on a Linux or `*-unknown-dotnet` triple |
  | 72 | 128 | the saved signal mask, `sigprocmask(SIG_BLOCK, NULL, buf + 72)` | the same site, when its mask argument is not the constant 0 |

  The restore block of such a site calls `sigprocmask(SIG_SETMASK, buf + 72, NULL)` when offset
  64 is set, after a `siglongjmp` or a `longjmp` alike, as glibc's both do; only these sites
  reference `sigprocmask` (in standalone `-S` and llc text D14's undefined-function error).
- **The wrapped calls.** A call is wrapped when a site reaches it (computed before the rewrite,
  so a loop back to the site counts) and its callee may `longjmp`: every callee but intrinsics,
  inline assembly, the wrappers, `__msil_sjlj_throw`, calls the pass inserted, `willreturn`
  callees and the C library functions that `TargetLibraryInfo` knows and that take no function
  pointer (`strlen` is not wrapped; `qsort`, `signal`, `atexit`, `pthread_create` and the rest
  of the sjlj recon's callback list are, and so is `abort`, because a `SIGABRT` handler may
  `longjmp`). Calls of `__msil_longjmp` are wrapped too, so a function that longjmps to its own
  buffer catches its own throw. A direct call goes through `__msil_sjlj_invoke.<n>`, one per
  callee, call-site type, calling convention and set of copied call-site attributes (for a
  variadic callee, per argument list), an indirect one through `__msil_sjlj_invoke_ind.<n>`, one
  per call-site type, calling convention and set of copied call-site attributes, which takes the
  callee first (so a `byval` call and a plain-pointer call of the same IR type never share one); the two
  counters start at 0 in first-use order. A wrapper is `internal noinline` with
  `"msil-sjlj-invoke"="<index of the status parameter>"`; its parameters are the call's
  arguments with their attributes, then the status block's address, and its inner call keeps
  the call-site type and every call-site attribute (`"msil-fixed-arity"` included), while
  `noreturn` leaves the outer call. Operand bundles do not reach the wrapper, and an indirect
  wrapper drops `sret` from a parameter that the callee shifted past the second position. After
  a wrapped call the caller loads the status block's label and branches to the dispatch block
  when it is not 0; a function whose sites have no wrapped call still stores the prefix, and
  each of its sites returns 0.
- **The IL.** For each function with `"msil-sjlj-invoke"` the AsmPrinter writes (`[core]` is
  `[mscorlib]` in whole-program text and `[msil.bcl]`, which `msil-ld` binds, in CIL objects
  and object-form text; `<s>` is the status argument):

  ```text
    .try {
  @EH<f>_0:
    <the body; each return is [stloc R] leave @EH<f>_6, always the long form>
    } filter {
  @EH<f>_1:
    isinst [core]System.Runtime.InteropServices.ExternalException
    dup
    brtrue.s @EH<f>_2
    pop
    ldc.i4.0
    br.s @EH<f>_4
  @EH<f>_2:
    callvirt instance int32 [core]System.Exception::get_HResult()
    ldarg <s>
    conv.i4
    bne.un.s @EH<f>_3
    ldarg <s>
    ldind.i4
    ldc.i4.0
    cgt.un
    br.s @EH<f>_4
  @EH<f>_3:
    ldc.i4.0
  @EH<f>_4:
    endfilter
    } {
  @EH<f>_5:
    pop
    leave.s @EH<f>_6
    }
  @EH<f>_6:
    [ldloc R]
    ret
  ```

  `R` is an extra local of the IL return type of a value-returning wrapper, and `.maxstack` is
  at least 3. A CIL object holds the same clause (`llvm-cil-dump`: `.try L0 to L3 filter L3
  handler L20 to L22`). The filter tests `isinst`, not the exact type: a foreign exception fails the `HResult`
  test or finds the wrapper's own block unarmed.
- **The helpers** (plan 5.14.6 K4, made through the new `MSIL::getOrCreateModuleHelper`):
  `__msil_longjmp(ptr, i32)`, `linkonce_odr hidden` in a COMDAT, `noreturn`, without
  `unnamed_addr` because it replaces `&longjmp`, checks the magic, makes a value of 0 into 1,
  arms the target block (`val`, then `label`) and calls `__msil_sjlj_throw(status)`; a buffer
  without the magic calls `__msil_sjlj_throw(null)`, whose `HResult` 0 matches no filter, so
  the process ends on the unhandled `ExternalException`. `__msil_sjlj_throw(ptr)` has the IR
  body `unreachable` and the IL body `ldnull; ldarg.0; conv.i4; newobj instance void
  [core]System.Runtime.InteropServices.ExternalException::.ctor(string, int32); throw`
  (`.maxstack 3`), which the AsmPrinter writes. An assembly holds one copy of each (`msil-ld`
  keeps one COMDAT copy), so `&longjmp` compares equal across its objects; a `-shared` library
  exports neither, nor a wrapper.
- **IL exception clauses in the backend.** `MSILTargetStreamer::emitExceptionClause(Kind,
  TryBegin, TryEnd, HandlerBegin, HandlerEnd, FilterBegin)`, called after `.locals` and before
  the first instruction, innermost clause first: the text streamer prints the scoped `.try {
  } filter { } { }` and `.try { } fault { }` forms (and `finally`), checking that the blocks are
  contiguous, and the object streamer records the clause, which `MSILObjectWriter` gives to
  `cli::MethodBodyInfo::Clauses` with label offsets as for branch targets; `msil-ld` copies
  object clauses since M20. A `catch` clause, a missing label or blocks that are not contiguous
  are internal errors. `MSILEHClauses.{h,cpp}` decide which functions get the whole-body `.try`
  and write the throw helper's body; the instructions the AsmPrinter writes take the object
  token order of plan rule R6.
- **BCL rows.** `BCLMembers.def` gained the block `// M27: setjmp and longjmp (plan 5.15.4)`:
  the types `System.Exception` and `System.Runtime.InteropServices.ExternalException`,
  `ExternalException::.ctor(string, int32)` and `Exception::get_HResult()`, all required and
  mscorlib-safe, so `msil-ld --print-bcl-table` prints 28 entries, which
  `check-mscorlib-safe.py` proves on the .NET Framework 4.8, .NET 8, .NET 10 and WSL .NET 10.
- **Diagnostics**, each exit status 1 with no crash and well-formed output (a diagnosed
  function's body becomes `unreachable`, in IL `ldnull; throw`; a use in a global initializer
  becomes null): a use of a `setjmp` name other than a call, `taking the address of '<name>' is
  not supported for MSIL`; a call of another `returns_twice` function, `calling the
  returns_twice function '<name>' is not supported for MSIL` (`vfork`, `getcontext`), except a
  call that has `returns_twice` on its call site alone (clang emits one after a redeclaration
  that adds the attribute to a function already called, and through an alias declared
  `returns_twice`), which P8 compiles as a plain call with no diagnostic: a silent state from
  before R-a that stays, with the user's OK ("Choice a", 2026-11-22), until EH-0 refuses it,
  as section 12's rows 'EH input (EH-0: P8 and a call that is `returns_twice` on its call site
  alone)' and 'P8's silent plain call OK'd until EH-0', both 2026-11-22, say; a
  variadic declaration of a `setjmp` name without a fixed buffer parameter (of `sigsetjmp` or
  `__sigsetjmp`, also without a fixed savemask) or of a `longjmp` name without a fixed buffer
  or value parameter, `a variadic declaration of '<name>' is not supported for MSIL; declare it
  with its C library prototype` (in MSILPrepareVariadics, P6, before ExpandVariadics rewrites
  the calls; each call is erased, its value poison); in a module that uses the family, a global
  named `__msil_longjmp` or `__msil_sjlj_throw` that is not a function of the helper's type,
  `'<name>' is reserved for the MSIL toolchain (a setjmp and longjmp helper)`, once per name,
  after which the pass lowers nothing in the module; and the
  GCC builtins, which the pass does not lower, `__builtin_setjmp ('llvm.eh.sjlj.setjmp') is not
  supported for MSIL; use setjmp` and `__builtin_longjmp ('llvm.eh.sjlj.longjmp') is not
  supported for MSIL; use longjmp` (until M27 `llvm.eh.sjlj.setjmp is not supported for MSIL yet
  (phase 3 setjmp/longjmp)` and its twin).
- **`msil-ld`.** M24's guard stays (plan 5.14.2 N4): a name of the family never binds to a
  native library, `<file>: '<name>' cannot be bound to a native library: setjmp and longjmp are
  lowered by the compiler`. Since M27 only an object built without the lowering (llc's hidden
  test option `-msil-disable-sjlj-lowering`) or a data reference (`@longjmp = external global`
  in IR) meets it. `--lto-emit-asm`, which binds the merged module before code generation
  lowers the calls, neither binds nor reports a function of the family
  (`SymbolTable::bindLateSymbols` and `annotateImports`), and on the Linux triples, when the
  module declares `__sigsetjmp` or `sigsetjmp`, it binds `sigprocmask` quietly as a function
  that code generation may call (`--print-imports` lists it once the text declares its
  P/Invoke); links that write objects or images were already right, because late binding after
  LTO sees no family reference (plan section 12, row 'M27 5.9.6 and 5.10.13 amended (setjmp
  family under --lto-emit-asm)'). The import analysis of `--lto-emit-asm` now asks upstream's
  `llvm::isExpandedVariadicCallingConv` which calls ExpandVariadics expanded, instead of a copy
  of its rule (an M26 leftover; no output changes). A `>>> referenced by <file>:(<name>)` line
  never names an internal wrapper: for a reference from `__msil_sjlj_invoke.<n>` in a CIL
  object, `msil-ld` names the methods of that object that call the wrapper, so an object link
  reports `(main)` as LTO does (plan section 12, row '5.9.14 and 5.10.14 as built (setjmp
  wrappers in the reference report)').
- **Across assemblies and native frames** (R8). A `-shared` library's `__msil_longjmp` arms a
  frame of its program through the buffer, and the program's filter accepts the throw with no
  shared type, and the reverse (`M3/07-sjlj/sjlj-xasm.test`, matrix row `sjlj-xasm`). Within
  an assembly a `longjmp` never crosses a thunk. Through another assembly's function pointer
  (a library calling a program callback that longjmps) it works on both OSes until M28,
  because such a pointer is still Phase 2's managed `calli` (`sjlj-xasm-callback.test`); from
  M28 the call goes through the callee's native-callable thunk, and on the Linux triples M28's
  miss path makes it fail fast with the thunk filter's message. Out of a C function that native
  code called (a callback under native `qsort`, which until M28 only the undiagnosed callback
  gap of section 3 can produce) a `longjmp` works on Windows and aborts the process on Linux,
  where the CLR cannot unwind a managed exception through native frames (status 134; from M28
  the thunk filter's FailFast with its message). A native `longjmp` cannot use a buffer that
  our `setjmp` filled, and `__msil_longjmp` refuses a native one (no magic).
- **Limits** (R8). Every `longjmp` is a first-chance CLR exception, which debuggers and
  `AppDomain.FirstChanceException` handlers see, and a round trip costs about 26-44 us on the
  .NET Framework and .NET 8 (.NET 8: 26 us on Windows, 44 on Linux) and 7-9 us on .NET 10,
  against about 65 ns natively with glibc and 2 us with the UCRT; a wrapped call that does not
  `longjmp` costs 1-3 ns on .NET 8 and 10 and 5-8 ns on the .NET Framework (sjlj recon 6.3).
  `__builtin_setjmp` and `__builtin_longjmp` stay errors. The windows-gnu (MinGW), musl and
  aarch64 spellings follow the contract but are unverified, since none is an execution triple.
  A `longjmp` out of a signal handler needs a handler, which `signal` and `sigaction` install
  only from M28 (both take a C function pointer and are callback-list link errors until then).
- **The portable triple.** On `msil64-unknown-dotnet` the same lowering runs within and across
  managed assemblies, with the mask condition of the Linux triples (plan section 12, P-1r R1),
  over P-1b's opaque 200-byte `jmp_buf`; every function pointer is managed there, so no native
  frame or thunk filter is involved. A `sigsetjmp` site whose mask is not the constant 0
  references `sigprocmask`, which `c.dll` does not export until a signal design: a link error
  with N6's line, and under `--lto-emit-asm`, which cannot import from `c.dll`, the backstop
  `undefined function 'sigprocmask' was not resolved by msil-ld`. M27's execution tests run on
  the host triples only (`sjlj-lower.ll` checks the lowering's IR, the mask included, on
  `msil64-unknown-dotnet` too); MC-1's `msil/test/Portable/03-sjlj` holds the first portable
  execution tests.
- **Verification** (D21's filter part, plan 5.17.16; section 4). The wrappers' clauses need no
  new allowance: pass 1 accepts no new ILVerify code or PEVerify message, and the neutralized
  copy keeps every clause as ildasm prints it, turns `leave.s` into `leave` and moves no
  replaced instruction across a block boundary. Any verifier message on such a method is a
  defect, or a new D21 question for the user.
- **Harness.** A test gives every run of its program `msil-run.py` options and program
  arguments through `%{msil_run_opts}` and `%{msil_run_args}` (plan 5.17.2), which the native
  oracle, the main run, the .NET Framework run, each `msil_also_run` run and
  `%{msil_also_run_check}` take, and `update-expected.py`'s native runs too
  (`msil/test/README.md`). The corpus manifest gained `lua` (Lua 5.4.9) and `lua-tests` (its
  test suite), so it pins twelve entries (about 21 MB); `msil/test/Programs/lua` joins the
  hosted programs of the `programs*`, `programs-hosted(-wsl)` and `det*` legs, and no leg is new.
  `lit-retry.py` strips every level of lit's `# | ` prefix, so a nested lit run's tool timeout
  in a harness test is retried like any other (a P-1b leftover). The IL baseline of the gate's
  comparison was written with HEAD's build before M27's.
- **Leftovers of M26 and P-1b.** `M3/05-variadics/ucrt-noinc.test` gives its `scanf`,
  `vscanf`, `wscanf` and `vwscanf` members input on stdin (`--stdin` through
  `%{msil_run_opts}`), so they convert values and show the UCRT scanf options word's
  legacy-wide-specifier bit; `Programs/zlib-full/fortify.test` checks that the `-O2` image
  P/Invokes `__vprintf_chk`, `__vfprintf_chk` and `__vsnprintf_chk`, so the fortified header
  path cannot drop out unnoticed; `lld/test/MSIL/shared-variadic.test` links a `-shared` DLL
  from bitcode that defines a `dllexport` variadic function at `--lto-O0` and `--lto-O2` and
  pins its VARARG export; and `harness/portable/lit-config.test` pins lit's explicit
  `--param msil_portable_sysroot`.
- **Tests.** `msil/test/M3/07-sjlj` holds six split-file programs. Four print after a
  `longjmp` only what C17 defines: `sjlj-semantics` (the sjlj recon's 14 cases, from a basic
  round trip and `longjmp(b, 0)` to Lua's chained handlers, 1000 round trips from varying depth
  and, on Linux, `sigsetjmp` and `_setjmp`; plus a function that longjmps to its own buffer,
  `&longjmp` taken in a second translation unit, and a 24-byte structure passed and returned by
  value across a site; per-OS expected files, since `sizeof(jmp_buf)` differs), `sjlj-xasm`
  and `sjlj-xasm-callback` (above) and `sigsetjmp-mask` (Linux: the mask that `siglongjmp` and
  `longjmp` restore after `sigsetjmp(b, 1)`, and leave alone after mask 0, `setjmp` and
  `_setjmp`); two are loud failures with hand-written expected files (plan 5.17.4):
  `sjlj-loud-nobuf` (a `longjmp` to a buffer that no `setjmp` filled ends on the unhandled
  `ExternalException` of `__msil_longjmp`'s refusal) and `sjlj-loud-trap` (a trap inside a
  wrapped call ends on its own unhandled `NullReferenceException`, which every wrapper filter
  declines). `msil/test/Programs/lua` builds Lua 5.4.9 as a hosted program: `lua-embed` (an
  embedding driver runs two Lua scripts and three C API chunks, every Lua error and coroutine
  yield a `longjmp`, byte for byte against native) and `lua-suite` (Lua's own `lua.c`, with
  `signal` and `sigaction` stubbed as no-ops in a test object until M28, runs Lua's test suite
  to `final OK !!!` and exit status 0 on every runtime of the leg; at `-O0` on the Windows
  triples it is left out, because its C-stack tests overflow `dotnet.exe`'s 1.5 MB main-thread
  stack under `DOTNET_TieredCompilation=0`, as the native `-O0` build overflows its 1 MB one,
  although the image passes on .NET 8 and .NET 10 with tiered compilation and on the Framework); `Programs/det/lua.test` builds the driver twice; and
  `Programs/zlib-full/contrib` runs zlib's `puff` and `blast` on built, truncated and
  corrupt streams against native, every truncated stream a `longjmp`. The matrix row
  `sjlj-xasm` is `transcript` on both pipelines and triples (section 1). FileCheck tests:
  `sjlj-lower.ll` (the IR after P8 on both triples: names, the prefix, the dispatch, wrapper
  identity and attributes, reachability, the helpers, an untouched module and
  `-msil-disable-sjlj-lowering`), `sjlj-diag.ll`, `sjlj-eh.ll` (the IL of wrappers and the
  throw helper in whole-program and object-form text, ilasm round trips, the clause through
  `llvm-cil-dump`) and `pipeline-sjlj-bitcast.ll` (a setjmp caller calling through a mismatched
  prototype wraps the call that P5 left) in `llvm/test/CodeGen/MSIL`, with P8 in `pipeline.ll`
  and the new texts in `dynamic-alloca-error.ll`; in `lld/test/MSIL` `obj-sjlj.test` (two
  objects, each with a setjmp caller and a `longjmp`, link into one `__msil_longjmp` and one
  `__msil_sjlj_throw`, the clauses survive, no family name is imported, and a `-shared` link
  exports no `__msil_*` name) and `lto-sjlj.test` (images and `--lto-emit-asm` text of bitcode
  that uses the family, with `sigprocmask` on Linux), while `never-bind.test` builds its N4
  objects with `-msil-disable-sjlj-lowering`, `bcl-reference-option.test` pins the four rows and
  `msil/test/M2/05-refs/mscorlib-safe.test` 28 entries. The harness gained
  `verify-eh-filter.test`, `verify-eh-filter-masked.test` and `run-inputs.test`
  (`msil/test/README.md`).

Tests in the tree after M27: `llvm/test/CodeGen/MSIL` 162 (154 llc tests, 7 MIR tests and
`irsymtab-linker-options.ll`; new: `sjlj-lower.ll`, `sjlj-diag.ll`, `sjlj-eh.ll` and
`pipeline-sjlj-bitcast.ll`), `lld/test/MSIL` 135 (new: `obj-sjlj.test` and `lto-sjlj.test`),
`msil/test/M3` 38 (six in `07-sjlj`), `msil/test/Programs` 248 lit tests (the nine programs,
the five of `zlib-full` with its two in `contrib`, the two of `lua`, eleven `det` tests and
`check-recipe.test`, and c-testsuite's 220), `msil/test/Portable` 36 (unchanged),
`msil/test/harness` 159 (86 at the top level; new: `verify-eh-filter.test`,
`verify-eh-filter-masked.test` and `run-inputs.test`), and `CLITests` with 461 tests (M27 adds
none).

### Managed calls from C and C++ (MC-1)

MC-1 (plan section 6, MC-1) implements plan contract 5.20, the first stage of the managed-calls
goal (the user's goal of 2026-10-22, moved before P-2 by the program order of 2026-11-01): a C
or C++ function declaration names one public .NET member, and every call of it calls a small
IL stub that the backend writes into the calling module, which converts the arguments, makes
exactly one member access and converts the result. Its scope is what P-2's operating-system
layer of `c.dll` needs (plan 5.19), and it applies on every MSIL object-format triple, the
host triples and `msil64-unknown-dotnet` alike, in `-S` and llc text, in CIL objects, under
LTO and in `--lto-emit-asm` text. It adds no link-info record minor, no pass slot and no
`pipeline.ll` change, no trailer definition, no runtime support assembly and no exception type
of its own, and a module without a managed-call declaration keeps its IL (the gate's
`il-snapshot.py --compare` of `msil/test/M1` and `msil/test/M2` against HEAD's IL). Before
MC-1, `msil_method` was an unknown attribute (clang's warning) and a call of such a
declaration an undefined symbol at link time. The user's decision brief answers of 2026-11-01
fixed the spelling (brief Q23 (a)), the exception rule (Q24 (A)), value types as opaque boxed
handles (Q25 (a)), throwing UTF-8 and UTF-32 decoders (Q26 (a)) and no delegates (Q27 (a)).

- **The attributes (plan 5.20.2).** Two clang attributes, each in the GNU and the
  `[[clang::...]]` spelling, valid on MSIL object-format triples only (the new `TargetSpec`
  `TargetMSIL`, `T.isOSBinFormatMSIL()`): elsewhere they are clang's `unknown attribute ...
  ignored` warning, and `__has_attribute(msil_method)` is true exactly on MSIL triples, so a
  header can guard on it. clang's attribute reference documents both (`AttrDocs.td`).

  ```c
  __attribute__((msil_method(TYPE, MEMBER, SIGNATURE [, ASSEMBLY])))
  __attribute__((msil_catch(EXCEPTION_TYPE, CODE)))        /* repeatable; order is significant */
  ```

  - TYPE is `"Ns.Name"` (or `"Ns.Outer/Inner"` for a nested type) for a reference type,
    `"valuetype Ns.Name"` for a value type or an enum (the prefix is required for an instance
    member, whose `this` it sets, and for a constructor; a static method or static field may
    leave it out, as IL and C# do, and when it is given `msil-ld` checks it: T-M16, or T-M8
    without references), or an array
    type `"<elem>[]"`, whose only member is `".ctor"` with the signature
    `"instance void(int32)"`: `newarr` of that length, with an element that is a primitive,
    `string`, `object` or `class Ns.T`.
  - MEMBER is a method name, `".ctor"` (`newobj`, or `newarr` for an array TYPE), a property
    accessor by its accessor name (`"get_Length"`), or a field name, read only (`ldsfld`,
    `ldfld`).
  - SIGNATURE is the member's own CIL signature as its definition declares it, in canonical
    listing v1 text: `"[instance ]RET(P1, P2, ...)"` or `"[instance ]field T"`, with the
    listing primitives (`void` as a return only, `bool`, `char`, `int8` to `uint64`,
    `float32`, `float64`, `native int`, `native uint`, `string`, `object`), `class Ns.T`,
    `valuetype Ns.T`, `T*` and `T[]`. The parser is `llvm/include/llvm/CLI/ManagedSignature.h`
    (header-only, shared by clang, the target and the tests).
  - - ASSEMBLY, optional, is a resolution scope in **text** output only, `-S`, llc and
    `--lto-emit-asm`: the scope of the declaration's types, the types that the stub names by
    their class names for the declaration, in the member reference and as the operands of
    `castclass`, `box`, `unbox`, `unbox.any`, `newarr`, `isinst`, `constrained.` and, in the
    run-time tests of whole-program text's `enum` conversions ("Output forms" below), `ldtoken`
    and `sizeof`; the default is `mscorlib`. They are TYPE (the member's parent), the classes
    and value types of SIGNATURE (its return and parameter types), the element type of an array
    TYPE, which `newarr` names by its class even when it is a primitive, `string` or `object`
    (`newarr [mscorlib]System.Byte` for `"uint8[]"`), `System.String` for a `string` parameter
    passed as a handle, which the stub casts (`castclass [mscorlib]System.String`), and each
    `msil_catch` type; any other primitive, `string` or `object` is an ILAsm keyword and takes
    no scope, and the members of the built-in table that the conversions use (`GCHandle`'s among
    them) and those that the run-time tests call (`System.Type`'s and the constructor of
    `System.InvalidProgramException`) stay `[mscorlib]`, as does a member that a final form
    (below) calls on the type that declares it instead of on TYPE (`System.Object`,
    `System.ValueType` or `System.Enum`), with the types of its signature. No type can carry a
    scope of its own: SIGNATURE and EXCEPTION_TYPE refuse one (`valuetype
    [mscorlib]System.TimeSpan` is T-M2). That is a temporary limit: the right answer, text that
    names each type in its own scope, is for the fuller managed calls, by a route that the user
    has not chosen yet (plan section 12, the rows '5.20.2 MA4 and 5.20.6 MW2 amended' and
    'Managed-calls input (a scope for each type in text output)'). Objects always name
    `[msil.bcl]`, and `msil-ld` binds the member and each type by name against its references,
    so ASSEMBLY never reaches a linked image. It exists so that standalone text can name
    `[System]` for `System.Diagnostics.Stopwatch` and `Process`, which live in `System.dll` on
    the .NET Framework and which .NET's `System.dll` forwards. Such text runs when all of the
    declaration's types are `System.dll` types, as for `Stopwatch::StartNew`,
    `Stopwatch::get_ElapsedMilliseconds`, `Process::GetCurrentProcess` and `Process::get_Id`. A
    `System.dll` member with an `mscorlib` type among the declaration's types gets that type in
    `[System]` too (the .NET Framework ilasm writes `[System]System.String` and
    `[System]System.Object` as `mscorlib`'s, so the `castclass [System]System.String` of a
    `string` parameter passed as a handle runs): the text of `Stopwatch::get_Elapsed` names its
    result `[System]System.TimeSpan`, and a catch of `System.InvalidOperationException` tests
    `isinst [System]System.InvalidOperationException`, and the .NET Framework 4.8, .NET 8 and
    .NET 10 throw `System.MissingMethodException` for the first and `System.TypeLoadException`
    for the second. Link such a declaration through `msil-ld` with `--reference`, or give it
    ASSEMBLY `"netstandard"`, the .NET Standard 2.0 facade (in the GAC of the .NET Framework 4.8
    and in the shared framework of .NET 8 and .NET 10), which forwards the .NET Standard 2.0
    types of both assemblies: assembled with the .NET Framework ilasm, which writes the
    reference `netstandard` 2.0.0.0 with the key `cc7b13ffcd2ddd51`, that text runs on the .NET
    Framework 4.8, .NET 8 and .NET 10. An empty ASSEMBLY is T-M2. A dotted name (`mscorlib`,
    `System.Runtime`) is printed as is; a name that is not an ILAsm dotted name (a space, `]`, a
    quote, ...) is printed single-quoted, as ILAsm names are
    (`['my lib']System.Math`), so ilasm accepts the text, which declares no `.assembly extern`
    for it (Output forms, below).
  - `msil_catch`'s EXCEPTION_TYPE names a reference type, and CODE is an integer constant
    expression from 1 to 2147483647. The entries are tested in the order written, and the first
    type that the exception is an instance of wins, so a derived type goes before its base.

  The shape of P-2's `fopen` primitive (the codes are `c.dll`'s errno numbers):

  ```c
  typedef struct __dn_object *dn_handle;   /* an opaque handle type */
  __attribute__((msil_method("System.IO.FileStream", ".ctor",
      "instance void(string, valuetype System.IO.FileMode, valuetype System.IO.FileAccess, "
      "valuetype System.IO.FileShare, int32)"),
    msil_catch("System.IO.FileNotFoundException", ENOENT),
    msil_catch("System.IO.DirectoryNotFoundException", ENOENT),
    msil_catch("System.UnauthorizedAccessException", EACCES),
    msil_catch("System.Text.DecoderFallbackException", EILSEQ),
    msil_catch("System.IO.IOException", EIO)))
  dn_handle __dn_fs_open(const char *path, int mode, int access, int share, int bufsize,
                         int *err);
  ```

- **Where they apply (plan 5.20.3 MS1-MS4, MS6).** `clang/lib/Sema/SemaMSILManagedCall.cpp`
  checks them, called from two `ProcessDeclAttribute` cases (`SemaDeclAttr.cpp`) and, in
  `SemaDecl.cpp`, from one `mergeDeclAttribute` case, one call in `ActOnFunctionDeclarator` once
  the declaration has all its attributes, one `checkMSILAsmLabel` call each in
  `ActOnVariableDeclarator` and `ActOnFunctionDeclarator` (T-M22) and one call in
  `ActOnPragmaWeakID` (T-M6 for `#pragma weak`). One `checkNewAttributesAfterDef` case in
  `SemaDecl.cpp` keeps `msil_method` and `msil_catch` written after a definition, so that MS2
  reports T-M14. One call of `msil::isStartupManagedCall` in
  `Sema::ShouldWarnIfUnusedFileScopedDecl` (`SemaDecl.cpp`) keeps `-Wunused-function` and
  `-Wunneeded-internal-declaration` from reporting a managed call with `constructor` or
  `destructor`, written on it or inherited, which its forwarder calls (below), and one hook in
  `Sema::getUndefinedButUsed` (`clang/lib/Sema/Sema.cpp`) skips a function with `MSILMethodAttr`
  (`Sema.h` does not change).
  - The subject is a function **declaration** without a body (T-M1), prototyped, not variadic
    and not `main` (T-M12), and not a name that clang treats as a library builtin, such as
    `strlen` without `-ffreestanding` or `-fno-builtin`, because clang could fold or expand such
    a call without the stub (T-M12). In C++ it is a namespace-scope function: member functions,
    function templates and their specializations, `constexpr` and `consteval` functions, and the
    replaceable global allocation and deallocation functions (`operator new` and `operator
    delete` in all their forms, which clang declares implicitly and whose calls new and delete
    expressions make or omit) are T-M13; overloads are allowed, each with its own member and
    mangled name.
  - The declaration may have internal linkage, a C `static` declaration or one in a C++
    anonymous namespace, because the backend's stub defines it (always as an internal
    function), and it gives no `-Wundefined-internal` warning: the `getUndefinedButUsed` hook
    above skips it, so `-Werror` builds such as P-2's managed C library are not broken. With
    `constructor` or `destructor` (written on it or inherited) it gives no `-Wunused-function`
    or `-Wunneeded-internal-declaration` warning either, as a `static` constructor or destructor
    definition gives none, since its forwarder calls it ("Exports and start-up calls" below);
    without them it keeps native clang's warnings (`unused function '<f>'`, or
    `function '<f>' is not needed and will not be emitted` when an unevaluated operand is its
    only reference), as a `static` declaration without a definition does. Such a
    declaration works in object and LTO links alike: its IR name hashes its
    `!msil.managed.calls` entry and its function type, both its C types and the IR type and
    extension that the C ABI gives its result and each parameter (below), so the `static`
    managed calls of two units share an IR name, and may share one stub under LTO, only when
    their stubs are the same, and two different ones are never compared with each other.
  - It cannot be combined with `import_module`, `import_name`, `alias`, `ifunc` or `weak`,
    `#pragma weak` included (T-M6), and `msil_catch` needs `msil_method` on the same declaration
    (T-M5) and cannot be combined with `constructor` or `destructor` (T-M20). `constructor` and
    `destructor` are accepted on every triple, and `dllexport` and `dllimport` on the Windows
    triples ("Exports and start-up calls" below); a constructor or destructor managed call's
    parameters are checked (T-M19).
  - `msil_method` goes on the first declaration of the function, and a later declaration
    repeats the same arguments or omits them and inherits them (the asm-label rule); anything
    else is T-M14, with a note at the first declaration. `msil_catch` lists merge the same way.
  - TYPE, MEMBER and SIGNATURE must parse and agree (a field member needs a `field` signature,
    `.ctor` is `instance` and returns `void`, an array TYPE has `instance void(int32)`), else
    T-M2 with the offending token or the inconsistency; a form that the fuller goal adds says
    `<form> is not supported for MSIL yet` (byref types, generic types, generic instantiations
    and parameters, custom modifiers, `vararg` signatures, function pointer types, `typedref`,
    multi-dimensional arrays, generic methods, and the two forms that make a delegate from a C
    function pointer: a class's `.ctor` with the signature `instance void(object, native int)`,
    the shape of a delegate's constructor, and `Marshal::GetDelegateForFunctionPointer`).
  - The C parameters are, in order, a `this` handle when the signature is `instance` and
    MEMBER is not `.ctor`, one parameter per CIL parameter, and a trailing `int *` when any
    `msil_catch` is present; a wrong count is T-M4 with the expected breakdown, and a trailing
    parameter of another type T-M5. The C result corresponds to the CIL result, to the
    constructed object (or array) for `.ctor`, and to the field's type for a field.
  - A catch type listed twice and a CODE out of range are T-M15. `System.Object`,
    `System.Exception`, `System.SystemException`,
    `System.Runtime.InteropServices.ExternalException` and `SEHException` are refused (T-M11).
    From MC-4 all but `ExternalException` may be listed, the first three as catch-all entries
    after every other entry, which let every `ExternalException`, M27's `longjmp` carrier
    among them, pass (plan 5.20.3 MS6, as plan section 12's row 'Catch-alls in `msil_catch`
    (CATCH-1)' writes it).

  The texts (plan 5.20.3's table, each pinned whole by MC-1's tests; `<f>` is the function's
  name as written in source, and in the backend and `msil-ld` the stub's name without its
  `__msil_mc.` prefix, the C name or the C++ mangled name):

  | Id | Where | Text |
  |---|---|---|
  | T-M1 | clang | `'msil_method' is only allowed on a function declaration without a body` |
  | T-M2 | clang | `'msil_method' <type\|member\|signature\|assembly> '<text>' is not valid: <reason>` (an empty ASSEMBLY: `'msil_method' assembly '' is not valid: it is empty`); for a catch type `'msil_catch' type '<text>' is not valid: <reason>` |
  | T-M3 | clang | `<parameter <i>\|the 'this' handle\|the 'this' reference\|the result> of '<f>' has C type '<T>', which cannot carry CIL type '<C>'` (`<i>` is the 1-based C position; a C type written through a typedef is followed by clang's ` (aka '<canonical type>')`; `the 'this' reference` since R-a, for a `this` whose C type is a reference) |
  | T-M4 | clang | `'<f>' has <n> parameters; 'msil_method' needs <m> (<breakdown>)` (`1 parameter` when `<n>` is 1), for example `(1 CIL parameter and the 'msil_catch' error code)`; since R-a the breakdown says `a 'this' reference` where the first C parameter is a reference, as in `(a 'this' reference and no CIL parameters)` |
  | T-M5 | clang | `'msil_catch' needs 'msil_method' on the same declaration`; `the last parameter of '<f>' has C type '<T>'; 'msil_catch' needs a trailing 'int *' parameter` |
  | T-M6 | clang | `'msil_method' cannot be combined with '<import_module\|import_name\|alias\|ifunc\|weak>'` |
  | T-M7 | `msil-ld`, and the stubs of whole-program text when they run, as the message of a `System.InvalidProgramException` ("Output forms" below) | `managed call '<f>': parameter <i> passes <n> bits for '<E>', which is not an enum of that width` (`<i>` is the member's 1-based CIL parameter); for the result or a field read `managed call '<f>': the result has <n> bits for '<E>', which is not an enum of that width` |
  | T-M8 | `msil-ld` | `managed call '<f>': '<V>' is a value type, which msil-ld checks only against references; pass --reference=<reference assemblies>` |
  | T-M9 | `msil-ld` | `managed call '<f>': 'msil_catch' type '<T>' does not derive from System.Exception` |
  | T-M10 | backend (`clang -c` and `-S`, llc), and `msil-ld` for the bitcode inputs of an LTO link, before LTO's optimizer | `taking the address of the managed-call function '<f>' is not supported for MSIL yet` (`msil-ld` prints it after the input and the function or global that holds the use: `<file>: function @<h>: `, `<file>: global variable @<g>: ` or `<file>: global value @<g>: `) |
  | T-M11 | clang | `catching '<T>' in 'msil_catch' is not supported for MSIL` |
  | T-M12 | clang | `'msil_method' is only allowed on a prototyped, non-variadic function other than 'main'`; `'msil_method' is not allowed on '<f>', which clang treats as a builtin function` |
  | T-M13 | clang | `'msil_method' on a C++ <member function\|function template\|constexpr function\|consteval function\|replaceable global allocation function\|replaceable global deallocation function> is not supported for MSIL yet` |
  | T-M14 | clang | `'<msil_method\|msil_catch>' must appear on the first declaration of '<f>'`; `'<msil_method\|msil_catch>' on this declaration of '<f>' differs from its first declaration`; each with the note `first declared here` |
  | T-M15 | clang | `'msil_catch' code <v> is not in the range 1 to 2147483647`; `'msil_catch' lists '<T>' twice` |
  | T-M16 | `msil-ld` | `managed call '<f>': '<T>' is a <value\|reference> type, but the declaration uses it as a <reference\|value> type` (since R-a also for a `ref` class parameter, a `this-ref` class TYPE and a cast stub's class TYPE, whose `<f>` is `<castclass>`) |
  | T-M17 | `msil-ld` (object, mixed and every LTO link), and the backend for llc on a module that `msil-ld` did not link and, in clang and llc, for a direct call that does not match its declaration, which `msil-ld` reports for its bitcode inputs before LTO, as each unit's optimizer left them (slot P0, in its LTO code generation, only for a call that LTO's optimizer made or in an input whose symbol table names no undefined `__msil_mc.` symbol) | `managed call '<f>' is declared with different 'msil_method' or 'msil_catch' arguments in different translation units`, or, for units whose declarations differ only in `dllexport`, `constructor` (its priority included) or `destructor` (the eighth operand), `managed call '<f>' is declared with different 'dllexport', 'constructor' or 'destructor' attributes in different translation units`; the first text also for units whose declarations make different stubs (different C prototypes, or on `msil64-unknown-dotnet` a `char` result built with and without `-funsigned-char`), and for a direct call whose function type differs from the declaration's or whose own `signext` or `zeroext` would change the declaration's stub, such as a narrow result read with the other signedness (a call through a cast pointer in one unit, or the call of a unit that declared another C prototype in an `llvm-link`ed module; such an extension arises only where the triple's ABI marks `char` and `short` values: their results and parameters on `msil64-unknown-dotnet`, only their parameters on the x86_64 Linux triples, and neither on the Windows and aarch64 Linux triples, where the same source compiles); ASSEMBLY counts only under `--lto-emit-asm` and for llc ("`msil-ld`: units that disagree" below) |
  | T-M18 | `msil-ld` | `managed call '<f>': reading the literal field '<T>::<F>' is not supported for MSIL yet` (`<T>` and `<F>` as the declaration spells TYPE and MEMBER) |
  | T-M19 | clang | `global constructor '<f>' takes arguments, which MSIL does not pass` (`global destructor` for a destructor; on `msil64-unknown-dotnet`, `constructor '<f>' takes arguments, which msil64-unknown-dotnet does not pass`, or `destructor`; on `msil32-unknown-dotnet`, which code generation refuses until P-4, the same text names `msil64-unknown-dotnet`), at the `constructor` or `destructor` attribute: a destructor managed call with any parameter; a constructor managed call with any parameter on the Windows triples and `msil64-unknown-dotnet`, and on the Linux triples one whose parameters are not a prefix of (`int32`, `native int`, `native int`) by the IL types that its C parameters lower to |
  | T-M20 | clang | `'msil_catch' cannot be combined with '<constructor\|destructor>'`, at the first `msil_catch`, or at the attribute when the `msil_catch` is inherited; T-M19 is then not reported |
  | T-M21 | `msil-ld` | `managed call '<f>' is exported from <A>, but <B> also defines '<f>'` (Windows triples): any other non-local definition of `<f>`, GLOBAL or WEAK, function or data, in a CIL object or a bitcode input (archive members and LTO's objects included), whatever the input order and whichever definition resolution keeps; `<A>` is the first input in load order with the forwarder, `<B>` the first other definer, and each name gets one line |
  | T-M22 | clang | `asm label '<label>' is reserved for the MSIL toolchain (a managed-call stub)` for an asm label written with `__asm__` that starts with `__msil_mc.`, and the same text ending `(a managed-call forwarder)` for one that starts with `__msil_mc_ctor.` or `__msil_mc_dtor.`, on a variable or function declaration, a definition or not; since R-a the first text also for a label that starts with `<castclass>`, the name of R-a's cast stubs |
  | T-M23 | `msil-ld` | `<file>: defines '<name>', which is reserved for the MSIL toolchain (a managed-call stub)` for a non-local definition named `__msil_mc.<...>` in a CIL object or a bitcode input, and the same text ending `(a managed-call forwarder)` for a non-local `__msil_mc_ctor.<s>` or `__msil_mc_dtor.<s>` that is not clang's forwarder; a local definition (the internal forwarder of a `static` managed call) is never reported |
  | T-M24 | clang (CodeGen) | `managed calls '<f>' and '<g>' share the symbol '<s>' but differ in their <'msil_method' or 'msil_catch' arguments\|function types\|'dllexport', 'constructor' or 'destructor' attributes>` (the first that differs, in that order), at the later function's first declaration, with the note `'<f>' declared here` at the earlier one's: managed calls of two functions in one unit whose IR names are equal (asm labels, `#pragma redefine_extname`, a C++ asm label equal to another function's mangled name) |
  | T-M25 | clang (CodeGen) | `'<dllexport\|constructor\|destructor>' on managed call '<f>' needs the forwarder symbol '<n>', which another declaration in this translation unit already uses`, with the note `'<x>' declared here`, when a variable or a function definition of the unit has the forwarder's name; only the `dllexport` form is reachable from source, since T-M22 refuses the names of the other forwarders |

  The clang errors are in the "Semantic Issue" category with no diagnostic group, after M26's
  `%L` format diagnostics in `DiagnosticSemaKinds.td` (since FX-5 after FX-5's two, which
  follow M26's).
- **Conversions (plan 5.20.3 MS5).** Each pair of a C type and its CIL type must match exactly
  one row, else T-M3. The rows compare canonical C types: in C, where `char16_t`, `char32_t` and
  `wchar_t` are typedefs of integer types, `unsigned short` takes CIL `char` and, as a pointer,
  the `utf16` row, `unsigned int *` the `utf32` row, and on the x86_64 Linux triples and the
  portable triples, whose `wchar_t` is `int`, `const int *` the `utf32` row. For a `valuetype V`
  other than `GCHandle`, an integer parameter, result or field type (`intptr_t` and `uintptr_t`
  included) is `enum`, never `boxed`; only the result of V's `.ctor` (always `boxed`) and the
  `this` handle of V's instance members (`this-val`) take any handle type. No row takes a
  `_BitInt(N)`, whatever N, a C++ scoped enumeration (`enum class`) or a `long double` yet. A
  *handle type* is `void *`, `intptr_t`, `uintptr_t` or a pointer to an
  incomplete struct type (the opaque typedef above), and a *pointer handle type* is `void *` or a
  pointer to an incomplete struct type; since R-a neither is a pointer to a `cli_type` struct,
  which clang refuses (T-R6), and the star-spelled handles are a recorded temporary workaround
  until R-a2 (section 2, "Real .NET references in C (R-a)"). R-a appended the rows `ref` and
  `this-ref` for its references (plan 5.21.9). Widths are the target's (`native int` is 8
  bytes on every triple that runs today):

  | CIL type | C type | Code | The stub's IL |
  |---|---|---|---|
  | `bool` | `_Bool`/`bool`, or an integer of at most 32 bits | `bool` | in: `conv.u1` (i8), `conv.u2` (i16) or `ldc.i4.1; and` (i1) when the parameter has neither `signext` nor `zeroext`, then `ldc.i4.0; cgt.un`; out: 0 or 1 |
  | `int8`..`int32`, `uint8`..`uint32` | an integer type of the same width (signedness is not checked; no `_BitInt` yet) | `val` | as is, except that a `_Bool` parameter (IR i1) without `zeroext` for an `int8` or `uint8` first takes `ldc.i4.1; and`, and an 8- or 16-bit result that the IR marks `signext` or `zeroext` ends with `conv.i1` or `conv.i2` (`signext`), or `conv.u1` or `conv.u2` (`zeroext`); a `_Bool` result: `ldc.i4.0; cgt.un` |
  | `int64`, `uint64` | a 64-bit integer type (signedness is not checked; no `_BitInt` yet) | `val` | the C value is a `native int` in the stub (plan D2): `conv.i8` (`conv.u8` for `uint64`) after the argument is loaded, `conv.i` (`conv.u` for `uint64`) after the call or field read |
  | `char` | `char16_t`, or `wchar_t` where it is 16 bits | `val` | as is |
  | `native int`, `native uint` | an object pointer, `intptr_t`, `uintptr_t`, `size_t`, `ptrdiff_t` or a handle type | `val` | as is |
  | `float32`, `float64` | `float`, `double` (never the other) | `val` | as is |
  | `T*` | any object pointer | `val` | as is |
  | `valuetype E`, E an enum | an integer type of at most 64 bits (`intptr_t` included; no `_BitInt` yet) | `enum` | as is, except that a `_Bool` parameter (IR i1) without `zeroext` first takes `ldc.i4.1; and`; a 64-bit C integer, a `native int` in the stub (plan D2), gets `conv.i8` after it is loaded and `conv.i` after the call or field read; an 8- or 16-bit result that the IR marks `signext` or `zeroext` ends with `conv.i1` or `conv.i2` (`signext`), or `conv.u1` or `conv.u2` (`zeroext`); and a `_Bool` result is `ldc.i4.0; cgt.un`. `msil-ld` checks E (below) |
  | `string` parameter | `const char *`, `char8_t *` (in C also `unsigned char *`), const or not | `utf8` | a byte count, `new UTF8Encoding(false, true)`, `Encoding::GetString(uint8*, int32)` |
  | `string` parameter | `const char16_t *`, and `const wchar_t *` where `wchar_t` is 16 bits | `utf16` | `newobj String::.ctor(char*)` |
  | `string` parameter | `const char32_t *`, and `const wchar_t *` where `wchar_t` is 32 bits | `utf32` | a count of 4-byte units, `new UTF32Encoding(false, false, true)`, `GetString` of 4n bytes |
  | `string`, `object`, `class T`, `T[]` | a handle type | `obj` | in: the handle's object, `castclass` to the CIL type (none for `object`); out: a new handle, 0 for null |
  | `valuetype V` (not an enum, not `GCHandle`) | a pointer handle type (`void *` or a pointer to an incomplete struct; the result of V's `.ctor`, any handle type) | `boxed` | in: the handle's object, `unbox.any V`; out: `box V`, then a new handle |
  | `valuetype System.Runtime.InteropServices.GCHandle` | a handle type | `gch` | the C value is the GCHandle's `IntPtr`: `GCHandle::FromIntPtr` in, `GCHandle::ToIntPtr` out, never boxed |
  | `this` of a reference type | a handle type | `this-obj` | the handle's object, `castclass T`, then `callvirt` (`ldfld` for a field) |
  | `string`, `object`, `class T`, `T[]` (a parameter, the result, a `.ctor`'s object or array, a field) | a reference `T ^` whose class key equals the CIL type's folded key (R-a) | `ref` | in: `castclass` to the CIL type, none for `object`, with no null test; out: as is |
  | `this` of a class, an interface, `System.String` or `System.Object` | a reference of TYPE's key (R-a) | `this-ref` | `castclass T` (none for `System.Object`), then `callvirt` (`ldfld` for a field) |
  | `this` of `valuetype V` | a handle type | `this-val` | the handle's object, `unbox V` (a managed pointer into the boxed copy), then `call V::M` or `constrained. V` and `callvirt` (below; `ldfld` for a field) |
  | `this` of `valuetype GCHandle` | a handle type | `this-gch` | `FromIntPtr`, `box GCHandle`, `unbox GCHandle`, then the same access as `this-val` (`call` for every `GCHandle` member of the built-in table) |
  | `void` result | `void` | `void` | |
  | (trailing) | `int *` | `err` | the code of `msil_catch` (below) |

  The access of a `this-val` or `this-gch` method depends on the member's declaring type,
  which only `msil-ld`'s binder (its base-chain search) knows:
  - a member that V declares (every `GCHandle` member of the built-in table among them) is
    `call V::M`;
  - a member that V only inherits from `System.ValueType`, `System.Object` or `System.Enum`
    (`GetHashCode`, `ToString`, `Equals`, `GetType`) is `constrained. V`, then `callvirt` of a
    MemberRef whose parent is that declaring type, not V (`callvirt instance <sig>
    [mscorlib]System.ValueType::M`), as C# emits it.

  Neither single form serves both: a plain `call` with a managed pointer as `this` crashes for
  an inherited member, and `constrained. V` with `callvirt V::M` runs wrong or crashes for a
  declared member and fails ILVerify and PEVerify for both. So a CIL object (`clang -c`, llc)
  carries a placeholder, `constrained. V` then `callvirt V::M`, which `msil-ld` rewrites in
  place after binding: for a declared member the 6 prefix bytes become 6 `nop`s and the
  `callvirt` becomes `call`; for an inherited member the prefix stays and the site's MemberRef
  is replaced by one with the same name and signature whose parent is the declaring type. The
  replaced `V::M` MemberRef stays in the image with no token referring to it, which ECMA-335
  allows: a known leftover until the fuller managed calls after Phase 3 (plan 5.20.14); LTO
  images, which get the final form directly (below), have no such row.
  Offsets, branches and exception clauses do not change. `msil-ld`'s LTO code generation
  (`--lto-emit-asm` and an object-producing LTO link) records each bound member's declaring
  type on the stub (the IR function attribute `msil-managed-decl`) before the AsmPrinter
  writes the stub bodies, so it writes the final form directly; a member it cannot bind
  (`--lto-emit-asm` without references) gets no attribute, and the backend writes the final
  form of standalone text for it (below).
  Standalone text (`clang -S`, llc) is never bound or rewritten, so it never carries the
  placeholder: the backend writes a final form that it can choose without the binder. One of
  `System.Object`'s public instance methods with its signature (`bool Equals(object)`, `int32
  GetHashCode()`, `string ToString()`, `class System.Type GetType()`) is `constrained. V`, then
  `callvirt instance <sig> [mscorlib]System.Object::M`, which is valid whether or not V
  overrides the method; every other method is `call V::M`, the form of every `GCHandle` member
  of the built-in table and of every member that V declares. Such text assembles and runs. A
  member that V only inherits from `System.ValueType` or `System.Enum` and that is not one of
  those four is called as `V::M` in the text and throws `System.MissingMethodException` at run
  time: call it through an object link or LTO, where `msil-ld` binds it. So the llc text and
  the llc object of such a stub differ at that site by design. A `this-obj` method stays
  `callvirt V::M` (the runtime resolves an inherited member of a reference type through V), a
  field access stays `ldfld`, and the stub-internal `GCHandle` calls that the conversions make
  (`FromIntPtr`, `get_Target`, ...) stay `call`.

  A static method of a value type or an enum V follows its declaring type too, because the
  runtime resolves a method MemberRef upwards only from a reference-type parent: a static method
  that V declares is `call V::M`, and one that V only inherits from `System.ValueType`,
  `System.Object` or `System.Enum` (`ReferenceEquals` and `Equals(object, object)` through any
  struct; `GetNames`, `GetValues`, `GetName`, `Parse`, `IsDefined`, `ToObject`, `Format` and
  `GetUnderlyingType` through an enum) is `call` of a MemberRef whose parent is that declaring
  type (`call string[] [mscorlib]System.Enum::GetNames(class [mscorlib]System.Type)`), as C#
  emits it; through V it throws `System.MissingMethodException`. V's kind comes from its
  TypeDef, so TYPE written as `valuetype V` and as plain V get the same form. A CIL object
  carries `call V::M`, and `msil-ld` replaces the site's MemberRef after binding by one with the
  same name and signature on the declaring type (the replaced `V::M` row stays, as above);
  `msil-ld`'s LTO code generation records the declaring type in `msil-managed-decl`, and the
  backend writes that form directly. Standalone text and `--lto-emit-asm` without references
  bind nothing and keep `call V::M`, which throws `System.MissingMethodException` at run time
  for such a member: call it through an object link or LTO with references. A static method of a
  reference type stays `call V::M` (the runtime resolves it through V), and a static field stays
  `ldsfld`.

  So a value type is reached through a handle (a pointer type), while an integer for one,
  `intptr_t` included, is the `enum` row: declare boxed value types with `void *` or an opaque
  struct pointer. A `.ctor` of a value type is `newobj`, then `box`, so its result, `intptr_t`
  or `uintptr_t` too, is never the `enum` row, and the `this` handle of a value type's instance
  member is the `this-val` row, which takes any handle type. Strings are never returned as C
  strings: a `string` result is a
  handle, which C converts by calling `Encoding` members itself (P-2 does). `wchar_t` is 16
  bits on the Windows host triples and 32 bits on the Linux host triples and on both portable
  triples (`int`, but `unsigned int` on the aarch64 Linux triples), so `wchar_t *` is the UTF-16
  form on Windows and the UTF-32 form
  elsewhere. A `_Bool`/`bool` C result is always 0 or 1, C's conversion to `_Bool` (a CLI
  `bool` may hold any nonzero value for true): the stub normalizes the result of a `bool`
  member and the `_Bool` result of an integer member (an `int8` or `uint8`, the `val` row) or
  an enum member alike. IR loses these C distinctions, so clang writes the code of every
  parameter and of the result into the IR, and the backend only executes it. A narrow
  parameter's upper bits are defined only where the ABI extends it: clang gives `char` and
  `short` parameters neither `signext` nor `zeroext` on `x86_64-pc-windows-msvc-msil` and
  `x86_64-w64-windows-gnu-msil` (both give `_Bool` `zeroext`), and `char`, `short` and `_Bool`
  none on `aarch64-pc-windows-msvc-msil`, `aarch64-w64-windows-gnu-msil`,
  `aarch64-unknown-linux-gnu-msil` and `aarch64-unknown-linux-musl-msil`, whose callers may pass
  such a value unextended (-O2 code does), while `x86_64-unknown-linux-gnu-msil`,
  `x86_64-unknown-linux-musl-msil` and `msil64-unknown-dotnet` extend every narrow parameter.
  So the stub narrows a parameter that has neither attribute before the `bool` row's compare,
  and an unextended `_Bool` before the `val` and `enum` rows (above); an 8-bit or 16-bit integer
  there needs nothing, since the call truncates the `int32` to the CIL parameter's width
  (ECMA-335 III.1.6). The stub's `.maxstack` counts the added instructions.
- **Handles and their lifetime (plan 5.20.9).** A handle is the `IntPtr` of a
  `GCHandleType.Normal` GCHandle, `GCHandle.ToIntPtr(GCHandle.Alloc(o))`, and 0 is null.
  - A 0 handle converted by `obj`, `this-obj`, `this-val` or `boxed` is null (the stub loads
    `ldnull` instead of calling `GCHandle::FromIntPtr(0)`): an `obj` argument passes null, and
    a null `this` of a `this-obj` or `this-val` call or a null `boxed` argument makes the member
    access, `unbox` or `unbox.any` throw `System.NullReferenceException`, which
    `msil_catch("System.NullReferenceException", ...)` can map. `gch` and `this-gch` take the
    GCHandle's own `IntPtr` and keep `GCHandle::FromIntPtr`, so a GCHandle value of 0 there
    (`GCHandle::Free` of a null result, for one) throws `System.InvalidOperationException`, as
    `GCHandle.FromIntPtr(IntPtr.Zero)` does.
  - Every reference-typed or boxed **result** is a new strong handle that the caller owns; a
    null result is 0 and allocates nothing. The caller frees it exactly once, through a managed
    call of `GCHandle::Free`, which the `this-gch` row makes the identity on the C value:

    ```c
    __attribute__((msil_method("valuetype System.Runtime.InteropServices.GCHandle", "Free",
                               "instance void()")))
    void dn_free(dn_handle h);
    ```

  - **Arguments are borrowed**: the stub never frees or keeps them, so a handle stays valid
    after a call.
  - The stub dereferences a handle with `GCHandle::FromIntPtr`, `box GCHandle`, `unbox
    GCHandle` and `call instance object GCHandle::get_Target()`, then `castclass`, `unbox.any`
    or `unbox` (no typed local; one small allocation per dereference). A handle of the wrong
    type fails `castclass` with `System.InvalidCastException`. A freed handle gives a null
    target with no exception of its own, so the access that follows usually throws
    `System.NullReferenceException`; a recycled slot that holds an object of the same type
    cannot be detected. Use after free is undefined. A value that is not a handle, such as a C
    buffer or a C string passed through `void *` or `intptr_t` for a `T[]`, `string`, `object`
    or class parameter, is undefined in the same way: the stub reads it as a GCHandle, so the
    call throws or crashes when it runs, except that on .NET 8 and 10 memory that starts with
    a zero word reads as null, which a member that accepts null takes without error. C memory
    reaches a managed array only through `Marshal::Copy` into an array handle (pinned C buffers
    are deferred, plan 5.20.14).
  - Handles are valid on every thread and in every assembly of the process, `-static` copies
    included. On the .NET Framework a GCHandle belongs to its AppDomain (not measured, and no
    test crosses AppDomains). Leaks are silent, and handles left at exit are harmless.
  - Since R-a an object that a function only uses can be a reference `T ^` with no GCHandle,
    and C memory keeps an object as a ticket, a GCHandle number in an `intptr_t` (`gch`); the
    silent states of tickets and handles, with the user's OK, are listed in section 2, "Real
    .NET references in C (R-a)".
- **Strings and arrays (plan 5.20.10).** A null C string gives a null string. A UTF-8 argument
  is counted up to its terminating 0 by an IL loop and decoded by a throwing
  `UTF8Encoding(false, true)`: invalid bytes (an invalid byte, a truncated sequence, an
  overlong form, an encoded surrogate) throw `System.Text.DecoderFallbackException` instead of
  turning into U+FFFD, so a file name that is not UTF-8 never silently becomes another name. It
  is never `Encoding.UTF8`, `Marshal.PtrToStringAnsi` (the ANSI code page on Windows) or
  `Marshal.PtrToStringUTF8` (absent on the .NET Framework). A UTF-16 argument is
  `String::.ctor(char*)`, which keeps lone surrogates. A UTF-32 argument is counted in 4-byte
  units and decoded by a throwing little-endian `UTF32Encoding(false, false, true)`, so a
  surrogate code point or a value above U+10FFFF throws the same exception. Arrays (`T[]`)
  are handles: an array TYPE with `.ctor` makes one (`newarr`), `Marshal::Copy` overloads copy
  between it and C memory, and `System.Array` members (`get_Length`, `GetValue`, `SetValue`)
  reach its elements; there is no element-access conversion and no marshalling of C arrays,
  and a C buffer is never an array handle (the handle rules above). Since R-a a `string`
  parameter also takes a `String ^` (`ref`), the UTF-8, UTF-16 and UTF-32 rows (S1-S3) stay
  only until R-a2, as a recorded temporary workaround, and their silent cases have the user's
  OK until then (section 2, "Real .NET references in C (R-a)").
- **Exceptions (plan 5.20.8; brief Q24 (A)).** Without `msil_catch` the stub has no clause,
  and every exception escapes as an ordinary .NET exception: an unhandled exception with its
  stack trace in an executable (`[unhandled exception: <type>]` in the tests), an exception
  that a managed host can catch in a library. With `msil_catch` the whole stub body, the
  argument conversions included, is one `.try` region with one filter and one handler (M27's
  `emitExceptionClause`); only the run-time tests of whole-program text's `enum` conversions
  ("Output forms" below) come before it.
  The filter tests `isinst` for each entry in order; on the first
  match it keeps that entry's code and accepts, and with no match it declines, so the
  exception propagates from the first pass with its original stack trace. The handler stores
  the code through the trailing `int *` and returns the zero value of the C return type (0, a
  null handle, 0.0, or nothing for `void`). On success `*err` is not written, so the caller
  initializes it, as with `errno`; a null `err` is undefined (the handler's store faults). An
  exception inside a conversion is mapped like one from the member: `InvalidCastException` of
  a wrong handle, `NullReferenceException` of a freed or 0 one, `InvalidOperationException`
  of a 0 GCHandle value, `DecoderFallbackException` of an invalid string.
  MC-1 defines no exception type and shares none between assemblies (the one exception that a
  stub throws itself, the `System.InvalidProgramException` of whole-program text's failed `enum`
  test, comes before the `msil_catch` clause, so no entry maps it), and since
  T-M11 refuses the entries that would match M27's carrier, M27's `setjmp` filters and the stubs' filters never see each other's exceptions.
  For C++ callers MX1 means nothing yet: an exception that escapes a stub, with or without
  `msil_catch`, runs no destructor of the C++ frames it crosses, no `catch`, `catch (...)`
  included, sees it, and a `noexcept` declaration does not stop it, without a report. The MSIL
  exception model settles what it does (plan section 12, the row '5.20.8 MX1 amended').
- **In IR and in the backend (plan 5.20.4, 5.20.5).** clang names the IR declaration
  `__msil_mc.<symbol>`, where `<symbol>` is the name it would otherwise have (the C name, the
  asm label or the C++ mangled name): the name is a toolchain name (class N3 of plan 5.14.2,
  `__msil_*`), so late binding never binds it to a native library or another assembly, the IR
  linker never merges it with an unrelated definition of the C name in another LTO input, and a
  translation unit that declares the same C name without the attribute refers to `<symbol>`
  itself, which nothing defines, and so fails to link instead of reaching another unit's stub,
  unless the managed call is exported (on the Windows triples): then the `dllexport` forwarder
  defines `<symbol>` and calls the stub ("Exports and start-up calls" below).
  A declaration with internal linkage is named `__msil_mc.<symbol>.__uniq.<n>`, where `<n>` is
  `llvm::cli::getManagedCallUniqPostfix` of its `!msil.managed.calls` operands 1-6 (below) and
  of the function type of its first written declaration, never of the main file's name. The
  function type is hashed as the text `<C types>; <C ABI>`, for example
  `char(int); signext i8(i32)`: the C types are canonical and unqualified, an enumeration as
  its underlying integer type, and the C ABI is the IR type of the result and of each
  parameter, after `signext` or `zeroext` when the ABI extends it. The stub is made from those
  operands and from the IR declaration's types and extensions, so two units' `static` managed
  calls share an IR name only when their stubs are the same, and the IR linker may then merge
  them. A plain `char` result on `msil64-unknown-dotnet` is `signext i8`, or `zeroext i8` with
  `-funsigned-char`, and its stub converts the result with `conv.i1` or `conv.u1`: the C ABI
  part gives the two different names, which the C types alone would not. Equal stubs may still
  get two names: `short` and `unsigned short` do on `x86_64-pc-windows-msvc-msil`, where both
  are a plain `i16`. A `-funique-internal-linkage-names` postfix is left out of `<symbol>`, so
  the name ends in one `.__uniq.<n>`. The `!msil.managed.calls` entry uses that name; every
  diagnostic still names `<symbol>`.
  The declaration carries the string attributes `msil-managed-type`, `msil-managed-member`,
  `msil-managed-sig`, `msil-managed-asm` (only with ASSEMBLY), `msil-managed-conv` (one code
  per C parameter, `;`, then the result's, for example `"utf8,err;void"`) and, with
  `msil_catch`, `msil-managed-catch` (`"Type=code;..."` in source order), and one operand of
  the named metadata `!msil.managed.calls` (`!{name, type, member, sig, asm, conv, catch[,
  attributes]}`, with `""` for an absent ASSEMBLY or catch list; the eighth operand is written
  only for an external declaration with `dllexport`, `constructor` or `destructor`: those of
  `dllexport`, `constructor(<priority>)` and `destructor(<priority>)` that it has, in that
  order, joined by `,`, with 65535 for no priority, such as `"dllexport,constructor(65535)"`,
  written by `cli::printManagedCallAttributes`). Calls stay ordinary calls of an external
  declaration, so the optimizer sees no stub body and no library-call recognition applies to
  the prefixed name. At slot P0 (`MSILPrepareIRLegacy::doInitialization`, after M24's
  `relaxStrictInt128Conversions`), also in `msil-ld`'s LTO code generation,
  `MSIL::createManagedCallStubs` (`llvm/lib/Target/MSIL/MSILManagedCalls.cpp`):
  - reports T-M17 once per IR name whose `!msil.managed.calls` entries differ, in the second
    form when only their eighth operands differ, comparing every operand as written (an absent
    ASSEMBLY and `"mscorlib"` differ here). It meets the entries of several units only in a
    module that `msil-ld` did not link, such as `llvm-link` output given to llc: a unit's own
    entries always agree, and `msil-ld` decides T-M17 for its own links itself and removes
    the list from every module that its LTO compiles ("`msil-ld`: units that disagree" below).
    P0 also reports, with the first text, every direct call that does not match the declaration,
    in `clang -c` and `-S` and llc (`msil-ld` applies the same rule before LTO to each bitcode
    input whose symbol table names an undefined `__msil_mc.` symbol, as its unit's optimizer left
    it and without its `available_externally` code, so in `msil-ld`'s LTO code generation P0 meets
    such a call only when LTO's optimizer made it): a call whose function
    type differs from the declaration's, and a call with the declaration's function type whose
    own `signext` or `zeroext`, which the declaration does not have at that position, would
    change the stub. That is the result when it is an `i8` or `i16` converted by `val` or `enum`
    (the stub ends it with the declaration's extension, which such a call does not expect), a
    `bool` parameter whose declaration has neither attribute, and a `val` `i1` or an `enum`
    `i1`, `i8` or `i16` parameter when the call's attribute changes whether it is `zeroext`;
    never a `val` `i8` or `i16` parameter, a `bool` or `i1` result, or a position where the call
    has no attribute of its own and so reads the declaration's. One unit makes such a call
    through a cast pointer, to another function type or to one that differs only in a narrow
    integer's signedness, which is the same IR as the call of an `llvm-link`ed unit that
    declared another C prototype: the IR linker keeps the first unit's declaration with its
    attributes, and each call keeps its own, so units whose C prototypes make different stubs,
    such as a `short` and an `unsigned short` result on `msil64-unknown-dotnet`, fail in such a
    module as they fail as separate inputs to `msil-ld`, and units that `msil-ld` accepts as
    separate inputs still link. From C, a call with the declaration's function type and an
    extension of its own needs a triple whose ABI marks narrow integers (a call takes the marks
    of the type that it calls through): `msil64-unknown-dotnet` marks `char` and `short` results
    and parameters `signext` or `zeroext`, so a cast that changes only their signedness fails
    there for a result, unless the member returns `bool`, and for a parameter that the member
    takes as an enum; the x86_64 Linux triples (`x86_64-unknown-linux-gnu-msil` and
    `x86_64-unknown-linux-musl-msil`) mark only parameters, so only the parameter case fails
    there; and the Windows triples and the aarch64 Linux triples mark neither, so the same
    source compiles there. Such a call gets T-M17's first text, `in different translation units`
    included, until the fuller managed-calls goal gives it a text of its own (such a call is not
    T-M10, and a function that got T-M17 gets no T-M10);
  - reports T-M10 for every use of a declaration other than a direct call with its own function
    type: an address taken, stored or passed, an initializer, once per holding function or
    global; the use becomes poison (a constant use null), so no
    managed declaration's address reaches native code or M28's thunks, on any triple. In an LTO
    link `msil-ld` makes the same walk of each bitcode input itself, before LTO's optimizer, as
    its unit's own optimizer left it and without its `available_externally` code, which no
    output compiles, prints T-M10 after `<file>: function @<h>: ` or `<file>: global variable
    @<g>: ` (`global value @<g>: ` for another global), each line once, and then runs no LTO
    and writes no output, so at one `-O` level an LTO link refuses what `clang -c` refuses for
    the same units (a use that a unit's own optimizer folds away is accepted at `-O2` and
    refused at `-O0` in both, as for a native undefined symbol), except at `-O0` for a use in an
    `available_externally` body that `always_inline` keeps, which `clang -c` refuses there and
    an LTO link accepts; P0 then meets T-M10 in LTO's code generation only for a use that LTO's
    optimizer makes;
  - reports hand-written IR whose attributes do not parse or do not fit the declaration's IR
    type as `managed call '<f>' has invalid "msil-managed-*" attributes: <reason>`;
  - and turns every other declaration, in place, into an internal `noinline` definition
    with the attribute `msil-managed-stub` and an `unreachable` IR body (delivery kind K5 of
    plan 5.14.1, as amended for MC-1), so no call is redirected; a declaration that nothing
    calls becomes a stub too.

  The AsmPrinter then writes the stub's body instead of its machine instructions, as M27's
  throw helper is written: in whole-program text the run-time tests of the `enum` conversions
  first ("Output forms" below), then the length loops of the string arguments, then the `this`
  handle, the arguments, exactly one access (`call` for a static method, `callvirt` for an
  instance method of a reference type, a value-type `this`'s form above, `newobj`, `newarr`, `ldsfld`, `ldfld`), the result conversion and `ret`, with
  `msil_catch` inside the clause.
  The stub's locals (one length per UTF-8 or UTF-32 argument; with `msil_catch` the code and
  the result) follow the function's own, and `MSILStackCheck` raises `.maxstack` to the
  body's depth. The members and types are new MC operand kinds (`MSILMemberRefExpr`), which
  objects encode as `[msil.bcl]` MemberRefs, TypeRefs (nested types included) and `SZARRAY`
  TypeSpecs, and a static method or static field whose TYPE is written `valuetype T` (T neither
  a primitive with a one-byte signature form nor `GCHandle`) as a MemberRef on the TypeSpec
  `valuetype T`, which `msil-ld` checks as that spelling (MK3) and links with T's TypeRef as its
  parent (a static method that T only inherits is linked on its declaring type instead, above);
  the stub-internal members (`GCHandle`, the encoders, `String::.ctor(char*)`) are
  ordinary BCL references. A `setjmp` caller wraps a call of a stub like any other call that
  may `longjmp` (M27's `MSILLowerSjLj` has no exemption for stubs), because .NET code that a
  stub calls can call back into C ("Calls from .NET into C" below) and a `longjmp` from there
  crosses the stub.
- **Exports and start-up calls (plan 5.20.4 MR2 and MR4 as amended for D6).** A managed-call
  declaration may also carry `dllexport`, `constructor` (or `constructor(priority)`) or
  `destructor`. For each, clang's CodeGen (`clang/lib/CodeGen/CGMSILManagedCalls.cpp`) defines a
  *forwarder*: a function with the managed call's parameters, the attribute
  `"msil-managed-forwarder"="<s>"` and a body that only calls `__msil_mc.<s>`, which the backend
  compiles like any other function. The unit's own calls still call the stub.
  - `dllexport`, on the Windows triples: the forwarder is `<s>` itself, `weak_odr` and
    `dllexport` in the COMDAT group `<s>`, returning the stub's result, so every unit that
    declares the managed call defines it and `msil-ld` keeps one and exports it; as any
    `dllexport` definition does, it makes a Windows `-shared` link export only the `dllexport`
    definitions (unless `--export-all-symbols`). A unit that declares the C name without the
    attribute calls the forwarder, so MR2's failed link (above) does not apply to an exported
    name. Any other non-local definition of `<s>` in a CIL object or bitcode input is T-M21, and
    a variable or function definition of that name in the same unit is T-M25. On the Linux
    triples and `msil64-unknown-dotnet` clang ignores `dllexport` and `dllimport` with its usual
    warning (`unknown attribute 'dllexport' ignored`, or for `__declspec`, `__declspec attribute
    'dllexport' is not supported`); on the Windows triples `dllimport` is accepted and changes
    nothing.
  - `constructor`: the forwarder `__msil_mc_ctor.<s>` returns `void`, is `linkonce_odr` and
    hidden in a COMDAT group of its own name, and has an `llvm.global_ctors` entry at the
    attribute's priority (65535 without one) keyed to that group, so the member is called once
    before `main` however many units declare it. A `static` declaration gets an internal
    forwarder with an unkeyed entry, called once per unit. The forwarder passes on what the
    target passes a global constructor: nothing on the Windows triples and
    `msil64-unknown-dotnet`, and `argc`, `argv` and `envp` on the Linux triples, where the
    declaration may take a prefix of C parameters that lower to (`int32`, `native int`, `native
    int`); any other parameter list is T-M19. A result is discarded, as a native constructor's
    is, so a handle result keeps its object alive until exit, which the handle rules (above)
    allow.
  - `destructor`: the forwarder `__msil_mc_dtor.<s>` is registered in `llvm.global_dtors`, and
    the backend refuses it as it refuses every global destructor, `global destructor @<s> is not
    supported for MSIL yet`, until destructors run (M29 on the host triples, P-2 on the portable
    ones). It takes no parameters on any triple (T-M19).
  - A constructor or destructor managed call cannot have `msil_catch` (T-M20, reported instead
    of T-M19): nothing would read its code.
  - A unit defines the forwarders of every managed call that it declares with these
    attributes, also of one that it never calls, and so does a unit that gets the declaration
    from a precompiled header (`-include-pch`, clang-cl's `/Yc` and `/Yu`) or from a header
    module (a module-map module or a C++20 header unit, through `-fmodule-file` or implicit
    modules): whether or not it names the managed call, it gets the forwarders, their
    `llvm.global_ctors` entries and the eighth operand (below) that the same unit built with
    `-include` gets. A header module's file gives them to every unit that loads it, also to
    one that does not import it (an unnamed `-fmodule-file=<file>` loads the file at startup,
    while `-fmodule-file=<name>=<file>` and implicit modules load it on import), and with them
    the forwarders of every submodule, an explicit submodule included, as such a unit also
    emits the constructor functions defined in the module's headers. A C++20 named module's
    own object defines them, whether it is compiled from the module's source or from its BMI
    (`--precompile`, then `-c` of the `.pcm`); an importer defines them only when it names the
    managed call (a call, for example), and COMDAT keeps one.
  - Names that start with `__msil_mc_ctor.` or `__msil_mc_dtor.`, like `__msil_mc.`, are
    reserved: an asm label that starts with one is T-M22, and a non-local definition of such a
    name other than clang's forwarder is T-M23 (never the internal forwarder of a `static`
    declaration, a local symbol).
  - The eighth operand of an external declaration's `!msil.managed.calls` entry lists the
    attributes (above), so units that agree in everything else but disagree about them fail
    T-M17's second form, which `msil-ld` reports in every link ("`msil-ld`: units that
    disagree" below): it compares the bitcode inputs' eighth operands and the CIL objects'
    shared forwarders (the weak `<s>` in its COMDAT group, the priority of the
    `__msil_mc_ctor.<s>` entry), and llc the eighth operands of a module that `msil-ld` did
    not link (slot P0, above). Two functions of one unit that share `<s>` must agree in these
    attributes too (T-M24).
- **Output forms (plan 5.20.6).** In a CIL object the stub is an internal method of the
  object, never a global or exported symbol and never bound late, and its member and types
  are `[msil.bcl]` requests that `msil-ld` binds. In standalone text (`clang -S`, llc) the
  stub is printed with its body and its scopes are `[mscorlib]` or the declaration's
  ASSEMBLY (single-quoted when it is not a dotted name), one scope for all of the
  declaration's types (ASSEMBLY, above), and a value-type `this` method access is in a final
  form, while a static method that a value type or an enum only inherits stays `call V::M` and
  throws at run time (above): **the text is not checked** against any reference, as an explicit
  import's P/Invoke is not, so ilasm assembles it, and it runs only where each of those types
  resolves through that one assembly, defined there or forwarded by it (a `System.dll` member
  with an `mscorlib` type among the declaration's types needs an assembly that resolves both,
  such as `"netstandard"`, above); a wrong member, signature or scope appears only when the
  program runs (`System.MissingMethodException` and
  its kin). The stubs of whole-program text (`-S`, llc and `--lto-emit-asm` text, with or
  without references) make two of the checks that `msil-ld` makes of an object (T-M16 and T-M7,
  below) when they run. The `castclass` of a `this-obj` handle, the `unbox` of a `this-val`
  handle and, right after a constructor's `newobj`, a class's `castclass` and a value type's
  `box` name TYPE as a type specification of its declared kind (`castclass class [mscorlib]T`,
  `unbox valuetype [mscorlib]V`, `box valuetype [mscorlib]V`; `System.String` and
  `System.Object`, and the primitive value types such as `valuetype System.Int64`, keep their
  plain name), so a value type named without `valuetype` for an instance member or a
  constructor, or a reference type named with it, fails at the stub's first call with
  `System.TypeLoadException` (`Could not load type '<T>' from assembly '<program>, ...' due to
  value type mismatch.`). And before anything else, outside any `msil_catch` clause, the stub
  tests the type of each `enum` parameter, then of an `enum` result or field read, as C#'s
  `typeof(E).IsEnum` and `sizeof(E)` would (`ldtoken`, `Type::GetTypeFromHandle`,
  `Type::get_IsEnum`, `sizeof`): when it is not an enum of the C integer's width, the stub
  throws `System.InvalidProgramException` with T-M7's text, where an unchecked call could
  compute a wrong value on any runtime. Declarations that `msil-ld` accepts run as before, and
  objects, object-form text and linked images carry neither check. The text declares `.assembly
  extern` only for `mscorlib`, so for any other ASSEMBLY ilasm adds the reference itself, after
  the warning `Reference to undeclared extern assembly '<name>'. Attempting autodetect`, and the
  reference depends on the ilasm. The .NET Framework ilasm finds an assembly of the GAC and
  writes its identity (`System` 4.0.0.0 with the key `b77a5c561934e089`), and its image runs on
  the .NET Framework 4.8, .NET 8 and .NET 10; the NuGet ilasm (10.0.12) writes `.assembly extern
  System { .ver 0:0:0:0 }` with no key, and its image runs on .NET 8 and .NET 10 but throws
  `System.IO.FileNotFoundException` (`Could not load file or assembly 'System, Version=0.0.0.0,
  Culture=neutral, PublicKeyToken=null'`) on the .NET Framework. An assembly outside the GAC
  gets that keyless 0.0.0.0 reference from both (the Framework ilasm adds the warning `Failed to
  autodetect assembly '<name>'`), which the three runtimes resolve to a library without a strong
  name beside the image. So text for the .NET Framework that names a GAC assembly is assembled
  with the Framework ilasm, or the program is linked through `msil-ld`, whose references give
  each assembly its identity. The text cannot declare the reference itself: without references
  the compiler knows no version or key, and a keyless `.assembly extern System { }` stops the
  Framework ilasm's lookup, so its image throws the same `FileNotFoundException` on the .NET
  Framework. `--lto-emit-asm` text is printed the same way, with the same run-time checks, and
  never bound (plan 5.11.8), but
  with `--reference` `msil-ld` still runs its checks on the merged module's declarations, and
  a value-type `this` method access is written in its final form, and a static method that a
  value type or an enum only inherits calls its declaring type (above).
- **`msil-ld`: binding and checks (plan 5.20.7).** M21's binder binds each member unchanged:
  with references any public member binds by name and full signature (a wrong one gets the
  existing `overloads present` diagnostics), and its scope is the defining assembly of the
  references (`mscorlib` or `System` with the .NET Framework's assemblies, `System.Runtime`,
  `System.Console` and their siblings with a .NET pack); without references only the
  built-in table binds (`msil-ld --print-bcl-table`), and any other member or type is
  5.11.7's `.NET member '<x>' is not in msil-ld's built-in mscorlib table; pass
  --reference=<reference assemblies>`, which covers `msil_catch`, `castclass` and `isinst`
  types too. An image meant for the .NET Framework and modern .NET alike binds against the
  Framework's assemblies or the table, never a .NET pack. `lld/MSIL/ManagedCalls.cpp` finds
  each stub's one member access in the objects (a stub of another shape is an internal error,
  `<object>: managed call '<f>': the stub's body makes more than one member access; the object
  needs a matching toolchain`, and so, with the same ending, are a `constrained.` prefix that
  is not directly before the access and a `constrained. V` access of a member that V does not
  have or that another type declares; the stub's access is a static or reference-type access, the
  value-type `this` placeholder, or a final form above), pairs the member's parameters with
  the stub's, rewrites a value-type `this` placeholder in place to its final form, then:
  - **The Framework value-type hazard.** The .NET Framework 4.8 JIT silently accepts a scalar
    where a method takes a struct (recon `portable-mc1.md` 3.6: two `int32`s passed to
    `DateTime::op_Equality` give `True` there, while .NET 8 throws `InvalidProgramException`),
    so a wrong enum pairing would run on the Framework with a wrong value. With references,
    every `valuetype E` parameter fed from an integer must be an enum whose underlying type has
    that integer's width (T-M7, from the referenced TypeDef), and so must a `valuetype E`
    result or field read (other than `GCHandle`) that the C result takes as an integer (T-M7's
    result form): a `DateTime` read as a C integer, or an `int64`-backed enum read as `int`,
    is a link error, not a wrong value or an unexplained `InvalidProgramException` at run time.
    The `--lto-emit-asm` check makes the same comparison from the IR's result width, and the
    stubs of whole-program text make it when they run ("Output forms" above). A value
    type is T-M8 in a link
    without references, which has no TypeDef to check, except `GCHandle`, whose kind MC-1's
    table rows fix. The built-in table has no enum, so an enum parameter always needs
    references.
  - With references, TYPE's `valuetype` prefix and the `boxed`, `this-val`, `box` and `unbox`
    uses must name a value type, and the `obj`, `this-obj` and `castclass` uses a reference
    type (T-M16), and every `msil_catch` type must derive from `System.Exception` (T-M9).
    Without references a catch type binds only as a table type and its base is not checked: an
    entry that names a table type that is not an exception never matches, so the exception
    escapes loudly. The table's exception types after MC-1 are `EntryPointNotFoundException`,
    P-1a's `PlatformNotSupportedException` and MC-1's `DecoderFallbackException`; M27's
    `Exception` and `ExternalException` are table types too, but T-M11 refuses them.
  - With references, reading a literal (`const`) field, a `field T` or `instance field T`
    member whose FieldDef has the `Literal` flag (`System.Int32::MaxValue`), is T-M18,
    `managed call '<f>': reading the literal field '<T>::<F>' is not supported for MSIL yet`:
    such a field has no storage, so its `ldsfld` would link and then throw
    `System.MissingFieldException` at the first call on every runtime. Without references the
    flag is not seen; the built-in table has no field.
  - A type that the references do not define is left to the binder's own error, and each text
    is reported once per link. `--lto-emit-asm` with `--reference` runs the same checks on the
    `msil-managed-*` attributes of the merged module (with the IR's integer widths) before
    code generation; without references it makes none of them, while the stubs of its text, with
    or without references, check TYPE's kind and each `enum` conversion's type when they run
    ("Output forms" above).
  - Bitcode needs no hook of its own: an undefined `__msil_mc.*` name is never bound late,
    because `mayBindNatively` already refuses every toolchain name, LTO code generation
    defines the stub, and the import annotation of the merged module skips declarations with
    `msil-managed-type`. No native library is ever consulted for a managed call.
  - The built-in table gains 15 rows (plan 5.20.13, `BCLMemberId` 31 to 45), all required and
    mscorlib-safe: `GCHandle` with `Alloc(object)`, `ToIntPtr`, `FromIntPtr`, `get_Target` and
    `Free`; `Encoding` with `GetString(uint8*, int32)`; `UTF8Encoding` with `.ctor(bool,
    bool)`; `UTF32Encoding` with `.ctor(bool, bool, bool)`; the type
    `DecoderFallbackException`; and `String` with `.ctor(char*)`. The table has 46 entries, 43
    of them mscorlib-safe (M27's 28 and these 15), which `check-mscorlib-safe.py`'s
    accessibility probe proves public on .NET Framework 4.8, .NET 8, .NET 10 and WSL .NET 10.
    A managed member equal to a table row shares its MemberRef.
- **`msil-ld`: units that disagree (plan 5.20.4 MR4 and 5.20.3 T-M17 as amended in section 12;
  the user's pick "Option B" in the next-step box, 2026-11-10).** `msil-ld` decides T-M17 for
  every external managed call that two or more units still declare, once per name, in object,
  mixed and every LTO link (one module, `--lto-partitions` above 1, ThinLTO and
  `--lto-emit-asm`), whether or not a unit forwards the call. A CIL object declares it by its
  stub, and a bitcode input by the undefined `__msil_mc.<s>` that its symbol table lists: a unit
  whose optimizer deleted its last call of `<s>`, and with it the declaration, takes no part,
  so, as for a native undefined symbol, the verdict on a call that only dead code makes can
  depend on `-O` (`msil/test/M3/13-managed-calls/dead-call-binding.test`), and rarely on the
  link mode, since the `-flto` compile step's pre-link pipeline does not delete exactly the
  calls that `clang -c`'s pipeline deletes (it keeps an `available_externally` function's body
  at `-O1` and above, which `clang -c` deletes). A link that fails prints T-M17's text after
  `msil-ld: error:`, once per name, and writes no output.
  - CIL objects are compared by their stubs, as text that names what each token refers to,
    and a bitcode input in a mixed link by the stub that its declaration alone makes: units
    whose stubs differ get the first form, and units with equal stubs but different forwarders
    (above) the second.
  - Bitcode inputs are compared before LTO by their `!msil.managed.calls` entries, then by their
    declarations' function types, then by the stubs that their declarations make (the last is
    the MC-1 triage agent's decision, not a user decision): entries that differ only in the
    eighth operand give the second form, and every other difference (ASSEMBLY aside, below) the
    first, such as `int` against `long long`, or on `msil64-unknown-dotnet` a `char` result
    declared in a unit built with `-funsigned-char` and in one built without it, whose stubs
    extend the result differently (a narrow `val` parameter's `signext` against its `zeroext`
    makes equal stubs and links, while an `enum` parameter's does not, because the stub's IL
    parameter type follows its `zeroext`). Two different entries of one name in one input count
    too: an input that `llvm-link` merged from several units keeps every unit's entry, also that
    of a unit whose own declaration its optimizer deleted, but one declaration, with the first
    unit's attributes, while each unit's calls keep their own. Its units are not compared by
    their stubs, but `msil-ld` refuses such an input before LTO, as llc refuses such a module,
    where a later unit's call outside an `available_externally` function has another function
    type or a `signext` or `zeroext` of its own that would change the first unit's stub (above):
    units that differ only in a narrow result's `signext` and `zeroext`, or in an `enum`
    parameter's, fail there too, with one T-M17 line in every LTO link, and units that `msil-ld`
    accepts as separate inputs, such as ones that differ only in a narrow `val` parameter's,
    still link (clang never writes such an input). The same check refuses, before LTO, one
    unit's own call through a cast pointer that does not match its declaration, as `clang -c`
    refuses it (at `-O0` `clang -c` also refuses such a call in an `available_externally` body
    that `always_inline` keeps, which `msil-ld` leaves out).
  - ASSEMBLY (the MC-1 triage agent's choice, following Claude's stated preference; not a user
    decision): a link that writes an image binds every member by name against its references, so
    ASSEMBLY never makes two units differ there (objects name `[msil.bcl]`, and the entries are
    compared without it); `--lto-emit-asm`, whose text keeps one stub for every unit's calls and
    names its scope, compares the scope that the text would name, ASSEMBLY or `mscorlib` without
    one, so `"System"` beside no ASSEMBLY is T-M17 there and `"mscorlib"` beside none is not
    (`lld/test/MSIL/managed-calls-assembly.test`).
  - A CIL object that an archive gives only after LTO, for a symbol that LTO's code generation
    references (a `puts` that the optimizer made of `printf`), is compared after LTO in the same
    way, with the units that declared the name before LTO (the bitcode inputs read again from
    their files: the MC-1 triage agent's choice, following Claude's stated preference; not a
    user decision) and with the other such objects (`managed-calls-late.test`).
  - `MSILLinkHooksPass` then removes `!msil.managed.calls` from every module that LTO compiles,
    so slot P0 compares no entries in `msil-ld`'s links and no LTO partition or ThinLTO module
    repeats T-M17. `msil-ld` reports a bitcode input's direct call that does not match its
    declaration, made through a cast pointer or kept in an `llvm-link`ed input (above), and its
    T-M10 (slot P0's bullet, above) itself, before LTO, and prints each error that slot P0 still
    reports in LTO's code generation (the invalid-attributes error, and T-M17 or T-M10 for a
    call or a use that LTO's optimizer made) once, however many modules LTO compiles.
- **The portable triple.** On `msil64-unknown-dotnet` the same rules apply, with `wchar_t *` as
  the UTF-32 form and `c.dll`'s errno numbers as natural codes (`EILSEQ` is 84). No portable
  link passes `--reference` before P-2 (brief Q30 (a) makes P-2's `c.dll` bind `System.*`
  through the build host's Framework 4.8 implementation assemblies), so a portable program can
  call only built-in table members today, and no enum or other value type but `GCHandle`.
  MC-1's own gate proves MC-1 on the host triples (brief Q11 (a)): its llc and lld tests carry
  `msil64-unknown-dotnet` cases, and `msil/test/Portable/02-managed-calls` runs in the
  post-commit `Portable` legs only.
- **Not supported (plan 5.20.14).** Spans and byrefs (`ref`, `out`, `in`, `Span<T>`); C
  structures by value as .NET structures (only enums as integers and opaque boxed handles);
  delegates made from C function pointers (P-3's MC-3 piece, over M28's delegate constructor):
  a managed call of a class's `.ctor(object, native int)`, the shape of a delegate's
  constructor, or of `Marshal::GetDelegateForFunctionPointer` is T-M2 (`... is not supported
  for MSIL yet`) until then, and one that names a delegate type with `valuetype` is T-M16 in a
  link with references (T-M8 without) and throws `System.TypeLoadException` at its first call
  from whole-program text ("Calls from .NET into C" below says how .NET code can still call
  C); generic types and methods; field writes and events; C++ member functions and
  templates, and the replaceable global allocation and deallocation functions, as managed-call
  subjects (T-M13); the address of a managed-call function (T-M10);
  checking `-S` text against references; a header generator; typed and delegate-accepting
  export overloads for C# callers (FeatureIdeas.md item 3); types defined by C code; and
  inline IL. These wait for the fuller managed calls after Phase 3. A managed call with
  `destructor` waits for global destructors instead (M29; P-2 on the portable triples).
  Object references without GCHandles came with R-a for C and come with R-a2 for C++, while
  exports, calls between files, callbacks, function pointers, C++ byrefs and globals with
  references stay with R-b (plan 5.20.14 as amended in section 12).
- **Calls from .NET into C.** .NET code can call C functions without a managed call, and the
  toolchain neither sees nor checks such calls. Reflection finds a C function with external
  linkage, a `public` static method of `<Module>`, by its name (`Module::GetMethod`):
  `MethodBase::Invoke` checks the arguments it passes (`ArgumentException`,
  `TargetParameterCountException`), and `Delegate::CreateDelegate` builds a delegate over it
  that .NET checks (a mismatched signature throws `ArgumentException`). .NET code that is given
  a C function's address as a `native int` can call it with `calli`, whose signature nothing
  checks, as in any .NET code. A `longjmp` out of a C function that .NET calls through `calli`
  or through such a delegate's `Invoke` reaches the `setjmp` caller across the stub; one out of
  a reflection call (`MethodBase::Invoke`, `Delegate::DynamicInvoke`) ends the program with
  `System.Reflection.TargetInvocationException`. Reflection can also construct a delegate over
  the raw address (`Activator::CreateInstance` of a delegate type with the address, from .NET
  code or from C through managed calls): nothing checks it, as in any .NET program, and it is
  not supported. Today, and always on `msil64-unknown-dotnet`, a C function's address is its
  managed method's (`ldftn`), which a managed `calli` calls; from M28 on the host triples it is
  native-callable (plan 5.15.3), so .NET code calls it with an unmanaged `calli` in the
  platform's C calling convention, while a managed `calli` on it fails fast on .NET 8 and 10
  (the .NET Framework still runs it) and a delegate that `Activator::CreateInstance` builds
  over it crashes (both simulated before M28). On `msil64-unknown-dotnet`, C code that runs on
  several threads, whether .NET code or the C program itself starts them, shares `c.dll`'s
  single-threaded C state until P-3 (the thread caveat of "errno (plan 5.19.5)" above, brief
  Q16 (a); that it covers threads that a C program starts itself is Claude's reading), and from
  P-2 a host that is not a C program loses no output, because `c.dll`'s standard streams stay
  unbuffered until a C program's start-up (brief Q28 (b)).
- **Leftovers of P-1b and M27.** On `msil64-unknown-dotnet` a declaration with
  `import_name` alone was accepted before MC-1, its import name dropped and the call bound by
  its C name; it is now an explicit import like `import_module` and gets T-P2's text with the
  import name, `'<f>' is declared with import name '<n>', which msil64-unknown-dotnet does not
  support: the portable target binds no native code`, in the backend and for bitcode in
  `msil-ld`. `msil-ld` now reports T-P2 for every bitcode declaration with an import module (a
  variable included) or a lone import name before LTO, in images, `-shared` links and
  `--lto-emit-asm` text alike; under `--lto-emit-asm` an external variable with
  `import_module` used to get 5.10.14's data-import error instead
  (`lld/test/MSIL/portable-import-module.test`). `lld/test/MSIL/lto-sjlj.test` pins the
  reports of an `msil64-unknown-dotnet` `sigsetjmp` site whose mask is known only at run time,
  linked without `c.dll` (P-1r R1), `never-bind.test` pins N4's error for a variable named
  `longjmp` under `--lto-emit-asm`, and `clang/test/CodeGen/MSIL/portable-abi.c` pins the
  caller's `byval` alignment (16 and 32) of the over-aligned `Al16`/`Al32` aggregates in
  variadic calls on both portable triples.
- **Verification** (plan 5.20.11 MT2). The stub bodies pass `msil-verify.py` with the existing
  allow-list; the handle dereference through `box` and `unbox` verifies cleanly with ILVerify,
  and the filter clauses are M27's shape. A new verifier class in a stub is a defect, not an
  allow-list change.
- **Tests.** `msil/test/M3/13-managed-calls` holds 31 split-file tests on the host triples: 23
  `%{msil_prog}` programs (`dead-call-binding` at `-O2` only, with RUN lines of its own for its
  other link modes), and `text-stubs`, `static-same-file-name`, `mixed-link` and the five tests of
  whole-program text's run-time checks (`text-checks`, `text-value-type-as-reference`,
  `text-reference-type-as-value`, `text-enum-param` and `text-enum-result`), which have RUN lines
  of their own (below). `static-call`, `strings`, `wide-strings`, `handles` and `shared` bind
  through the built-in table with no reference, and `text-stubs` and the five text-check tests
  need none; the other twenty link with `%{msil_refs_netfx}` (`--reference` to the .NET Framework
  4.8 implementation assemblies `mscorlib.dll` and `System.dll` of
  `%WINDIR%/Microsoft.NET/Framework64/v4.0.30319`, feature `msil-refs-netfx`), whose images run on
  the Framework, .NET 10 and WSL .NET 10, except
  that `ctor-argc` runs on the Linux triple only and `exported` on the Windows triple only.
  `static-call` (`Buffer::MemoryCopy`, `Marshal::AllocHGlobal`, `BitConverter::GetBytes(int32)`
  and `Environment::GetCommandLineArgs()` with their array handles freed once), `enum-args`
  (`FileMode`, `FileAccess`, `FileShare` and `SeekOrigin` as integers), `console`
  (`Console::OpenStandardOutput()` and `Stream::Write`), `shared` (a `-shared` library's exported
  functions make managed calls of their own, and the program frees a handle the library returned),
  `static-units` (two files each declare `static` managed calls `get` and `pick` for different
  `Math` members, `pick` with the same C prototype in both, each calling its own, through objects
  and LTO), `static-value-members` (`DateTime::get_Now` and the field `TimeSpan::Zero` with the
  TYPEs `valuetype System.DateTime` and `valuetype System.TimeSpan`, which objects carry as
  TypeSpec parents, and `get_Now` again with the TYPE `System.DateTime`), `ctor-once` (an external
  constructor managed call of `Console::WriteLine()`, declared in two files, runs once before
  `main`), `ctor-per-unit` (a `static` one runs once per file), `ctor-argc` (a constructor managed
  call takes the `argc` that the Linux start-up passes), `exported` (a `-shared` library's
  `dllexport` managed call of `Math::Abs`, which the program calls directly and through a pointer,
  while the library's own calls go through its stub) and `dead-call-binding` (two files bind one
  external managed call `f` to `Math::Abs` and to `Math::Sign`, the second only in a call that its
  own optimizer deletes at `-O2`, where the program links and runs as CIL objects, mixed, through
  full LTO, ThinLTO and two LTO partitions, while at `-O0` each of those links fails with one
  T-M17 line) put each managed declaration under
  `#if defined(__MSIL__)` with a C fallback that the native oracle builds; `strings` (a UTF-8
  round trip of non-ASCII text through `Marshal::StringToHGlobalUni(string)` and invalid sequences
  mapped to the C library's `EILSEQ`), `wide-strings` (`char16_t *`, `char32_t *` and
  `wchar_t *`), `value-types` (`DateTime`'s constructors, `this-val` getters and boxed results),
  `field-read` (`Stopwatch.Frequency` with ASSEMBLY `"System"`, `String.Empty`,
  `DateTime.MinValue`), `arrays` (`newarr`, `Marshal::Copy`, `System.Array`), `conversions`
  (`GCHandle::Alloc` and `GCHandle::ToIntPtr` as `gch` values, `Char` members from `char16_t`,
  `Single` and `Math` members on `float32`, the 0.0 that `msil_catch`'s handler returns for
  `float64` and `float32` results, `Double::Parse` and `Single::Parse` of a string that is not a
  number, printed as bit patterns and checked on the .NET Framework too, and instance field reads
  through `this-val` and `this-obj` handles), `inherited` (`GetHashCode`, `Equals`, `ToString` and
  `GetType`, which `ComTypes.FILETIME` only inherits, through `this-val` handles, with `Guid`'s
  own `GetHashCode` and `ToString` as the declared-member control, and the static methods
  `Enum::GetNames` (through `DayOfWeek`, with and without the `valuetype` prefix) and
  `Object::ReferenceEquals` (through `Guid`), which those value types only inherit, called on
  their declaring type; it also requires `msil-ilverify` and `msil-peverify`, and its image must
  pass both verifiers, through objects and under LTO),
  `interfaces` (members called through interface types: `ICollection::get_Count`,
  `IEnumerable::GetEnumerator` with `IEnumerator::MoveNext` and `get_Current`,
  `ICloneable::Clone`, `IComparable::CompareTo` on strings, `IDisposable::Dispose` on a
  `MemoryStream`, and an array passed to `ArrayList`'s `ICollection` constructor), `narrow-values`
  (`int8`, `uint8`, `int16` and `uint16` values with the high bit set through `Math::Max`
  overloads, the sign-mismatched pairs of the `val` row, its `uint32`, `uint64` and `native uint`
  cells with the high bit set and its `int64` cell below zero, `char` values at or above U+8000,
  `bool` arguments from 2, 256 and -1 and from `char`, `short` and `unsigned short` values
  narrowed from wider ones, a `_Bool` passed to `bool` and `uint8` parameters, and a `_Bool`
  result of `Convert::ToByte` and `ToSByte`) and `null-handles` (a 0 `this-obj`, `this-val` or
  `boxed` handle is null and the call throws `NullReferenceException`, a 0 `this-gch` value throws
  `InvalidOperationException`, each mapped by `msil_catch`, and a 0 `obj` argument is null and
  succeeds) have hand-written expected files under the new reason "managed member, no native
  oracle" of plan 5.17.4; `handles` (`newobj`, `callvirt`, a property getter, `GCHandle::Free`
  exactly once, then a wrong-type handle failing `castclass` with `InvalidCastException`) and
  `catch-map` (missing files and directories through `FileStream`'s constructor and `File` members
  mapped to their codes, the order of the entries, an invalid UTF-8 path, then an unlisted
  `ArgumentException` escaping) are loud failures. Eight tests have RUN lines of their own and no
  `.expected` file. `text-stubs` compiles, at `-O0` and `-O2`, `clang -S` text with `this-gch`
  stubs (`GCHandle::get_IsAllocated` and `Free`) and `this-val` stubs (`DateTime::get_Ticks`, and
  `GetHashCode`, `Equals`, `GetType` and `TimeSpan`'s `ToString` in `System.Object`'s form),
  checks those final forms, assembles the text with ilasm, verifies it and runs it on the leg's
  runtimes and, with `msil_run_netfx`, on the .NET Framework. `static-same-file-name` compiles two
  files named `u.c`, in two directories, with `-flto`: their `static` managed calls `get` bind
  different `Math` members and keep two IR names, while their equal declarations `twin` share one,
  and the program links through full LTO at `-O0` and `-O2` and through ThinLTO at `-O2`.
  `mixed-link` declares one managed call with `constructor(300)`, and `dllexport` on the Windows
  triple, in a CIL object and a bitcode file of one program, which links with no diagnostic and
  prints one blank line before `main`; on the Windows triple the two files also link `-shared`,
  which exports it. The five text-check tests compile, at `-O0` and `-O2`, `clang -S` text and,
  from `-flto -c` bitcode, `msil-ld --lto-emit-asm` text without references, assemble both with
  ilasm and run them on the leg's runtime, on it again with `DOTNET_TieredCompilation=0` and, with
  `msil_run_netfx`, on the .NET Framework: `text-checks` (right declarations of every row that the
  text checks, interface members and the constructors of classes and value types among them, and
  of rows that keep their TypeRef) checks the checks in both texts, verifies both images and runs
  them against its CHECK lines; `text-value-type-as-reference` and `text-reference-type-as-value`
  (a value type declared as a class, for a getter and a constructor, and classes declared
  `valuetype`, for getters and for `System.Action`'s `.ctor(object, native int)` given a C
  function's address) end with `[unhandled exception: System.TypeLoadException]` and the type
  loader's `... due to value type mismatch`; `text-enum-param` and `text-enum-result` (structs,
  wrong-width enums and a primitive value type passed or read as integers, one in a stub whose
  `msil_catch` lists `InvalidProgramException`) end with
  `[unhandled exception: System.InvalidProgramException]` and T-M7's text. The directory runs in
  `p3-full` and `wsl-p3`, and MC-1's gate also runs it under `msil_pipeline=lto`, on Windows and,
  through WSL, on `x86_64-unknown-linux-gnu-msil`, each on .NET 10 and on .NET 10 with
  `DOTNET_TieredCompilation=0`. Under `msil_equiv=1` ten of its `%{msil_prog}` tests skip O4
  (`msil/utils/equiv-allowed.txt`), because their `--lto-emit-asm` text carries the run-time
  checks and their LTO image does not.
  `msil/test/Portable/02-managed-calls` holds five tests on `msil64-unknown-dotnet` with no
  reference: four `%{msil_prog}` programs with `c.dll`, `strings` (UTF-8, 32-bit `wchar_t`,
  `char32_t` and `char16_t` strings through `Marshal::StringToHGlobalUni(string)`), `handles`
  (`EntryPointNotFoundException`'s constructor, M27's `Exception::get_HResult` through `this-obj`,
  `GCHandle::Free` once, then a handle of the wrong type failing `castclass` loudly), `catch-map`
  (invalid UTF-8 and UTF-32 arguments mapped to `c.dll`'s `EILSEQ` through
  `DecoderFallbackException`, then the same call without `msil_catch` escaping loudly) and `ctor`
  (an external and a `static` constructor managed call of `Interlocked::MemoryBarrier()` run
  before `main` beside a C constructor whose flag `main` checks, and the listing of the `-O2`
  object pins their forwarders), and `mixed-link`, which has RUN lines of its own and no
  `.expected` file: one `constructor(300)` managed call declared by a CIL object and a bitcode
  file, linked with `-nolibc` and no diagnostic, whose image keeps one forwarder and one call of
  it, and whose run checks that the forwarder and both units' stubs ran.
  `msil/test/Portable/03-sjlj` holds the first portable `setjmp`/`longjmp` execution tests (P-1r
  R1): `sjlj-self` (within one assembly), `sjlj-xasm` (between a program and a `-shared` library,
  both ways) and `sigsetjmp-mask` (a nonzero mask fails to link with N6's line, and mask 0 links
  and runs). Both portable directories run in the post-commit `Portable` legs only. FileCheck
  tests: in `llvm/test/CodeGen/MSIL` `managed-call-p0.ll` (the P0 transformation),
  `managed-call-errors.ll` (T-M10 in its forms, both forms of T-M17, the first also for direct
  calls whose own `signext` or `zeroext` would change the stub, beside calls whose extension
  changes none, equal duplicate entries giving nothing, and the invalid-attributes error of a
  misplaced or wrong `msil-managed-decl`, of the two shapes of a delegate over a C function and
  of a value type's constructor with an `enum` result), `managed-call-bodies.ll` (one stub per
  conversion row and member kind, in text and as objects through `llvm-cil-dump`),
  `managed-call-catch.ll` (the filter clause, its `isinst` order, the handler with the zero value
  that it returns for each C result type, a `float32` one included, and the clause table),
  `managed-call-access.ll` (the `this-val` and
  `this-gch` accesses: the `constrained.` placeholder in objects, the final forms in standalone
  text and after LTO's `msil-managed-decl`, and the `call D::M` of a static method that a value
  type or an enum only inherits), `managed-call-narrow.ll` (the exact narrow IL types of `enum`
  parameters and results), `managed-call-narrow-args.ll` (the narrowing of `i1`, `i8`
  and `i16` parameters that have neither `signext` nor `zeroext`, also on
  `aarch64-pc-windows-msvc-msil` and `aarch64-unknown-linux-gnu-msil`), `managed-call-scope.ll`
  (ASSEMBLY as the text scope of the member and its types, the `isinst` of catch types and the
  `box` of a value-type result included, single-quoted when it is not a dotted name),
  `managed-call-typespec.ll` (the TypeSpec parent, in objects, of a static member whose
  TYPE is written `valuetype T`), `managed-call-debuginfo.ll` (stubs made from `-g -O2` IR),
  `managed-call-forwarders.ll` (the `dllexport` and constructor forwarders, the destructor's error
  and a constructor's arguments; the `dllexport` forwarder also on `x86_64-w64-windows-gnu-msil`
  and the two aarch64 Windows triples), `managed-call-sjlj.ll` (a `setjmp`
  caller wraps its calls of stubs like any other call) and `managed-call-text-checks.ll` (the
  run-time checks of whole-program text, which object-form text and objects do not have: the
  TypeSpecs of the declared kind in `this-obj`, `this-val` and constructor stubs, and the enum
  checks), on the host x86_64 triples and `msil64-unknown-dotnet`;
  `clang/test/Sema/attr-msil-method.c` and `clang/test/SemaCXX/attr-msil-method.cpp` (every Sema
  text whole, both spellings, `__has_attribute`, the accepted forms, both `wchar_t` widths and
  `msil32-unknown-dotnet`'s ILP32 widths, and the unused-function warnings of `static` managed
  calls, none with `constructor` or `destructor` and native clang's with neither; part of
  `check-msil`),
  `clang/test/CodeGen/MSIL/msil-method.c` (the IR attributes, the `__msil_mc.` names of C and C++
  functions and the metadata operands, also on `msil32-unknown-dotnet`, whose pointers are `i32`),
  `msil-method-uniq.c` (the `.__uniq.<n>` names of internal declarations), `msil-method-clash.c`
  (T-M24),
  `msil-method-cast.c` (T-M17's first form from clang's code generation for one unit's call
  through a cast pointer on `msil64-unknown-dotnet`, to another function type or to one that
  changes only a `char` result's signedness),
  `msil-method-text-checks.c` (the run-time checks of `clang -S` text's stubs, a C `long`
  passing its target's width),
  `msil-method-forwarders.c` (the forwarders and the eighth operand),
  `msil-method-forwarders-block.c` (block-scope declarations), `msil-method-forwarders-clash.c`
  (T-M25) and `msil-method-forwarders-pch.c` (declarations from a precompiled header, clang-cl
  `/Yc` and `/Yu`, a header module and a C++20 named module); `CLIManagedSignatureTest` (25 cases:
  the signature parser, the TYPE, MEMBER and catch-type names, the shape check with its
  delegate refusals, the conversion and catch lists of the IR attributes, the stub name and its
  `.__uniq.<n>` postfix, the ILAsm scope and quoted
  names, and the eighth operand's attributes text); and in `lld/test/MSIL` `managed-calls.test`
  (managed calls of every form of TYPE, MEMBER and SIGNATURE bound through `--reference` to a fake
  pack, `Inputs/fakepack/FakeRuntime` and `FakeWidgets`, the built-in table without references,
  the refusals of a non-table member, type and catch type, and a `-shared` library that exports
  the calling function and not the stub, on a host triple and on `msil64-unknown-dotnet`, from an
  object and through LTO), `managed-calls-checks.test` (T-M7 in both forms, T-M8, T-M9, T-M16,
  T-M18 and T-M23), `managed-calls-lto.test` (no native binding of a stub name under LTO,
  `--lto-emit-asm` with and without `--reference`, its checks including
  T-M7's result form and T-M18, T-M23 before the IR merge, T-M17 for two units, as bitcode
  inputs and as CIL objects, and slot P0's line alone for a value type's constructor with an
  `enum` result), `managed-calls-forwarders.test` (exported and constructor managed
  calls in object, LTO and mixed links, one export or one constructor call per program, T-M17's
  second form, T-M21 and T-M23's forwarder form), `managed-calls-units.test` (T-M17 between the
  units that still declare a managed call, one line per name in object, mixed, full LTO, ThinLTO,
  partitioned and `--lto-emit-asm` links: a unit whose optimizer deleted the call takes no part,
  two entries of one `llvm-link`ed input count, a C++ header's inline function makes its units'
  calls, a narrow result declared `signext` in one unit and `zeroext` in another fails, and so
  does an `enum` parameter, while a narrow `val` parameter's and a `bool` result's link, as
  separate inputs and as one `llvm-link`ed input, where `msil-ld` gives the line before LTO, and
  the other errors print one line under partitions and ThinLTO), `managed-calls-address.test`
  (T-M10 before LTO's optimizer in every LTO mode, one line per holder that a bitcode input's own
  optimizer kept, after the input's name, as `function @<h>: ` or `global variable @<g>: `, so
  that an LTO link refuses what `clang -c` refuses at one `-O` level (but at `-O0` for an
  `available_externally` body that `always_inline` keeps, which only `clang -c` refuses); T-M17
  there for a unit's own call through a cast pointer or with an extension of its own, and no
  line for code in an `available_externally` function), `managed-calls-text-checks.test` (the
  run-time checks of `--lto-emit-asm` text without references, for wrong and right declarations
  of `this-obj` and `this-val` members, constructors and `enum` parameters and results; with
  references the same wrong declarations get T-M16 and T-M7 at link time, and an image carries
  no check), `managed-calls-late.test` (T-M17 in both forms for the CIL objects that an archive
  gives only after LTO, compared with the link's other units, in full LTO and ThinLTO),
  `managed-calls-assembly.test` (declarations that differ only in ASSEMBLY link in object, mixed
  and every LTO link that writes an image, and fail with T-M17 under `--lto-emit-asm` unless both
  name `mscorlib`) and `managed-calls-inherited.test` (static methods that a struct or an enum
  only inherits, bound to their declaring type in objects, full LTO, ThinLTO and `--lto-emit-asm`
  with references). `bcl-reference-option.test` pins the 15 new `--print-bcl-table` lines and
  `msil/test/M2/05-refs/mscorlib-safe.test` 43 entries.

Tests in the tree after MC-1: `llvm/test/CodeGen/MSIL` 175 (167 llc tests, 7 MIR tests and
`irsymtab-linker-options.ll`; new: the thirteen `managed-call-*.ll`), `clang/test/CodeGen/MSIL`
gains `msil-method.c`, `msil-method-uniq.c`, `msil-method-clash.c`, `msil-method-cast.c`,
`msil-method-text-checks.c` and the four `msil-method-forwarders*.c`, `clang/test/Sema` and
`clang/test/SemaCXX` gain `attr-msil-method.c` and `attr-msil-method.cpp`, `lld/test/MSIL` 145
(new: `managed-calls.test`, `managed-calls-address.test`, `managed-calls-assembly.test`,
`managed-calls-checks.test`, `managed-calls-forwarders.test`, `managed-calls-inherited.test`,
`managed-calls-late.test`, `managed-calls-lto.test`, `managed-calls-text-checks.test` and
`managed-calls-units.test`), `msil/test/M3` 69 (31 in `13-managed-calls`), `msil/test/Portable`
44 (five in `02-managed-calls`, three in `03-sjlj`), `msil/test/Programs` 248 and
`msil/test/harness` 159 (both unchanged), and `CLITests` with 488 tests in 23 suites (new: the
25 of `CLIManagedSignatureTest` and two of `CLILinkInfoTest`).

### Real .NET references in C (R-a)

R-a (plan section 6, R-a) implements plan contract 5.21, the first slice of the real .NET
references goal (the user, 2026-11-19: "What matters is when we start actually using real
referenes, without GC handle."; section 12's program order of 2026-11-21 puts R-a right after
MC-1). A C program can now hold a .NET object
as a *reference*, a value of type `T ^` where `T` is a struct that names a .NET class with the
attribute `cli_type`. A reference lives only in IL locals, arguments, results and the evaluation
stack, where the runtime tracks it, never in C memory and never through a GCHandle; outside the
stubs it is IL's `object`. Managed calls pass references to .NET members with at most one
`castclass`, and a C cast from one class to another is checked when the program runs. R-a is C
only (C++ follows as R-a2, directly before P-2) and applies on every MSIL object-format triple,
the host triples and `msil64-unknown-dotnet` alike, in `-S` and llc text, in CIL objects, under LTO
and in `--lto-emit-asm` text. It adds one IR type, `target("msil.ref")` (two entries in LLVM's
core), one clang type class, the pass slot P15, a sixth value kind of the backend, `object`, two
managed-call conversion codes, `ref` and `this-ref`, and cast stubs. It adds no link-info record
minor, trailer definition, `BCLMembers.def` row, runtime support assembly, IR intrinsic or
diagnostic group, and a module without references keeps its IL (the gate's `il-snapshot.py
--compare` of `msil/test/M1`, `msil/test/M2` and `llvm/test/CodeGen/MSIL` against HEAD's IL). The
decisions behind it are section 12's rows of 2026-11-21; only the parts that a row gives as the
user's words or picks are the user's, and the rules that are Claude's decisions or readings are
labelled so in plan 5.21.

```c
#include <cli/cli.h>                                         /* only CLI_TYPE */
#include <stddef.h>
#include <stdint.h>
typedef struct CLI_TYPE("System.Object") Object Object;
typedef struct CLI_TYPE("System.String") String String;
__attribute__((msil_method("System.Object", "ToString", "instance string()")))
String ^to_string(Object ^o);                                /* this-ref;ref: callvirt */
__attribute__((msil_method("valuetype System.Runtime.InteropServices.GCHandle", "Alloc",
                           "valuetype System.Runtime.InteropServices.GCHandle(object)")))
intptr_t gc_alloc(Object ^o);                                /* ref;gch: a ticket */
static intptr_t kept;                                        /* C memory keeps tickets */
static String ^name_of(Object ^o) {
  if (!o) return NULL;                                       /* a NULL test; NULL converts */
  kept = gc_alloc(o);
  return to_string(o);                                       /* the object's override runs */
}
static String ^as_string(Object ^o) { return (String ^)o; }  /* throws if not a string */
```

(`ToString` binds only with `--reference`; the `GCHandle` members are in the built-in table.)
GettingStarted.md section 3, ".NET references in C", has a complete program.

- **The class structs (plan 5.21.2).** The attribute `cli_type(N)`, in the GNU and the
  `[[clang::cli_type(N)]]` spelling, goes on a struct (anything else is clang's attribute-subject
  error) and exists on the MSIL object-format triples only: elsewhere it is clang's `unknown
  attribute 'cli_type' ignored` warning, and `__has_attribute(cli_type)` is 1 exactly on MSIL
  triples. clang's attribute reference documents it (`AttrDocs.td`). `<cli/cli.h>`, a header
  among clang's own resource headers (`clang/lib/Headers/cli/cli.h`, installed as
  `lib/clang/<major>/include/cli/cli.h` by the `clang-resource-headers` component), holds only
  `#define CLI_TYPE(N) __attribute__((cli_type(N)))`, and on any other triple it stops with
  `#error "<cli/cli.h> is only available on the MSIL targets"` (it tests `__MSIL__`); the header
  is the user's pick "(a) <cli/cli.h> header".
  - N is MC-1's TYPE grammar without `valuetype`: `"Ns.Name"`, `"Ns.Outer/Inner"` for a nested
    class, or an array `"<elem>[]"` whose element is a listing primitive, `string`, `object` or
    `class Ns.T`. Anything else is T-R1 with a reason: `value types are not supported for MSIL
    yet` for `valuetype ...`, `'<t>' is a signature type; name the type by its full name, for
    example 'System.String'` for a primitive alone (`"string"`, `"int32"`), `a type is named
    without a resolution scope` for a text that starts with `[` (`"[mscorlib]System.String"`, an
    array type such as `"[mscorlib]System.String[]"`, and `"[mscorlib]"` alone) and for an array
    type whose element's first word, `class` or `valuetype`, is followed by a `[`
    (`"class [x]Ns.T[]"`, `"valuetype[x]Ns.V[]"`; `valuetype` followed by a space gets the
    value-type reason first), `a pointer type is not a .NET reference type` for a trailing `*`,
    and MC-1's reasons otherwise (a `class ` prefix outside an array is one). Refusing the short
    forms is Claude's decision; allowing them later breaks nothing.
  - The *key* of a class folds every level (`class System.String` to `string`, `class
    System.Object` to `object`) and is the canonical listing text (`string`, `string[]`, `class
    System.IO.Stream`), so two spellings of one class or array, `"string[]"` and `"class
    System.String[]"`, are one key. One key is one type, whatever the structs are called: two
    `cli_type` structs that name `System.String` give one reference type, which needs no cast
    (Claude's reading of the user's "The specifc names of the C structs or C prototypes and such
    don't matter, since the attributes specify them."). The type itself prints with the class's
    *display name*, MC-1's TYPE text (`System.String`, `Ns.Outer/Inner`, `string[]`, `class
    Ns.T[]`), which diagnostics show as clang's aka text.
  - The attribute goes on the struct's first declaration; a later one repeats it or inherits it,
    else T-R2 with the note `first declared here` (an exact duplicate on one declaration is a
    warning, a different one an error). A class struct never gets a body: a class has no layout in
    C memory, so a definition with a body is T-R3, for good (value types will be marked
    `valuetype`, never recognised by a body). The kinds are classes, interfaces, `System.String`,
    `System.Object` and arrays. A misspelled class is found when a managed call or a cast stub
    binds it (`msil-ld`, or a run of `-S` text), and never when the program only holds it in
    locals, which name no type in IL. The struct may be declared at file or block scope; C++
    accepts the attribute, so C headers compile there, but refuses the caret (T-R5).
- **The type `T ^` (plan 5.21.3).** The parser is unchanged: `^` already makes a declarator chunk
  with its qualifiers, so `String ^s`, `String ^const s`, `String ^f(String ^a)`, `(String ^)o` and
  `typedef String ^R;` parse (the user's pick "Caret"). Over an unqualified `cli_type` struct the
  caret makes a reference; over a function type it stays Apple's block pointer (Claude's reading);
  over anything else it is T-R4, which replaces clang's blocks error and its `-fblocks` advice.
  `-fblocks` stays off by default on the MSIL triples, and with it both meanings live side by side.
  A qualified class (`const String ^`) is T-R19: a reference's own qualifiers follow the caret
  (`String ^const`).
  - The reference is a clang type of its own (`CLIReferenceType`, Claude's design), never a block
    pointer, which C would convert to `void *` silently: one type per key, whose sugar keeps the
    struct as written, so a diagnostic says `'String ^' (aka 'System.String ^')`. It is sizeless
    and not scalar, so clang's sizeless rules give most of the storage refusals below, and braced
    initializers stay refused; `__builtin_classify_type` gives -1 (`no_type_class`).
    Precompiled headers and `clang -cc1 -ast-merge` carry it, `-ast-dump` shows it,
    `-ast-print` prints a truth test as `r != 0` (below), and `-g` describes it as a
    forward-declared structure named by the display name, as WebAssembly's reference types are.
  - Mangling: none yet (R-a2's); a C `overloadable` function with a reference in its type gets
    `cannot mangle this .NET reference type yet` in both manglers, once per place where the
    mangler meets the type. Under `-funique-internal-linkage-names` the Itanium mangler (the Linux,
    MinGW and portable triples) also mangles every internal C function that has a prototype, so a
    `static` function or an internal managed call with a reference in its type gets the error there
    too, when its code is generated (on the two MSVC triples the option mangles no C function).
    ClangIR, which the build includes, reports `ClangIR code gen Not Yet Implemented: processing of
    type: CLIReference` under `-fclangir`, and the compile stops there
    with exit status 1, never with an assertion or a crash (null conversions to a reference
    included). Under the experimental cc1 option `-fexperimental-abi-lowering`
    (`-Xclang -fexperimental-abi-lowering` through the driver), LLVM's ABI library lowers the
    signatures of the two x86_64 Linux and the four aarch64 MSIL triples (six of the ten), and it
    refuses a function with a reference in its signature: `fatal error: error in backend: Type not
    supported in ABI lowering`, exit status 1. That is a usage error, so the driver writes no crash
    reproducer and no `frontend command failed` line, but on Windows hosts LLVM's bug-report banner
    and a stack dump still follow it, as they follow every fatal usage error there (section 12's row
    "5.21.13's 'unsupported' for `clang/lib/CodeGen/QualTypeMapper.cpp` as built", 2026-11-21; the
    R-a triage agent's decision, not a user decision); `ref-abi.c`'s `EXPABI` lines pin the text.
- **What C does with references (plan 5.21.4 RS1-RS9).** Everything else is an error, because the
  type is neither scalar nor sized.
  - References live in automatic variables (`register` included) at every level, in the
    parameters and results of `static`, prototyped, non-variadic functions whose address is never
    taken, and in managed calls.
  - **NULL at start.** A reference declared without an initializer is NULL, at every level, each
    time its declaration is reached (in a loop body, after a backward `goto`): default
    initialization has a zero-initialization step, as ARC's pointers do, so clang stores NULL at
    the declaration. Without it an unset reference would be `undef` after SROA, and `phi(a,
    undef)` folds to `a` at `-O1` (the 'pick' shape: a function that sets its result on one path
    only would return its argument on the other). A reference declared with an initializer is
    NULL until its initializer has run, because the declaration stores NULL before the
    initializer, as ARC does for a variable that its own initializer may read. So after a jump
    out of the initializer to a label in the variable's scope (a `goto` or computed `goto` in a
    GNU statement expression, also in a `?:` arm), and in the self-initialization
    `String ^s = s;`, which `-Wuninitialized` does not report, the variable reads NULL at every
    level; where nothing can read it before the initializer's store, SROA and P15 delete the
    NULL store (section 12's row '5.21.4 RS2 and 5.21.5 RG3 amended', 2026-11-21; the R-a
    triage agent's decision, not a user decision). `-ftrivial-auto-var-init=zero` and `=pattern`
    never fill a reference, and the const-without-initializer warnings skip references.
  - **Conversions.** A null pointer constant (`NULL`, `0`, `(void *)0`, `'\0'`, C23 `nullptr`)
    converts to a NULL reference, and any reference converts to the `System.Object` reference, by
    themselves, in initializers, assignments, arguments and returns; every other pair is clang's
    incompatible-types error (`initializing 'int' with an expression of incompatible type 'String
    ^' (aka 'System.String ^')`). That classes convert by themselves only to Object is the user's
    pick "(a) Only to Object".
  - **`==` and `!=`** compare identity (IL `ceq`) between references of one class, a class and
    Object, or a reference and a null pointer constant. Other pairs, and `<`, `>`, `<=` and `>=`,
    are clang's `invalid operands to binary expression`.
  - **Truth tests** (the conditions of `if`, `while`, `for` and `do`, `!r`, `&&`, `||` and a `?:`
    condition) test for NULL: Sema rewrites each into `r != NULL`, as AMDGPU's predicate is
    (Claude's decision); in GNU `r ?: s` only the condition is rewritten. `_Bool b = r;` stays an
    error.
  - **`?:` operands**: two references of one class, a reference and a null pointer constant, or a
    class and Object, which gives Object; two different classes are `incompatible operand types`.
  - **Casts.** A C cast from one reference to another costs nothing when the classes are equal or
    the target is Object; to another class it calls a *cast stub*, `ldarg.0; castclass T; ret`,
    which checks the class when the program runs and throws `System.InvalidCastException` for an
    object of another class (a NULL reference passes as NULL), also when the cast's value is unused:
    the call has no memory attributes, so no optimizer deletes it. A null pointer constant casts to
    a reference, and a reference to `void`. Any other cast to a reference is T-R22, and a cast from
    a reference to a scalar clang's `err_typecheck_expect_scalar_operand`. Checked casts are the
    user's pick "Keep checked casts"; narrowing managed-call declarations were not added in their
    place (they could come later).
  - `typedef`, `typeof`, `typeof_unqual`, `_Generic`, `__builtin_types_compatible_p`,
    `__auto_type`, C23 `auto`, the comma operator, statement expressions and `const` after the
    caret work as for any type.
  - **Falling off the end** of a function that returns a reference gets clang's `-Wreturn-type`
    warning and stops the program where it happens, at every level (Claude's decision): the
    function takes the missing-return path that C++ functions take, `llvm.trap` and `unreachable`
    where control can reach the closing brace, which the backend makes `ldnull; throw`, an
    unhandled `System.NullReferenceException`. A caller that ignores the value stops too, the
    price of an outcome that is the same at every level; without it the result would be NULL at
    `-O0` and possibly another reference at `-O1` and above. A `return;` without a value in such
    a function stops the program the same way, at the return, at every level. clang reports it
    as `-Wreturn-mismatch`, an error by default, which `-Wno-error=return-mismatch` makes a
    warning and `-Wno-return-mismatch` or `-Wno-return-type` turns off (section 12's row
    '5.21.5 RG12 amended', 2026-11-21; the R-a triage agent's decision, not a user decision).
- **What C cannot do (plan 5.21.4 RS10-RS30).** The texts are in the table below; "yet" marks what a
  planned step may lift, and the texts about C memory are permanent (Claude's decision; Design.md
  section 4: C memory never holds a .NET reference).
  - Pointers and values: `String *` (T-R6), the class struct by value as a variable, `extern`
    included, a parameter or a result (T-R7), `String ^*` (T-R8) and `&r` or
    `__builtin_addressof(r)` (T-R9), all for good.
  - Storage, by clang's sizeless rules and texts (`field has sizeless type 'String ^' (aka
    'System.String ^')`, `non-local variable with sizeless type ...`, ...): structure and union
    fields, bit-fields, arrays, VLAs, globals, `static` locals, `thread_local`, block-scope
    `extern`, `sizeof`, `_Alignof`, `_Atomic`, `aligned`, `_Alignas`, compound literals, braced
    initializers and `__builtin_bit_cast`.
  - Functions: external linkage with a reference parameter or result (T-R10, except managed
    calls, whose stubs are internal; R-b lifts it); the address of a function whose type has a
    reference, by any decay outside a direct call, `&f`, `(&f)(r)`, `(*f)(r)` or
    `__builtin_function_start` (T-R11; the host triples keep it, Design.md 4.5; R-b may lift it
    on the portable triples); function pointer, block pointer and block types with a reference,
    the adjusted type of a parameter included, so `void h(String ^cb(String ^))` is refused (T-R12);
    a function without a prototype, a K&R definition included, also after a prototype (T-R13), a
    reference passed to `...` (clang's hard error `cannot pass object of non-POD type ...` through
    `err_cannot_pass_to_vararg`), to a function
    without a prototype or read by `va_arg` (T-R14), and a variadic function with a reference
    (T-R15); `constructor`, `destructor`, `alias`, `ifunc`, `weak`, `weakref`, `dllexport` and
    `annotate` on such a function (T-R16), while `used` is accepted and an alias of it, which takes
    no address in the AST, is refused by the backend (T-RB2) wherever the alias is kept (an
    unused `static` alias compiles in whole-program text and where the optimizer drops it:
    section 12's row '5.21.7 RB11 rule 4 as built for aliases in whole-program text',
    2026-11-22); a function that calls `setjmp` (or another
    `returns_twice` function) and has a reference (T-R17 with a note at the first reference; EH-2
    decides when it lifts), which the backend refuses instead (T-RB3, below) where clang does not
    know the call as one, as under `-ffreestanding` or `-fno-builtin`. The weak alias that
    `#pragma weak <alias> = <f>` would declare is refused too when `<f>` is a function whose type
    has a reference: T-R16 for `weak` on `<alias>`, reported at `<alias>` in the pragma, and the
    pragma declares no alias (section 12's row
    '5.21.4 RS21 as built for `#pragma weak <alias> = <f>`', 2026-11-22, the R-a triage agent's
    decision, not a user decision).
  - Qualifiers and attributes: `volatile`, `__unaligned` and address spaces on a reference
    (T-R18; `restrict`, `_Atomic` and nullability get clang's own texts), `const` on the class
    (T-R19), and `cleanup`, `uninitialized` and `__block` on a reference variable and `annotate`
    on a reference variable or parameter, since clang's annotation takes the address of what it
    annotates (T-R20, for good; `annotate` from section 12's row '5.21.4 RS25 amended',
    2026-11-21, the R-a triage agent's decision, not a user decision), also on a variable whose
    type `__auto_type` or C23 `auto` deduces as a reference (section 12's row "5.21.4 RS25 and
    5.21.13's `clang/lib/Sema/SemaDecl.cpp` row amended", 2026-11-21, the R-a triage agent's
    decision); T-R20's `<v>` is the variable's or parameter's name, or for a parameter without a
    name its type as clang prints it, `'String ^' (aka 'System.String ^')` (section 12's row
    "5.21.12 T-R20's `<v>` as built", 2026-11-21, the R-a triage agent's decision).
  - Captures of a reference in a block, a captured statement or an OpenMP region (T-R21, for
    good); a jump past a reference's declaration (`goto`, `switch`, a computed `goto`, `asm
    goto`): clang's jump error with the note T-R23, since the jump would skip the NULL store
    (Claude's decision, shown with the user's silent-states question; jumps out of the scope and
    backward stay allowed, because the declaration stores NULL again, and so does a jump out of a
    reference's initializer to a label in its scope, which skips no NULL store); a reference as
    an inline assembly operand (T-R24; references as inline-IL operands are a later design
    point); and the caret in C++ (T-R5, "yet": R-a2), Objective-C, OpenCL and CUDA (T-R5, for
    good).
  - Refused by clang as it is (and pinned by the tests): arithmetic, bitwise and relational
    operators, unary `-`, `+` and `~`, `++`, `--`, `*r`, `r[i]`, `r->x` and `switch (r)`.

  The texts (plan 5.21.12, each pinned whole by R-a's tests; clang's in the "Semantic Issue"
  category with no diagnostic group, right after MC-1's block in `DiagnosticSemaKinds.td`, T-R24
  beside `err_msil_asm_unsupported` in `DiagnosticCommonKinds.td`, in its "Inline Assembly Issue"
  category; the backend's through `DiagnosticInfoUnsupported`, printed by llc and `msil-ld` as
  `<location>: in function <f> <type>: <text>`, and as `global variable @<g>: <text>` for a
  global, and by clang as `<file>:<line>:<col>: error: <text>`, or `error: <text>` alone where it
  finds no source location):

  | Id | Where | Text |
  |---|---|---|
  | T-R1 | clang | `'cli_type' type '<text>' is not valid: <reason>` |
  | T-R2 | clang | `'cli_type' must appear on the first declaration of '<S>'`; `'cli_type' on this declaration of '<S>' differs from its first declaration`; note `first declared here` |
  | T-R3 | clang | `'cli_type' struct '<S>' names the .NET class '<T>', which has no layout in C memory; a class struct has no body` |
  | T-R4 | clang | `'^' needs a struct with the 'cli_type' attribute of a .NET class; '<T>' is not one` |
  | T-R5 | clang | `.NET references in C++ are not supported for MSIL yet`; `.NET references in <Objective-C\|OpenCL\|CUDA> are not supported for MSIL` |
  | T-R6 | clang | `'<T> *' points into C memory, which cannot hold the .NET class '<T>'; a reference to it is written '<T> ^'` |
  | T-R7 | clang | `the .NET class '<T>' has no value in C; a reference to it is written '<T> ^'` |
  | T-R8 | clang | `a pointer to the .NET reference type '<T>' is not supported for MSIL: C memory never holds a .NET reference` |
  | T-R9 | clang | `taking the address of the .NET reference '<v>' is not supported for MSIL: C memory never holds a .NET reference` |
  | T-R10 | clang | `'<f>' has external linkage; a .NET reference as <parameter <i>\|its result> is not supported for MSIL yet (declare '<f>' 'static')` |
  | T-R11 | clang | `taking the address of '<f>', whose type has a .NET reference, is not supported for MSIL yet` |
  | T-R12 | clang | `a <function pointer\|block pointer\|block> type with a .NET reference is not supported for MSIL yet` |
  | T-R13 | clang | `a function without a prototype that takes or returns a .NET reference is not supported for MSIL` |
  | T-R14 | clang | `passing the .NET reference type '<T>' to a function without a prototype is not supported for MSIL`; `'va_arg' of the .NET reference type '<T>' is not supported for MSIL` |
  | T-R15 | clang | `a variadic function that takes or returns a .NET reference is not supported for MSIL yet` |
  | T-R16 | clang | `'<attr>' on '<f>', whose type has a .NET reference, is not supported for MSIL yet` |
  | T-R17 | clang | `a .NET reference in a function that calls '<g>' is not supported for MSIL yet`; note `a .NET reference is used here` |
  | T-R18 | clang | `'<qualifier>' on the .NET reference type '<T>' is not supported for MSIL` |
  | T-R19 | clang | `'<qualifier>' on the .NET class '<T>' is not supported for MSIL; a reference's own qualifiers follow '^', as in '<T> ^const'` |
  | T-R20 | clang | `'<attr>' on the .NET reference '<v>' is not supported for MSIL` |
  | T-R21 | clang | `capturing the .NET reference '<v>' in <a block\|a captured statement\|an OpenMP region> is not supported for MSIL` |
  | T-R22 | clang | `converting '<S>' to the .NET reference type '<T>' is not supported for MSIL; only a .NET reference or a null pointer constant converts to it` |
  | T-R23 | clang (a note of clang's jump error) | `jump bypasses the initialization of the .NET reference '<v>'` |
  | T-R24 | clang (CodeGen) | `a .NET reference as an inline assembly operand is not supported for MSIL yet` |
  | T-RB1 | backend (P1) | `a .NET reference cannot be held in C memory: <what>` (`the aggregate type '<T>'`, `<a\|an> '<attribute>' parameter` (with the article LLVM uses before each name: `a 'byval'`, `an 'sret'`, `an 'inalloca'`, `a 'preallocated'`, `a 'byref'`, `an 'elementtype'`), `a stack slot of more than one element`, `a stack slot outside the entry block`) |
  | T-RB2 | backend (P1) | `a function with a .NET reference in its signature <reason> is not supported for MSIL yet` (`that is not 'static'`; `that ThinLTO or --lto-partitions made external (link with full LTO and --lto-partitions=1)`; `whose address is taken`; `called through a pointer or with another function type`; `that is variadic`) |
  | T-RB3 | backend (P1) | `a .NET reference in a function that calls setjmp is not supported for MSIL yet` |
  | T-RB4 | backend (P15) | `a .NET reference that cannot become an IL local is not supported for MSIL: <reason>` (`the slot's address escapes`, `the slot is copied as memory`, `a load through a pointer`, `a store through a pointer`) |
  | T-RB5 | backend (P5) and `msil-ld`'s LTO table pass | `call of '<g>' passes '<A>' where it takes '<P>': a .NET reference cannot be converted` |
  | T-RB6 | backend (instruction selection) | `a .NET reference is loaded from or stored to memory` |
  | T-RB7 | backend (P1, and the call lowering) | `'<name>' is reserved for the MSIL toolchain` |
  | T-RB8 | backend (P15) | `a .NET reference live across an exception handler is not supported for MSIL yet` |
  | T-RB9 | backend (P1) | `a .NET reference in <a global variable\|an inline asm operand> is not supported for MSIL yet` |
  | T-RB10 | backend (P1) | `<a volatile\|an atomic> access of a .NET reference is not supported for MSIL` |
  | T-RB11 | backend (P1) | `a .NET reference as an operand or result of '<instruction or intrinsic>' is not supported for MSIL` |
  | T-RB12 | backend (P1) | `a .NET reference as a variadic argument or as the type of 'va_arg' is not supported for MSIL` |
  | T-RL1 | `msil-ld` | `<file>: defines '<name>', which is reserved for the MSIL toolchain (a reference helper)` |

  The backend's texts are backstops behind clang's rules (C that clang accepts never reaches
  them, but for the alias of T-R16's paragraph, T-RB2's LTO reason, T-RB3, T-RB2 `that is not
  'static'` for a `static` function with a reference that is called but never defined (clang only
  warns, `-Wundefined-internal`), T-RB2 for a call of such a function through
  `__builtin_call_with_static_chain`, whose nest argument MSIL refuses in any call, and T-RB7 for
  a function defined or called under an asm label that starts with `__msil_ref.`, such as
  `int f(void) __asm__("__msil_ref.f");`), for IR from other front ends, hand-written IR and what
  LTO makes; P1 deletes the body of a diagnosed function, erases the calls of a diagnosed
  declaration and the diagnosed global, as it does for its other
  errors, and each text is reported once per function, at its first place. C reaches T-RB3 in three
  ways. Under `-ffreestanding` or `-fno-builtin` clang gives a declared `setjmp`, `_setjmp`,
  `sigsetjmp`, `__sigsetjmp` or `_setjmpex` (and `vfork`, `getcontext` and `savectx`) no
  `returns_twice` attribute, so T-R17 does not fire, but its code generation still marks the call
  `returns_twice`. And P1 also fences, by name, the direct callers of a declaration that P8 lowers
  as a setjmp site with or without that attribute (`setjmp`, `_setjmp`, `__sigsetjmp`,
  `sigsetjmp`, `_setjmpex` and `_setjmp3`), so a hand-declared `_setjmp3`, which clang marks only
  on its x86 builtin path, or another of those names declared without `returns_twice` gets T-RB3
  too (section 12's row '5.21.7 RB11 rule 8 amended', 2026-11-21; the R-a triage agent's
  decision, not a user decision). LLVM's inliners add the third, a rare one, beside a
  `returns_twice` call that the target's fence does not see. The target's
  `MSILTTIImpl::areInlineCompatible` keeps them from putting a function that holds a reference, in
  its signature or its body, into one that calls `setjmp`, and a function that calls `setjmp` into
  one that holds a reference, at every level and under LTO, `always_inline` and `flatten` included,
  because LLVM asks the target before it honours either (`getAttributeBasedInliningDecision`); such
  a call stays a call. For that fence a function calls `setjmp` when it calls `setjmp`, `_setjmp`,
  `_setjmpex`, `_setjmp3`, `sigsetjmp`, `__sigsetjmp`, `vfork`, `getcontext` or `savectx` in a call
  that P1 counts: one with `returns_twice`, or a call of a declaration of one of the six names
  above (section 12's rows '5.21.7 RB11 rule 8 amended (inlining)', 2026-11-22, the fix on the
  user's pick "(a) Fix in R-a first", its form Claude's, and '5.21.7 RB11 rule 8's
  inlining fence as built', 2026-11-22, the R-a triage agent's decision, not a user
  decision). That is a limit of the fence: an `always_inline` or `flatten` that
  would cross it is not honoured, and clang gives no warning for that; only
  `-Rpass-missed=inline` shows it, with LLVM's reason `conflicting target features`.
  The fence does not see the other calls that P1 counts, which call none of those nine names: a
  call of a function that has `returns_twice` (P8 refuses the call of such a declaration anyway,
  and a function defined in C cannot return twice) and a call that clang marks `returns_twice` on
  the call site alone (after a redeclaration that adds the attribute to a function already called,
  and through an alias declared `returns_twice`). A function that makes such a call stays out of
  every caller by LLVM's own rule, unless it has `returns_twice` itself (`isInlineViable`,
  `CallAnalyzer`), so the third way exists only in a caller that makes such a call: an inliner can
  put a function that holds a reference into it, from `-O1` on and at `-O0` through `always_inline`
  or `flatten`, and P1 then refuses the caller with T-RB3. `__attribute__((noinline))` on the
  function that holds the reference avoids it. The right answer is a fence that sees every call
  that P1 counts; EH-2, which decides when T-R17 lifts, lifts the fence or gives it that answer.
- **In IR and in the backend (plan 5.21.5-5.21.7).** clang lowers every reference, whatever its
  class, to the target extension type `target("msil.ref")`, with no parameters: no IR type names a
  class (the classes live in clang's types and in the stubs). LLVM's core knows the type (two
  hooks: `Type.cpp`, with a `ptr` layout, HasZeroInit and CanBeLocal, not CanBeGlobal, and
  `ValueTypes.cpp`, which maps it to `MVT::externref`, beside WebAssembly's `externref`), and IR
  already refuses `bitcast`, `ptrtoint`, `inttoptr` and `icmp` on it. NULL is `zeroinitializer`;
  at `-O0` a reference local is an `alloca` that P15 removes. `==` calls the helper `declare i1
  @"__msil_ref.eq"(target("msil.ref"), target("msil.ref"))` (`memory(none) nounwind willreturn
  speculatable`; `!=` negates it, and the result is an `int`), because LLVM refuses `icmp` on
  target types; a checked cast calls its cast declaration, `__msil_mc.<castclass>.__uniq.<n>`
  (below). Every MSIL ABI passes a reference Direct, with no ABI hook, on the ten MSIL triples. In
  the backend the type is the value kind `object`, register class `OBJ` (MIR `obj`, `externref`
  in `params:` and `results:`): arguments, locals (`.locals` print `object`), `ldnull`, `ceq`,
  `beq`, `bne.un`, `brtrue`, `brfalse` and the `brtrue` triangle of a `select`. Instruction
  selection turns each call of `__msil_ref.eq` into one of those, with no call, so no object, no
  SYMTAB, no MemberRef and no text names the helper; any other function whose name starts with
  `__msil_ref.` is T-RB7. An undefined reference value (`undef`, `poison`, an `IMPLICIT_DEF`)
  becomes `ldnull` at every level, also at a use that LLVM's ProcessImplicitDefs pass (from `-O1`
  on, erasing the `IMPLICIT_DEF` itself) or a later pass marks `undef`: `explicitLocals` gives
  each use of register class `OBJ` that is marked `undef` an `ldnull` instead of a read of a
  local. That is more than a safety net, because valid C reaches such values:
  DeadArgumentElimination passes `poison` for a reference parameter that a `used` `static`
  function never reads (section 12's row '5.21.7 RB7 and 5.21.6 RI5 as built', 2026-11-21; the
  R-a triage agent's decision, not a user decision).
  - **Slot P15, `MSILPromoteReferences`** (`msil-promote-references`, `-debug-pass=Structure`
    name `MSIL Promote References`; `pipeline.ll` pins its line), which
    `MSILPassConfig::addISelPrepare` adds after AtomicExpand and before
    `TargetPassConfig::addISelPrepare()`, so after CodeGenPrepare and an exception model's
    preparation, which may demote PHI nodes into new slots, runs at every level, under LTO and
    for `optnone` functions. It promotes, with `PromoteMemToReg`, each static single-element
    slot of exactly the reference type whose loads and stores all have that type; any slot left
    that contains the type, and any load or store of it through another pointer, is T-RB4, after
    which the function's body is a lone `unreachable` and the compilation fails. A slot used in
    an exception pad, or in a block that an exception pad reaches, is never promoted: T-RB8 (no
    pad survives to P15 today; EH-1 decides). Functions without reference slots are untouched.
  - **P1's twelve rules** (slot P1, `MSILPrepareIR.cpp` calling `MSILReferences.cpp`): an
    aggregate holding the type (T-RB1); a global holding it (T-RB9); a non-local function with it
    in its signature (T-RB2 `that is not 'static'`, or the ThinLTO reason when it is hidden),
    except managed-call stubs and the helper; its address taken, which counts aliases,
    `llvm.global.annotations`, constructor tables and calls with another function type but not the
    `llvm.used` and `llvm.compiler.used` lists (T-RB2); a call that is not a direct call of the
    exact type (T-RB2); a variadic function (T-RB2), a variadic argument or `va_arg` (T-RB12);
    `byval`, `sret`, `inalloca`, `preallocated`, `byref` or `elementtype` of it (T-RB1); a
    caller of a `returns_twice` function, or a direct caller of a declaration that P8 lowers as a
    setjmp site (above), with it (T-RB3); a slot of more than one element or outside the entry
    block (T-RB1), a `volatile` or atomic access (T-RB10); an inline asm operand, checked before
    the empty-asm lowering would drop it (T-RB9); a function definition named `__msil_ref.<...>`,
    or a used function declaration of such a name other than the exact helper (T-RB7; P1 checks
    no global variable's name: `msil-ld`'s T-RL1 refuses a non-local one, below); and every other
    instruction or intrinsic with an operand or result of it (T-RB11). What passes: `ret`, `phi`,
    `select`, `freeze`, the slots, loads, stores, lifetime markers and debug records that P15
    removes, direct calls of the right
    functions and `llvm.fake.use` (which clang emits for every local under
    `-fextend-variable-liveness=all`, the driver's default at `-Og`).
  - **P5** (`MSILFixFunctionBitcasts`): a call whose function type differs from its callee's and
    involves the type is T-RB5, never a wrapper or a silent trap, in both modes and in `msil-ld`'s
    pre-LTO table pass; it names the IL name and the first value whose type changes (`'void'` for
    a missing one).
  - The register colouring merges locals of one class only, so a merged local may keep a dead
    object alive until it is overwritten or the method returns: GC timing, never a value (Claude's
    reading: not a silent state).
- **Output forms (plan 5.21.8).** Signatures and `.locals` hold `object` (`ELEMENT_TYPE_OBJECT`), in
  text, in CIL objects and in `msil-ld`'s images, with no new token kind outside the stubs, and the
  text assembles with both ilasms. `object` never reaches a `calli` signature, a P/Invoke, an
  `ldftn` target, an address field, an export or a constructor: P1's rules refuse the functions
  that could put it there.
- **Managed calls with references (plan 5.21.9, which amends MC-1's contract 5.20).** Two
  conversion codes are appended: `ref` (a reference parameter or result) and `this-ref` (a
  reference `this`, only first, never a result).
  - **Exact matching** (the user's pick "I think A is correct."): a reference takes `ref` for a
    CIL `string`, `object`, `class T` or `T[]` parameter, result, `.ctor` type or field when its key
    equals the CIL type's folded key, and `this-ref` for the `this` of a class, interface,
    `System.String` or `System.Object` TYPE with the same key (an array TYPE has only `.ctor`). So
    a `class System.IO.Stream` parameter takes only `Stream ^` (pass a `FileStream ^` through a C
    cast), `object` takes `Object ^`, and `string` takes `String ^`, beside MC-1's C strings for
    now (the workarounds below). Every other pair is T-M3, which now says `the 'this' reference`
    for a reference `this` (`the 'this' handle` stays for handles), and T-M4's breakdown says
    `a 'this' reference` (`'len' has 2 parameters; 'msil_method' needs 1 (a 'this' reference and
    no CIL parameters)`). A managed call keeps its external linkage, since its stub is internal
    (T-R10, T-R13 and T-R15 exempt it; MC-1's T-M12 covers variadic and unprototyped ones), but
    takes no `dllexport`, `constructor` or `destructor` (T-R16) and no address (T-R11).
  - **Stubs.** A `ref` argument is `ldarg` plus `castclass` to the member's parameter type, none
    for `object` (no null test, GCHandle or box, so NULL reaches the member as null); `this-ref`
    is `ldarg.0` and `castclass` to TYPE, none for `System.Object`, then `callvirt`, so an override
    runs (`ToString` of a string returns the same string), or `ldfld` for a field; a `ref` result
    is returned as it is; with `msil_catch` the result local is `object` and the handler's zero
    value `ldnull`. In whole-program text the `castclass` of a `this-ref` stub or a cast stub to a
    class other than `System.String` and `System.Object` names it through the kind-checking
    TypeSpec `class [s]T` (5.20.6 MW2 as amended), which a run checks, while objects and images
    name a TypeRef, which `msil-ld` checks.
  - **Cast stubs.** A C cast to another class calls a declaration that clang makes, named
    `__msil_mc.<castclass>.__uniq.<n>`, `<n>` hashed from its managed-call operands (TYPE the
    class's display name, MEMBER `.castclass`, SIGNATURE `object(object)`, codes `ref;ref`) and its
    function type, so each class has its own stub, the equal casts of several files merge under
    LTO, and `msil-ld` sees an ordinary managed-call stub. Its body is `ldarg.0; castclass <TYPE>;
    ret` (the SZARRAY token for an array class); it makes no member access, so MC-1's rule "at
    most one member access" reads "a cast stub makes none". The shape is shared by the backend and
    `msil-ld` (`cli::isManagedCastShape`); `.castclass` stays refused as a MEMBER written in
    source, and T-M22 also refuses asm labels that start with `<castclass>`.
  - **Tickets** stay MC-1's `gch` rows, all in the built-in table: `GCHandle::Alloc` declared as
    `intptr_t f(Object ^)` is `ref;gch` and makes a ticket, and `GCHandle::get_Target` declared as
    `Object ^f(intptr_t)` is `this-gch;ref` and gives the object back. MC-1's handle rows are
    unchanged, and a pointer to a `cli_type` struct is never a handle (T-R6 refuses it first).
  - `msil-ld` checks the references of a declaration against `--reference` as reference types
    (T-M16, below). With the exact matching, a stub's `castclass` can fail only when two
    assemblies define one type name, and then it throws. `GetByteCount`, `GetBytes` and
    `Marshal::Copy` need `--reference`: R-a adds no `BCLMembers.def` row.
- **`msil-ld` (plan 5.21.10).** `isValidManagedCall` takes `ref`, `this-ref` and the cast shape,
  as the backend's `parseManagedCall` does (a cast with `msil-managed-decl` is invalid, and so is
  `this-ref` on a member's own parameter). With references it checks a `this-ref` class TYPE, a
  cast stub's class TYPE (named `<castclass>` in the text) and `ref` class parameters as reference
  types, T-M16 (`managed call '<f>': '<T>' is a value type, but the declaration uses it as a
  reference type`); array types are not checked. The object stub walk needed no change: it
  collects a cast stub's `castclass` token, and a stub with no member access passes. The helper is
  never bound: `msil-ld` skips every declaration named `__msil_ref.<...>` when it annotates
  imports before LTO, and under `--lto-emit-asm` it neither binds nor reports a function
  reference named `__msil_ref.<...>` or `__msil_mc.<...>`, whatever its visibility. That also fixed
  an MC-1 defect: a managed-call declaration with hidden visibility (`#pragma GCC visibility
  push(hidden)`) stopped `--lto-emit-asm` with `undefined hidden symbol: __msil_mc.<s>`. A
  non-local definition of a `__msil_ref.` name, function or data, in a CIL object or a bitcode
  input (an archive member included, named `lib(member)`) is T-RL1. `object` in signatures names no
  type, so remapping and signature comparison pass it through. ThinLTO's promotion and
  `--lto-partitions` above 1 make R-a's `static` functions external, which P1 refuses with T-RB2's
  LTO reason (`link with full LTO and --lto-partitions=1`; Claude's decision, R-b lifts it).
- **Verification and the runtimes (plan 5.21.11).** D21 gains no part: object locals, arguments,
  results, `ldnull`, `ceq`, the object branches, select triangles and the stubs' `castclass`
  verify with the existing allow-list (ILVerify and PEVerify report only InitLocals, which the
  allow-list has, D13). `msil/test/harness/verify-object-locals.test` decides the shapes that the
  plan's measurement left open (object locals beside the `localloc` frame, a filter clause with an
  `object` result local, `ceq` and select on objects, `castclass` on entry) with both passes of
  `msil-verify.py`, jitall and runs on .NET 10, TieredCompilation=0 and the .NET Framework 4.8,
  and `frames-mixed`, `catch-ref` and `gc-stress` verify on every runtime of their legs. Design.md
  4.2 and D13 stand (`.locals` are never `init`), because R-a's code never reads an object local
  before it writes one: every declaration stores NULL, the jumps that would skip it are refused,
  the stubs and instruction selection write their locals first, and an undefined reference, which
  valid C reaches through DeadArgumentElimination (above), is `ldnull` at every level, never a
  read of a local. That matters: the plan's measurement of 2026-11-19 (`zinit.il`) read only
  `object` locals that a method never writes, which were null on every runtime, but a local that
  a method reads before it writes it can be non-null in optimized code on .NET 10 and .NET 11.
  Under `DOTNET_TieredCompilation=0`, on both, a method with a `localloc` frame that reads two
  `object` locals before it writes them, called 20,000 times right after a method that leaves
  objects in its own locals, read the second one as non-null in 19,999 calls (R-a's harness
  experiment), and the same method without its `localloc` frame read a non-null object in all
  20,000 calls (review round 1); no such read was non-null on the .NET Framework 4.8, on .NET 8
  or under tiered compilation (section 5). D13 stands without plan 5.21.11's `localsinit`
  fallback (section 12's row '5.21.7 RB7 and 5.21.6 RI5 as built', 2026-11-21; the R-a triage
  agent's decision, not a user decision).
- **Silent states with the user's OK** (the user's pick on the review page, 2026-11-04, item
  prov-10, "silent states only with my OK"; section 12's row 'Silent states with the user's OK',
  2026-11-21, OK'd with "OK all six", 2026-11-19, and "(a) OK as undefined", 2026-11-20). C memory
  keeps an object only as a *ticket*, a raw GCHandle number in an `intptr_t` that `GCHandle::Alloc`
  and `ToIntPtr` make (MC-1's `gch` rows; the user: "That's just a raw GCHandle integer."), and,
  until R-a2, as one of MC-1's handles. These stay silent, as in C's own model for whatever is
  released by hand:
  1. A ticket that is never released leaks silently (MH6), also when a `longjmp` or a .NET
     exception skips its release; a later checked-handle mode could list leaks at exit.
  2. Using a ticket after its release (`GCHandle::Free`) is undefined (MH4): usually a loud
     exception (a null target, then a `System.NullReferenceException` from the member access, or
     the stub's `castclass` failing), but a recycled slot that now holds an object of the same
     class goes unnoticed. Beside it, and also with the user's OK: a nonzero number passed where a
     ticket is expected that was never a live ticket (never made by `GCHandle.Alloc` and
     `ToIntPtr`) is undefined, as a wild pointer is in C: the process may crash, or the stub may
     get a null object (MH4) or another live object (of another class, its `castclass` throws; of
     that class, nothing shows). 0 stays null (MH1). The compiler does not check it; MC-1 already
     took `intptr_t` tickets this way.
  3. `==` on two tickets compares numbers, not objects: two tickets can name one object. (`==` on
     references compares identity.)
  4. Tickets and pointers mix: C converts between an integer and a pointer with a diagnostic that
     is an error only by default (`-Wno-int-conversion` turns it off).
  5. A pinned view of a string (its characters read in place through .NET's pinning members) can
     be used after it is unpinned, or written through, which changes an immutable and possibly
     shared string.
  6. The four silent wrong-code states that EH-0 and its fix steps FX-1 to FX-3 end (FX-1 to FX-3: a
     race, a `memset` length and `%L` in formats built at run time) last R-a's length longer,
     because section 12's program order puts R-a before them. The user's tripwire bounds this
     (section 12's row 'Program order amended (real .NET references)'): R-a was launched on
     2026-11-21 and committed on 2026-11-22, inside the four weeks (by 2026-12-19) after which
     the orchestrator would have stopped and asked the user whether EH-0 and FX-1 to FX-3 go first.
     FX-2's commit ended one of them, the `memset` length: FX-2 runs first among the fix steps
     (Claude's scheduling), right after R-a (the user's answer "B" to Claude's question D6;
     section 12's placement row for FX-2), and a `memset` whose length is known only at run time
     now fills every byte ("The fix steps and the temporary warning after R-a (FX-1 to FX-4)"
     below). FX-1's commit (2026-11-24) ended a second, the race on the spilled `'<msil>Data'`
     fields of a library: FX-1 runs second among the fix steps (Claude's scheduling), and a
     library whose `'<msil>Data'` fields spill now runs its first phase inside its module
     initializer, so a second thread that first uses it waits instead of reading a spilled field
     too early (the same section below); the other two stayed silent: EH-0's until EH-0, and
     `%L` in formats built at run time on the Linux triples. FX-3 is parked while a native-width
     `long double` is tried (the user's answer "(a) Park FX-3, go on" to Claude's question on
     FX-3, 2026-11-25), and with that answer the user OK'd that both stay as they are until
     FX-5, a check in clang that comes first, is in, and that what the check cannot see stays
     silent after it, until a native-width `long double` or FX-3 is in; on 2027-01-16, for each
     Linux triple where neither is in, and for EH-0's state if EH-0 is not in, the orchestrator
     stops and asks the user (plan section 12's rows 'Silent states with the user's OK (FX-3
     parked)' and, of 2026-12-14, 'Silent states with the user's OK: the end moved to 2027-01-16').
     FX-5's commit made `%L` in
     formats built at run time loud where clang checks the call: on the Linux triples clang
     warns at each `long double` argument of a `printf`-family call whose format is not a
     string literal and rejects each `long double *` argument of such a `scanf`-family call
     ("The fix steps and the temporary warning after R-a (FX-1 to FX-4)" below); what the
     check cannot see is item 7. FX-5's commit also ended two further cases that FX-5's text
     named, silent until then with the approval of that text (2026-11-26; plan section 12's row
     'Silent states with the user's OK (FX-5)', items (8) and (9)): the calls that glibc's
     `_FORTIFY_SOURCE` overloads for clang (glibc 2.40 and later) hid from clang's format
     checks, a literal `%L` included, which clang now checks with the C library's own
     declarations (the overload of `asprintf`, which item (8) names too, hid none: clang gives it
     a format attribute by its name), and a literal `%L` in a system header, where clang hid
     M26's reports and now shows them. It also ended a third case, which FX-5's review (round 1)
     found and no text had named (the words of item (4) of that row, a function with neither a
     format attribute nor clang's built-in one, took it in): with glibc before 2.40 at
     `_FORTIFY_SOURCE` levels 2 and 3, the calls of `printf` and `fprintf` in C, which glibc's
     macros turn into calls of `__printf_chk` and `__fprintf_chk`, declared without a format
     attribute; clang now checks them with the format attributes of the C library's `printf` and
     `fprintf`, by a rule that is Claude's choice from that round, not shown to the user with
     FX-5's text.
  7. What FX-5's check cannot see, on each Linux triple, where a `%L` reads or stores a 16-byte
     native `long double`, from FX-5's commit until a native-width `long double` or FX-3 is in
     on that triple, at the latest until 2027-01-16, when the orchestrator stops and asks the
     user for each triple where neither is in (plan section 12's rows 'Silent states with the
     user's OK (FX-5)', 'Silent states with the user's OK (FX-3 parked)' and, of 2026-12-14,
     'Silent states with the user's OK: the end moved to 2027-01-16'): (1) a `long
     double` handed on in a `va_list` (the call that has the argument, such as a logging
     function that calls `vfprintf`, is not one that clang checks as a format call, and the `v`
     function's call has no argument to see); (2) wide-character formats (`wprintf`,
     `fwprintf`, `swprintf`, `wscanf` and their kin), literal or not, which clang's format
     checker does not read; (3) a call through a function pointer or another expression whose
     declaration has no format attribute (a pointer from `dlsym`, a table of functions, a
     cast); (4) any other call that clang does not check as a format call, literal or not: a
     function with neither a format attribute nor clang's built-in one, among them, under
     `-fno-builtin` or `-ffreestanding` with glibc's headers, the C library's `printf`,
     `fprintf`, `sprintf`, `vprintf`, `vfprintf`, `vsprintf`, `scanf`, `fscanf` and `sscanf`,
     which glibc declares without a format attribute, and a declaration without a prototype or
     with another type than the C library's (`int printf();`); (5) a `long double *` converted
     to another pointer type before a `scanf`-family call whose format is not a literal
     (`(void *)&x`), and in such a call, or in a `printf`-family call whose format is not a
     literal, another argument that holds a `long double` or points to memory meant for one,
     which an `L` conversion makes the C library read or store as its 16-byte `long double`: a
     structure or union with a `long double` at its start, by pointer or, in a `printf`-family
     call, by value (`struct S { long double v; int k; }` read through `&st` corrupts `st.k`),
     a `_Complex long double` or a pointer to one, a `char` buffer or a block of
     `sizeof(long double)` bytes; FX-5's text missed them; the user OK'd them with the answer
     "(a) OK until real fix" (2026-12-21; plan section 12's row 'Silent states with the user's
     OK (FX-5 leftover: a `long double` in an argument of another type)'); (6) on aarch64
     Linux, `strfmon` and `strfmon_l` with `%Ln` or `%Li`, whose formats clang does not check
     (on x86_64 Linux their floating-point arguments are
     compile errors already). And on x86_64 windows-gnu, from FX-5's commit until FX-6, the
     small step right after EH-0, at the latest until 2027-01-16, when the orchestrator stops
     and asks the user (plan section 12's row 'MinGW's `%L` case until FX-6', 2026-12-14): (7)
     the format function of a native
     library that reads `%L` as a 16-byte `long double` (one built by MinGW's own compilers,
     whose `long double` is the x87 type), whose literal `%L` clang reported before FX-5, as it
     reported every format-checked call there, and no longer reports; neither a native-width
     `long double` (which keeps 8 bytes on x86_64 windows-gnu in Claude's design) nor FX-3
     ends it. Items (1)-(3) are the user's OK in the answer "(a) Park FX-3, go on"
     (2026-11-25), whose text OK'd 'what the check can't see (arguments passed on as a
     `va_list`, wide formats, calls through pointers) until the real size or FX-3 is in'; the
     scope listed here, its examples, items (4)-(7), which FX-5's text named first, and the
     end per triple are Claude's, shown to the user with FX-5's text and OK'd by the user's
     approval of it ("(a) Apply as shown", 2026-11-26); (7)'s end at FX-6 and the date
     2027-01-16 are Claude's terms, which the user picked with "(a) Today's order"
     (2026-12-14). With the answer "(a) Park FX-3, go on" the user accepted that the check
     may report a few correct calls (its false positives, in "The fix
     steps and the temporary warning after R-a (FX-1 to FX-4)" below).
  8. Ten cases where MSIL's 8-byte `long double` is not the native one (section 3's `long double`
     row: x86_64 and aarch64 Linux and x86_64 MinGW), and `qecvt`, silent with the user's OK (the
     user's answer "(a) After EH-0" to Claude's question on the ten silent `long double` cases,
     2026-11-25; plan section 12's row 'Silent states with the user's OK (the ten `long double`
     cases)'). A program that (1) shares a `long double` with a native library besides the C library
     gets wrong numbers, overwritten memory or a crash; (2) uses `LDBL_EPSILON` on musl can loop
     forever, since there `1 + LDBL_EPSILON == 1`; (3) calls glibc's `iscanonical` gets no, or yes
     by chance; (4) shares a structure with a file built by an ordinary clang with `-flto` reads 42
     as 0, with only a general warning; (5) has its own `sqrt` and calls `sqrtl` gets `sqrtl(9)`
     3.25; (6) aligns memory by `max_align_t` gets 8, not 16 (native code that relied on 16
     crashed); (7) keeps 64-bit integers in a `long double` gets 9007199254740993 back as
     9007199254740992; (8) needs its range or digits gets `1e400` infinite and 1/3 to 16 digits, not
     19; (9) reads its bytes gets exponent -16383, not 3; (10) calls `sqrtl` through a pointer from
     `dlsym` gets `sqrtl(16)` 16. And `qecvt` returns `ecvt`'s static buffer, so it overwrites the
     string of an earlier `ecvt` call ("The helper archive (M25)" above). FX-6, a small step right
     after EH-0, fixes (2), (3) and (6), reports (1) and (4) where the compiler sees them and gives
     `qecvt` its own buffer; until FX-6, (1) to (4), (6) and `qecvt` stay silent. (5) stays silent
     until FX-3 or a native-width `long double` is in; (7) to (10), and what FX-6 cannot see
     (addresses passed as `void *`, `va_list`s, structures that native code fills, and for (4) files
     that only use a structure's size), until the result of the prototype of a native-width
     `long double`, when the orchestrator brings back to the user what is left; since FX-4, (10)
     also gets FX-4's warning at the program's own call of `dlsym`. Each lasts at the latest
     until 2027-01-16, when the orchestrator stops and asks the user about whatever is still
     open (plan section 12's row 'Silent states with the user's OK: the end moved to 2027-01-16',
     2026-12-14).
  9. `qfcvt`'s shared buffer, silent with the user's OK (the user's answer "A" to Claude's question
     on `qfcvt`, 2026-12-22, which Claude reads as option (a); plan section 12's row 'Silent states
     with the user's OK (`qfcvt`'s buffer)'). Where the helper archive has it (the Linux triples and
     x86_64 MinGW), `qfcvt` returns `fcvt`'s static buffer, so a `qfcvt` call overwrites the string
     of an earlier `fcvt` call, and an `fcvt` call that of an earlier `qfcvt` call ("The helper
     archive (M25)" above), as `qecvt` does with `ecvt` (item 8). With glibc, whose `qfcvt` keeps
     its own buffer, this differs from native code; musl's and MinGW's C libraries lack `qfcvt`, but
     ours links there for programs that declare it. This OK does not cover the faults of musl's own
     `fcvt` that ours passes on, buffer overruns among them (Claude's reading of musl's code), which
     item 13 OKs until FX-9 drops `qfcvt` there. FX-6 gives `qfcvt` its own buffer, as it gives
     `qecvt`; until FX-6 it stays silent, at the latest until 2027-01-16, when the orchestrator
     stops and asks the user (plan section 12's row 'Silent states with the user's OK: the end moved
     to 2027-01-16', 2026-12-14).
  10. The digits of `qecvt`, `qfcvt`, `qgcvt`, `qecvt_r` and `qfcvt_r`, silent with the user's OK
      (the user's answer "(a) Fix in FX-6" to Claude's question on the `q*cvt` digits, 2026-12-22;
      plan section 12's row 'Silent states with the user's OK (the `q*cvt` digits)'). On glibc
      (x86_64 and aarch64 Linux) they give at most 17 digits where native gives up to 21 (36 on
      aarch64, by Claude's reading of glibc's code), `qecvt` and `qecvt_r` can give other digits
      than native's within those 17, and `qfcvt` and `qfcvt_r` round an exact tie left of the point
      to even where native rounds it up and can round a value near such a tie the wrong way; on musl
      and MinGW, whose C libraries lack them, `qecvt`, `qfcvt` and `qgcvt` give those libraries'
      `double` digits ("The helper archive (M25)" above, which also names what this OK does not
      cover). FX-6 gives the five exact digits up to native glibc's limit, with the buffers of items
      8 and 9; its text, which goes to the user before its plan commit, names each difference that
      it leaves, from native glibc and on musl and MinGW, for the user's OK. Until FX-6 they stay
      silent, at the latest until 2027-01-16, when the orchestrator stops and asks the user (plan
      section 12's row 'Silent states with the user's OK: the end moved to 2027-01-16', 2026-12-14).
  11. What FX-4's warning cannot see, silent with the user's OK until M28 (the user's answer "C"
      to Claude's question on calls through native function pointers, chat, 2026-11-23 00:27 CST;
      plan section 12's row 'Silent states with the user's OK (calls through native function
      pointers)'). A call through a native function pointer that C gets in any other way than its
      own call of `GetProcAddress`, `dlsym` or `dlvsym` is the managed `calli` of section 3's row
      "Native functions called from C through pointers", which skips the transition into native
      code, with no warning: (1) a pointer from another native function (a library's own lookup
      function, such as `wglGetProcAddress`, `eglGetProcAddress` or `vkGetInstanceProcAddr`), from
      a structure or a variable that native code fills, from a library built by this toolchain
      (whose own link warns when its code calls one of the three), or from a .NET member through a
      managed call (`NativeLibrary.GetExport`, `NativeLibrary.TryGetExport` or
      `Marshal.GetFunctionPointerForDelegate`); (2) `clang -S` and llc text that declares one of
      the three with `import_module` and is built with ilasm, which no linker sees. The question
      said 'Picking (b) or (c) also OKs, until M28, what the check misses (Claude's reading):
      pointers from native libraries or .NET's `NativeLibrary.GetExport`, and `clang -S` programs
      built with ilasm.'; the scope listed here is Claude's reading of that sentence, shown to the
      user with that row. Until FX-4's commit the usual case, a pointer from the program's own
      call of one of the three, was silent too, with the user's OK (the answer "a" to Claude's
      question whether FX-4 still earns its step, 2026-12-21, which Claude reads as the pick of
      '(a) Keep FX-4'; plan section 12's row 'FX-4 kept, with the user's OK for the silence until
      its commit'); since FX-4 it gets the warning ("Calls through native function pointers: the
      temporary warning (FX-4)" below).
  12. Two `<Module>` P/Invokes with one name and signature, silent with the user's OK until FX-6's
      commit, at the latest 2027-01-16 (the user's answer "A" to Claude's question on the duplicate
      P/Invokes, chat, 2026-12-24 05:50 CST, which Claude reads as the pick of '(a) Fix in FX-6';
      plan section 12's row 'FX-6 gains the fix of the duplicate helper P/Invokes'). On the Windows
      triples, when a link's references do not define `NativeLibrary`, the data-import helper (plan
      5.10.12) P/Invokes `LoadLibraryW` and `GetProcAddress` of `kernel32.dll`. A program that
      imports native data and also calls `LoadLibraryW` or `GetProcAddress` itself, bound through an
      import library that spells the module another way (`KERNEL32.dll` in the Windows SDK's and
      mingw-w64's import libraries, or an `api-ms-win-*` module), gets a second MethodDef of the
      same name and signature for its own binding, through CIL objects and LTO with an image,
      because `SymbolBinder::getPInvokeStub` keys its stubs on the module and the entry as well;
      `--lto-emit-asm` text has one. ECMA-335 II.22.26 forbids this (PEVerify /md: VLDTR_E_MD_DUP);
      .NET 10 and .NET Framework 4.8 run such an image. `msil-ld` prints nothing for `LoadLibraryW`,
      and for `GetProcAddress` only FX-4's warning, which is about something else. The ELF triples'
      helper binds `dlopen` and `dlsym` as the link's libraries define them, so they have no such
      duplicate. Pre-existing since M26, whose stub key added the module and the entry (M20 wrote
      the helper's `kernel32.dll`); found by FX-4's second review and its leftover audit.
  13. The faults and differences of musl's and MinGW's own `ecvt`, `fcvt` and `gcvt` that our
      `qecvt`, `qfcvt` and `qgcvt` pass on there, silent with the user's OK (the user's answer
      "(a) Drop them first" to Claude's question on musl's faults and MinGW's differences in
      `q*cvt`, 2026-12-23; plan section 12's row 'Silent states with the user's OK (musl's faults
      and MinGW's differences in `q*cvt`, until FX-9)'). musl's and MinGW's C libraries have none
      of the five, but the helper archive links ours there for programs that declare them, and
      ours call those libraries' `double` functions ("The helper archive (M25)" above). On x86_64
      and aarch64 musl (Claude's reading of musl's code, not run): `qecvt(x, 16)`, and `qfcvt`
      calls that give 16 digits, write one byte past `ecvt`'s 16-byte static buffer; `qfcvt` with
      a huge value and a negative or very large count, such as `qfcvt(1e100, -1)`, writes up to
      212 bytes past `fcvt`'s stack buffer; with infinity or NaN both write on until a stray 'e';
      a negative count gives 15 digits instead of rounding left of the point (`qfcvt(25, -1)`
      gives 25.0000000000000, native glibc's 30); `qecvt` with a count of 0 or below gives 15
      digits, glibc's none; where rounding adds a digit on the left, one too many stays
      (`qfcvt(9.7, 0)` gives 9.7, not 10). On x86_64 MinGW (Claude's runs): exact ties round each
      C runtime's own way (msvcrt.dll rounds the exact ties at the 17th digit down, but
      `qecvt(25, 1)` up, to 3; the UCRT rounds each up); `qgcvt` writes `23.` and `e-018`, not
      `23` and `e-18`, and changes bytes past its string's end, within room for the digits asked.
      On both, `qecvt` and `qfcvt` overwrite each other's results (on MinGW by Microsoft's
      documentation, not run). Inputs not tried (on MinGW infinity, NaN and huge counts) are not
      part of this OK. FX-9, a step between FX-4 and EH-0, drops the five from those archives, so
      that a call fails to link there, as in a native build; until FX-9's commit they stay
      silent, at the latest until 2027-01-16, when the orchestrator stops and asks the user (plan
      section 12's row 'Silent states with the user's OK: the end moved to 2027-01-16',
      2026-12-14).
  14. A program that defines its own `malloc`, `free`, `calloc` or `realloc`, or another of the
      allocator functions that plan section 12's row 'A program's own allocator (FX-9)' lists,
      on a Linux or Windows triple, silent with the user's OK (the user's answer "(a) In that
      step" to Claude's question on the user's `malloc` pick of 2026-11-04, 2026-12-23; plan
      section 12's row 'Silent states with the user's OK (a program's own allocator, until
      FX-9)'): only its own code binds to its definitions, and native code, the C library's
      included, keeps its own heap ("Native libraries and P/Invokes (M15)" above, its 'Resolution
      order'). Memory that one heap gave and the other frees or grows corrupts a heap without a
      diagnostic. Examples: a `strdup` result freed by the program's `free`, or a buffer from the
      program's `malloc` that `getline` grows. `msil-ld` does not warn yet. The portable
      triples' C library has no heap yet. FX-9, the step of item 13, adds Design.md 5.2's rule
      and `msil-ld`'s warning; until FX-9's commit this stays silent, at the latest until
      2027-01-16, when the orchestrator stops and asks the user (plan section 12's row 'Silent
      states with the user's OK: the end moved to 2027-01-16', 2026-12-14). Also silent, with
      the user's OK given by the approval of FX-9's text (2026-12-23; plan section 12's
      row 'Silent states with the user's OK (what FX-9's warning cannot see)', its (d) and
      (f)), and also at the latest until 2027-01-16: a program's own definition of an
      allocator function outside the list of the row 'A program's own allocator (FX-9)',
      such as the UCRT's `_malloc_base` or a native allocator library's own names, to which
      native code is never bound either; and a native allocator library ahead of the C library in
      link order (a `libjemalloc.so` before `libc.so.6`), which gets the program's calls while
      other native code keeps the C library's heap, because .NET loads native libraries one by
      one, not as a native program's dependencies (Claude's reading, not checked). FX-9's warning
      does not see these either.

  MC-1's C-string conversions S1-S3 are silent with the user's OK until R-a2 (the workarounds
  below). A loud rule came with the six: the jumps past a reference's declaration are refused
  (T-R23).
- **Recorded temporary workarounds** (5.15.1 rule 1 as amended: each has its section 12 row, the
  right answer and the step that replaces it):
  - **MC-1's C strings S1-S3** (plan 5.21.9 RM3): a CIL `string` parameter takes a `String ^`, and
    also, until R-a2 retires them directly before P-2, MC-1's C strings (`const char *` as UTF-8,
    `const char16_t *` as UTF-16, `const char32_t *` as UTF-32, `const wchar_t *` by its width;
    the user decided that they go, "Confirm", 2026-11-19, and when, "(a) Before P-2", 2026-11-20).
    The right answer: C decodes and encodes explicitly with .NET's members (in, `new
    UTF8Encoding(false, true)` and `Encoding::GetString(uint8*, int32)`, both in the built-in
    table; out, `GetByteCount`, `GetBytes` and `Marshal::Copy`, which need `--reference`) and
    passes `String ^`; a C string stays C memory. Silent meanwhile, with the user's OK given by
    that pick: S1-S3 read up to the first 0 (S1 and S3 count up to it, S2's
    `String::.ctor(char*)` stops at it), so an unterminated C string is read past its end and a
    zero inside the text cuts it short; text in another encoding that is valid UTF-8 turns into
    different text; and S2 never throws. Invalid UTF-8 or UTF-32 throws
    `System.Text.DecoderFallbackException`, as before.
  - **MC-1's star-spelled handles** (plan 5.21.9 RM10): `void *` and pointers to incomplete
    structs (MC-1's opaque typedefs) stay handles until R-a2, directly before P-2, makes them
    `intptr_t` or `uintptr_t` (the user's pick "(b) Retire before P-2", 2026-11-20). The right
    answer: `*` is a real pointer into C memory, so an object is a reference `T ^` while a function
    uses it and a ticket in an `intptr_t` while C memory keeps it. Boxed parameters and results (a
    value type other than an enum or `GCHandle`, where an integer type means the `enum` row) keep
    the star until value-type form B (`DateTime ^r`) or the step that the answer to references VT-9
    names, so new code writes them with the star too; a value type's `.ctor` result already takes
    `intptr_t` and moves with the rest (the boxed exception is Claude's reading: plan 5.21.9 RM10
    and section 12's row '`*` is a real pointer into C memory').
  - **FX-4's warning for calls through native function pointers** (plan section 12's row 'Calls
    through native function pointers until M28'): since FX-4 `msil-ld` warns when a program's own
    live code calls or takes the address of `GetProcAddress`, `dlsym` or `dlvsym`, a recorded
    temporary diagnostic, not a fix: a call through the pointer that one of them returns stays the
    managed `calli` that skips the transition into native code, and a warned program links and
    runs as before ("Calls through native function pointers: the temporary warning (FX-4)"
    below). The right answer: M28's dispatch (plan 5.15.3, 'The dispatch'), which calls a pointer
    that the assembly's table of its own functions does not hold with `calli unmanaged cdecl`,
    with the transition. M28 removes the warning (plan section 12's M28 row for FX-4).
- **The portable triple.** `msil64-unknown-dotnet` takes the same rules, the attribute and the
  header (plan section 12's row 'Contract rows', 2026-11-21: a reference is Direct there, and the
  refusals stay loud as on the host triples). Until P-2 its links pass no references, so a portable
  program calls only the built-in table's members. `msil/test/Portable/08-references` runs three
  programs there in the post-commit `Portable` legs.
- **Not in R-a (plan 5.21.16).** References in external, exported or cross-file functions, with
  `object` or exact classes in IL signatures and checks between objects (R-b); function pointers
  with references (never on the host triples; later on the portable ones through a managed
  `calli`); callbacks from .NET into C (after P-3's delegates); perhaps globals as .NET static
  fields; references across exception handlers and `setjmp` (EH-1, EH-2); value types (`DateTime
  d`, and `DateTime ^r`, a boxed value held as a reference, value-type form B; references VT-1 to
  VT-9); generics; `ldstr` (a CIL object has no user strings); and C++, which R-a2 adds before P-2
  with locals and internal functions' parameters and results, templates by value, overloads and
  mangling, refusing `String&`, lambda captures and class members for now.
- **Tests.** clang (from the specification): `clang/test/Sema/msil-cli-type.c` (the spellings,
  `__has_attribute`, keys, T-R1 to T-R3), `msil-ref-type.c` (the caret, blocks with and without
  `-fblocks`, T-R4, T-R6 to T-R8, T-R18, T-R19, aka text, `-ast-dump` and `-ast-print`),
  `msil-ref-ops.c` (every allowed form, each null form in `=` and `==`, `nullptr` under
  `-std=c23`, GNU `r ?: s`, the refusals), `msil-ref-storage.c` (T-R9, the storage refusals,
  T-R20 and T-R21), `msil-ref-functions.c` (T-R10 to
  T-R17, both adjusted-parameter forms, `annotate`, `weakref` (also with `alias`, in both orders),
  `#pragma weak <alias> = <f>` (before and after `<f>`'s declarations, also for a managed call),
  `used`, `err_cannot_pass_to_vararg` whole, and a
  `-c` line where `alias("f")` gets T-RB2), `msil-ref-jumps.c` (T-R23), `msil-ref-managed-calls.c`
  (`ref`, `this-ref`, T-M3 and T-M4 with references, a `msil_catch` reference result, tickets,
  T-M22's `<castclass>`), `clang/test/SemaCXX/msil-ref-cxx.cpp` (T-R5),
  `clang/test/Driver/msil-cli-header.c` and `msil-ref-driver.c` (`<cli/cli.h>` per triple, no
  default `-fblocks`), all on the eight host triples and `msil64-unknown-dotnet` and part of
  `check-msil`; and in `clang/test/CodeGen/MSIL` `ref-abi.c` (the IR signature on all ten MSIL
  triples), `ref-ir.c` (NULL stores, also before a written initializer, the 'pick' phi, the
  helper, casts called when unused, `llvm.fake.use`, RG12's trap, also at a valueless `return;`,
  at `-O0` to `-O3`, `-Os`, `-Oz` and `-Og`), `ref-managed-calls.c`,
  `ref-auto-var-init.c`, `ref-debug-info.c`, `ref-asm.c`, `ref-mangling.c`, `ref-pch.c`,
  `ref-ast-merge.c`, `ref-clangir.c` and `ref-setjmp-inline.c` (the inliners' setjmp fence in both
  directions, also for `always_inline` callees, `flatten` callers and a `_setjmp3` declared without
  a prototype, with controls that are still inlined, at `-O0` to `-O3`, `-Os` and `-Oz` on the
  x86_64 Windows and Linux triples and `msil64-unknown-dotnet`, at `-O0` and `-O2` on the other six
  host triples, and under full and thin LTO). llc (on the Windows, Linux and `msil64-unknown-dotnet`
  triples, llc also aarch64): `reference-ir.ll` (the IR type and LLVM's own refusals),
  `reference-values.ll` (whole bodies at `-O0` to `-O3`, objects through `llvm-cil-dump`, the
  ilasm oracle), `reference-mir.mir`, `reference-compare.ll` (the helper in no text, MemberRef,
  SYMTAB or P/Invoke), `reference-promote.ll` (P15, T-RB4, T-RB8), `reference-errors.ll` (every
  P1, P5 and instruction-selection text in both modes), `reference-setjmp-inline.ll` (the inliners'
  setjmp fence on IR `flatten`, the AlwaysInliner's worklist, which clang never reaches, since it
  marks each call in a `flatten` function `always_inline`, with a control and a run without the
  fence, and the call-site `returns_twice` form, which the fence does not see and P1 then refuses
  with T-RB3, while LLVM's own rule keeps its other direction apart), `managed-call-ref.ll` and
  `managed-call-cast.ll`, and P15's line in `pipeline.ll`. Unit tests: six new
  `CLIManagedSignatureTest` cases (31; `parseCLITypeName`'s forms, keys and refusals, the code
  names and positions, `isManagedCastShape`, `.castclass` refused in source), `Object` in
  `MSILTypeUtilitiesTest` and the fifth register class in `MSILStackEffectTest`. `msil-ld`:
  `lld/test/MSIL/references.test` (binding with and without `--reference` on three triples, T-M16,
  the helper never bound, also beside native libraries that export `__msil_ref.eq` and from hidden
  declarations, T-RL1, ThinLTO and `--lto-partitions=2` with T-RB2, T-RB5 through the LTO table
  pass, cast stubs under LTO and `-shared`). Execution: `msil/test/M3/14-references` (18 tests),
  `msil/test/Portable/08-references` (3) and `msil/test/harness/verify-object-locals.test`
  (msil/test/README.md lists them). Under `msil_equiv=1` eight of the `14-references` tests skip
  O4 (`msil/utils/equiv-allowed.txt`: `casts`, `catch-ref`, `constructors`, `fields`, `gc-stress`,
  `instance-members`, `string-builder` and `string-table`), because the cast, `this-ref` and
  constructor stubs of their `--lto-emit-asm` text check the classes of references when they run,
  and those of their LTO image, which `msil-ld` checks at link time, do not.

Tests in the tree after R-a: `llvm/test/CodeGen/MSIL` 184 (175 llc tests, 8 MIR tests and
`irsymtab-linker-options.ll`; new: `reference-ir.ll`, `reference-values.ll`, `reference-mir.mir`,
`reference-compare.ll`, `reference-promote.ll`, `reference-errors.ll`, `reference-setjmp-inline.ll`,
`managed-call-ref.ll` and `managed-call-cast.ll`), `clang/test/CodeGen/MSIL` 48 (the eleven
`ref-*.c` new), `clang/test/Sema`, `clang/test/SemaCXX` and `clang/test/Driver` gain the seven
`msil-*.c` Sema tests, `msil-ref-cxx.cpp` and the two driver tests, `lld/test/MSIL` 146 (new:
`references.test`), `msil/test/M3` 87 (18 in `14-references`), `msil/test/Portable` 47 (three in
`08-references`), `msil/test/Programs` 248 (unchanged), `msil/test/harness` 160 (new:
`verify-object-locals.test`), and `CLITests` with 494 tests in 23 suites (new: six of
`CLIManagedSignatureTest`).

### The fix steps and the temporary warning after R-a (FX-1 to FX-4)

Six short steps follow R-a outside Phase 3's numbering (plan section 12's rows 'Fix-step ids',
2026-11-23, FX-5's, 2026-11-25, and 'Run order after FX-4 amended (FX-9 before EH-0)', 2026-12-23):
the three fix steps FX-1 to FX-3, each of which ends one of the silent wrong-code states of item 6
of R-a's 'Silent states with the user's OK' above (FX-1 the race on spilled `'<msil>Data'` fields of
a library, "Libraries and assembly-to-assembly linking (M22)" above and Design.md 5.4; FX-2 the
`memset` length, D15; FX-3 `%L` in formats built at run time), FX-4, a temporary warning about calls
through native function pointers until M28 (the user's answer "C" to Claude's question NFP,
2026-11-23), and FX-5, a check in clang of `long double` arguments of formats built at run time, and
FX-9, which drops the `q*cvt` forwarders on musl and MinGW and adds a warning for a program's own
allocator (the user's answers "(a) Drop them first" and "(a) In that step", 2026-12-23). An id names
a step, not its place in the run order, which each step's placement row gives: the fix steps and
EH-0 come right after R-a and before the cleanup round's milestones (the user's answer "B" to
Claude's question D6, 2026-11-22), and FX-2 runs first among them and FX-1 second (Claude's
scheduling: plan section 12's placement rows for FX-2 and FX-1). FX-5 runs next, while FX-3 is
parked and a native-width `long double` is tried, and then come the exception-model plan, FX-4 and
EH-0, one at a time (the user's answer "(a) Park FX-3, go on" to Claude's question on FX-3,
2026-11-25; plan section 12's row 'Run order after FX-1, and FX-3 parked'; FX-4 before FX-3 is
Claude's run order). FX-9 comes between FX-4 and EH-0, and EH-0 starts once FX-9 has committed and
its post-commit run has ended (plan section 12's row 'Run order after FX-4 amended (FX-9 before
EH-0)', on the user's answer "(a) Drop them first", which amends the order of "(a) Today's order",
2026-12-14). FX-2, FX-1, FX-5 and FX-4 follow the Phase 3 protocol outside Phase 3's numbering and
exit gate, as MC-1 and R-a do: their tests run in every post-commit run and in M35's gate legs
(FX-4's until M28 removes it with the warning), and add no exit criterion, matrix row or exit-corpus
program. Each step adds its subsection here when it commits, in the order of the commits.

#### FX-2: `memset` with a run-time length, a guarded loop in 2 GiB blocks

FX-2 (plan section 6, FX-2) makes a `memset` whose length is known only at run time fill every
byte, at any length. Until FX-2, D15's `initblk` took such a length through `conv.i4`, so a fill
of n bytes wrote n mod 2^32 bytes and reported nothing: clearing 5 GiB cleared 1 GiB. FX-2
carries out the user's pick on the review page (2026-11-04, item risk-memset): "Fix it now as
a fix step: a guarded loop in 2 GiB blocks when the length has high bits". The design inside
that pick is Claude's (plan section 12's row 'D15 amended (FX-2)'): the guard on bits 32 and
up (Claude's reading of "when the length has high bits"), the rest filled last as a constant
length already was, and no guard where the length cannot reach 2^32. FX-2 adds no silent state
and no diagnostic that a program can meet; its one new text is the error of a hidden testing
option.

```c
#include <stddef.h>
void clear(void *p, size_t n) { __builtin_memset(p, 0, n); }     /* the guard, the loop, the rest */
void clear32(void *p, unsigned n) { __builtin_memset(p, 0, n); } /* below 2^32: one initblk */
```

At `-O2` `clear` becomes this IL (the comments are added here), while `clear32` stays
`ldarg.0; ldc.i4.0; ldarg.1; unaligned. 1; initblk; ret`:

```text
  ldarg.1                 // the length
  ldc.i8 4294967295
  conv.i
  cgt.un
  brfalse.s @BB0_3        // at most 2^32 - 1: the last initblk alone
@BB0_2:
  ldarg.0
  ldc.i4.0
  ldc.i4 -2147483648      // a block of 2^31 bytes (initblk reads its size as unsigned)
  unaligned. 1
  initblk
  ldarg.0
  ldc.i8 2147483648
  conv.i
  add
  starg.s 0               // the address moves on by 2^31
  ldarg.1
  ldc.i8 2147483648
  conv.i
  sub
  dup
  starg.s 1               // and the rest shrinks by 2^31
  ldc.i8 4294967295
  conv.i
  cgt.un
  brtrue.s @BB0_2         // while the rest does not fit 32 bits
@BB0_3:
  ldarg.0
  ldc.i4.0
  ldarg.1
  conv.i4                 // the rest, at most 2^32 - 1
  unaligned. 1
  initblk
  ret
```

- **The rule (D15 as amended).** A memset is `initblk`, and a length known only at run time is
  never cut. When such a length may have bits at or above bit 32, a guard tests them: when none
  is set, one `initblk` takes the low 32 bits as before; otherwise a loop fills blocks of 2^31
  bytes (2 GiB) while the rest does not fit 32 bits, and one `initblk` then fills the rest, as a
  constant length that does not fit 32 bits is split. An `i32` length in IR, or one that the
  compiler proves below 2^32 (an `unsigned int` widened to `size_t`, a value masked with
  0xFFFFFFFF), keeps the single `initblk` with no guard, and a constant length keeps its split
  (blocks of 2^31 bytes, the rest last, with no guard and no loop). D15's 'Never libcalls'
  stands: no output calls a C library's `memset` for an `llvm.memset`.
- **Where it applies.** Every triple that compiles (all have 64-bit pointers;
  `msil32-unknown-dotnet` is refused until P-4), every output (`clang -S` and llc text, CIL
  objects, LTO images and `--lto-emit-asm` text), every optimization level, and every fill that
  reaches instruction selection as `llvm.memset`: a C `memset` that clang treats as the
  builtin, `__builtin_memset`, `__builtin_bzero`, and a zeroing loop that the optimizer turns
  into one (LoopIdiomRecognize, at `-O1`, `-O2`, `-O3` and `-Os`; at `-O0`, and at `-Oz`, where
  LoopRotation copies no loop header, a loop that tests at the top, as `memset-loop`'s does,
  stays a loop of byte stores). FX-2 changes nothing else: `memcpy` and `memmove` never cut a
  length (`cpblk` only for constant lengths up to 2^32 - 1, otherwise
  `System.Buffer::MemoryCopy` with an `int64` length), and `c.dll`'s own `memset` (a byte loop)
  and a call of the C library's `memset` (under `-fno-builtin`, say) are not `initblk`s.
- **The prefixes and the blocks.** Instruction selection gives such a memset the pseudo
  `INITBLK_LONG` (memflags, destination, value, native int length and N), which
  `MSILSetMemFlags` gives its memflags as it gives `INITBLK` its own (D24). Its custom inserter,
  which runs later, in `FinalizeISel`, builds the guard, the loop and the last block as new
  basic blocks, as `emitSelect` builds a select's triangle (D34), and copies the flags and the
  memory operand onto each `INITBLK`, so a volatile memset keeps `volatile.` and an unaligned
  one `unaligned. N` on every block; every block starts at a multiple of 2^(N-1) bytes from the
  destination, so the flags stay exact. No IR pass is added (plan 5.13.6 is unchanged).
- **The hidden option `-msil-memset-guard-bits=<N>`** (default 32; llc, `clang -mllvm`, and
  `msil-ld`'s `-mllvm`, which a clang link passes as `-Wl,-mllvm,-msil-memset-guard-bits=<N>`)
  moves the guard to bits N and up and the block to 2^(N-1) bytes, so that tests run the loop
  at small lengths on every runtime: with 4 the guard compares with 15, the blocks are 8 bytes,
  and 32-bit lengths are guarded too. Its default carries out the user's pick: the 2 GiB blocks
  are the pick's words, and testing bits 32 and up is Claude's reading of it. A value that is
  not a number from 4 to 32 (read as `cl::parser<unsigned>` reads numbers, so `0x20` is 32 and
  `033`, with its leading 0, is octal 27) is never clamped: when the options are parsed, before
  any input is read, the tool prints
  `<tool>: for the --msil-memset-guard-bits option: '<N>' is not a number from 4 to 32` (`llc:`,
  `llc.exe:` on Windows, `clang (LLVM option parsing):`, `msil-ld (LLVM option parsing):`) and
  exits with status 1, with no output file and no `LLVM ERROR`. The text after the prefix is
  FX-2's one shared text, T-FX2-1.
- **The 2 GiB block is the user's.** No run test before FX-2 ran an `initblk` of 2^31 bytes or
  more; `memset-4g` (below) is the first. If a runtime writes a wrong byte, throws or crashes in
  it while the native oracle passes, the work stops and the user decides (plan FX-2, 'Stop and
  report, the 2 GiB block'): no other block size, guard, test exclusion, retry or interim
  workaround in the meantime. FX-2's gate runs it against the native oracle on .NET 10, with
  `DOTNET_TieredCompilation=0` and on the .NET Framework 4.8 at `-O0` to `-O3` on the Windows
  triple, on .NET 8, on WSL .NET 10, also with `DOTNET_TieredCompilation=0`, at `-O0` and `-O2`
  on the Linux triple, and through LTO on both host triples.
- **Other code keeps its IL.** FX-2's gate compares the IL of `msil/test/M1`, `msil/test/M2` and
  `llvm/test/CodeGen/MSIL` with a snapshot of HEAD's build (`il-snapshot.py --compare
  --skip-changed --expect-change initblk`, below), so only a file whose baseline IL already held
  an `initblk` may differ, and review checks that each such file differs only in the functions
  that hold a memset whose length is known only at run time: at those memsets, in the functions'
  `.maxstack` and locals, and in the code after a guarded memset, which moves into the last
  block, where at `-O0` the operands of a commutative instruction can come in the other order
  (plan section 12's row 'FX-2's step-22 review criterion clarified', 2026-11-23; Claude's
  reading). The gate accepted `memcpy-memset.c` and `memory-ops.ll` of `msil/test/M1/05-memory`
  at `-O0` on the two host triples and at `-O2` on the snapshot's four triples; at `-O0`, five
  `ceq` operand pairs in `@intrinsics` of `memory-ops.ll` come in the other order, with the same
  behaviour. `msil/test/M1/05-memory` runs at every level and on .NET 8.
  D21 gains no allowance: the guard, the loop and both `initblk`s pass verification with the
  existing allow-list.
- **`il-snapshot.py --expect-change REGEX`** (plan 5.17.5 as section 12's row 'FX-2 re-pin
  (`il-snapshot.py --expect-change` from M28)' moves it from M28 to FX-2): with `--compare`, a
  differing `.il` file whose baseline text matches REGEX (`re.search`) is accepted, listed as
  `il-snapshot: expected change: <file>` and counted on a summary line of its own; a differing
  `.err`, a missing and an extra file still fail (GettingStarted.md section 7, "The IL
  snapshot").
- **Tests.** llc (from the specification): `memintrinsics.ll`'s `set_var` pins the guard, the
  loop and the last block whole at `-O0` and `-O2`, and its header says how a run-time length
  is filled; the new `memset-guarded-loop.ll` runs on `x86_64-unknown-linux-gnu-msil`,
  `x86_64-pc-windows-msvc-msil`, `aarch64-unknown-linux-gnu-msil` and `msil64-unknown-dotnet` at
  `-O0` and `-O2`, at the default and with `-msil-memset-guard-bits=4` (one set of CHECK lines
  for both), with `-verify-machineinstrs` and ilasm round trips: 1-aligned, 2-aligned and
  volatile memsets (both `initblk`s carry `unaligned. N` and `volatile.`), a fill byte from an
  argument, a stack array as the destination, a stack object's address as the length, two
  memsets in one block and one in a loop, no guard for an `i32` length, a `zext` and an `and`
  with 0xFFFFFFFF (all three guarded with 4), constant lengths unchanged (1000 and 2^32 + 5),
  `=32` equal to the default, the MIR before `FinalizeISel` (`INITBLK_LONG` with its flags, N
  and the store memory operand) and after it, and T-FX2-1 pinned whole for 3, 33 and `four`,
  also with a missing input file; `memset-guarded-loop.mir` (`-run-pass=finalize-isel` on both
  x86_64 triples) pins the three blocks with their PHIs and successor lists, the `NoPHIs`
  property, both `INITBLK`s' flags and memory operands, a frame-index destination and length
  copied with `COPY_I64`, the instructions after the pseudo and a second pseudo expanded in the
  first one's last block. Unit tests: `MSILCILRecords.MSILLongInitBlkIsACustomInsertedPseudo`
  (no CIL value, the custom insertion hook, its operands and `INITBLK`'s implicit def) and
  `INITBLK_LONG` in `MultiOpcodeRecordsCarryNoValue`; the count of 187 MI-level records with a
  CIL value stays. Execution: `msil/test/M3/15-memory` (2 tests: `memset-loop`, every length
  from 0 to 200 and 255, 256, 257, 1000 and 4096 at offsets 0 to 15 of a buffer with guard
  bytes, through `memset`, `__builtin_bzero` and a zeroing loop, with lengths and fill bytes
  read through `volatile` objects and `-msil-memset-guard-bits=4` on every compile and on the
  link, so that the loop runs at small lengths, with its `-O2` image, dumped by `%msil_cil_dump`
  (feature `msil-cil-dump`), FileChecked for the option's 8-byte loop block (`ldc.i4.8`,
  `unaligned. 1` and `initblk` as one pattern) once for each way of fill, three in all (so that
  a zeroing loop left a loop of byte stores, or a fill that lost its guard, leaves two blocks
  and fails the check while the transcript stays the same), and, before, between and after the
  blocks, for neither the default guard's constant (`ldc.i8 4294967295`) nor its 2 GiB block
  (`ldc.i4 -2147483648`), a check that fails for a compile without `%{msil_copts}` on the object
  pipeline (clang generates the code) and for a link without `%{msil_libs}` under LTO (`msil-ld`
  generates it), and with T-FX2-1 pinned whole after `clang (LLVM option parsing):` for 3
  through `%{msil_copts}`, after `msil-ld (LLVM option parsing):` for 33 through `%{msil_libs}`
  (the clang driver then reports the failed link) and for 3 given straight to `msil-ld`, which
  refuses it before it opens a missing input; and `memset-4g`, a run-time length of 2^32 + 4,103
  bytes at a 1-aligned address of a `calloc` buffer, then the constant length 2^32 + 5 at the
  same address, every byte of the buffer checked after each fill, under a 6144 MiB memory cap
  and a 30-second timeout), whose expected files come from the DLL C runtime oracle, which E7h
  matches, and `memset-loop`'s portable copy
  `msil/test/Portable/00-freestanding/memset-loop.test` (`__builtin_memset` and
  `__builtin_bzero` only, self-checking, `[exit 0]`, its `-O2` image checked the same way for
  two blocks, one for each builtin, in the post-commit `Portable` legs);
  msil/test/README.md lists them. Harness: `il-snapshot.test` checks both outcomes of
  `--expect-change`, what it never accepts (a file whose new text alone matches; `.err`,
  missing and extra files; the inputs that `--skip-changed` leaves out), that it reads the
  baseline as written, not as `--normalize forms` maps it, a baseline that is not valid UTF-8,
  and its usage errors, in twelve new cases.

Tests in the tree after FX-2: `llvm/test/CodeGen/MSIL` 186 (176 llc tests, 9 MIR tests and
`irsymtab-linker-options.ll`; new: `memset-guarded-loop.ll` and `memset-guarded-loop.mir`),
`msil/test/M3` 89 (two in `15-memory`), `msil/test/Portable` 48 (fourteen in
`00-freestanding`), `msil/test/harness` 160 (unchanged; twelve new cases in `il-snapshot.test`),
`MSILTests` with 136 tests in 12 suites (new:
`MSILCILRecords.MSILLongInitBlkIsACustomInsertedPseudo`), and, unchanged,
`clang/test/CodeGen/MSIL` 48, `lld/test/MSIL` 146, `msil/test/Programs` 248 and `CLITests` with
494 tests in 23 suites.

#### The spilled-data race of `-shared` libraries (FX-1)

FX-1 (plan section 6, FX-1) ends the race of section 6's item 22 (Design.md 5.4) on the spilled
`'<msil>Data'` fields of a library. In a `-shared` library whose `'<msil>Data'` fields spill into
`'<msil>Spill<N>'` classes (more than 65,534 of them, or `--msil-type-member-limit`), the type
initializers of `'<msil>Data'`, whose `.cctor` runs phase 1 and stores every address field, and
of a spill class, whose `.cctor` reads a `'<msil>Data'` field first (M22), depend on each other,
so until FX-1 two threads that first used such a library at the same time could let one of them
read a spilled field before phase 1 had stored it: a zero address, with no diagnostic. FX-1
carries out the user's pick on the review page (2026-11-04, item prov-3), "fix item 22 as a
step after MC-1", in the place that the user's answer "B" to Claude's question D6 (2026-11-22)
gives the fix steps. The design is Claude's: the fix that plan section 12's row 'Known limit
after M22' proposed, which the plan had set for M28 until FX-1's rows moved it. FX-1 adds no
silent state and no diagnostic that a program can meet; its one new text is an internal error
of `msil-ld` (below).

```c
static volatile int v0 = 100, v1 = 101, v2 = 102, v3 = 103;
static volatile int v4 = 104, v5 = 105, v6 = 106, v7 = 107;
int total(void) { return v0 + v1 + v2 + v3 + v4 + v5 + v6 + v7; }
int final(void) { return v7; }
```

Compiled with `clang --target=x86_64-pc-windows-msvc-msil -O2 -ffreestanding -c` and linked
with `msil-ld -shared --msil-type-member-limit=4`, this library keeps `'<msil>data'` and the
address fields of `v0` to `v2` in `'<msil>Data'` and moves its other seven fields into
`'<msil>Spill1'` and `'<msil>Spill2'`, and `llvm-cil-dump` lists its `<Module>::.cctor` as the
touch alone; linked without the limit, nothing spills and it has no `<Module>::.cctor`:

```text
  .method '.cctor' void() flags=0x1891 impl=0x0000
    .maxstack 1
    L0: ldsfld native int '<msil>Data'::'<msil>data'
    L1: pop
    L2: ret
```

- **The rule (plan 5.9.10 and 5.9.15 as section 12's rows 'Contract rows (FX-1)' and 'FX-1.c's
  Provides line as built, with its check as review round 1's fix completes it' amend them).**
  Before it builds the trailer of a `-shared` library (not `--interface-only`), `msil-ld`
  decides whether the fields of `'<msil>Data'` spill, by the rule with which it places them:
  every field that is not the trailer's, together with the trailer's own fields there
  (`cli::countTrailerDataFields`: `'<msil>data'` when the library has a data image), against
  `'<msil>Data'`'s limit, the smaller of 65,534 and `--msil-type-member-limit`. When they spill
  and the library has a phase 1 (a data image, a function address or a data import), it sets
  `cli::TrailerInput::SpilledData`, and `cli::buildTrailer` makes `<Module>::.cctor` and starts
  it with the touch, `ldsfld '<msil>Data'::'<msil>data'` and `pop`: after the width and
  byte-order guard on `msil64-unknown-dotnet` (P-1a), and before phase 2's `ldtoken`s,
  cross-assembly relocations and constructors. The read runs `'<msil>Data'::.cctor`, phase 1,
  inside the module initializer, on one thread, with each spill class's `.cctor` nested in it,
  and every other thread that uses the library waits for the module initializer (ECMA-335
  II.10.5.3), so none reads a spilled field before phase 1 stored it. `'<msil>data'` is the
  trailer's own field and never spills. A library without a data image, whose phase 1 stores
  only function addresses or data imports, gets `'<msil>data'` for the touch alone, in
  `'<msil>Data'`; `msil-ld` decides before it sets `SpilledData`, and setting it adds at most
  that field, so a decision to spill stays right.
- **What stays as it was.** A library whose `'<msil>Data'` fields fit (also one whose methods
  spill, into spill classes that then hold only methods), every EXE, an `--interface-only`
  library, CIL objects and every whole-program text (`clang -S`, llc and `--lto-emit-asm`) keep
  their bytes: only `msil-ld`'s images spill, and the text producer leaves `SpilledData` false
  (plan 5.14.5 S1). The spill classes and their `.cctor`s stay as M22 built them. Fields that
  spill in a library without a phase 1 are those of undefined weak symbols (variables, and
  functions whose address is taken), which phase 1 never stores (they stay null), so nothing
  races and such a library gets no touch.
- **Programs and hosts.** From FX-1 on a C program never meets the race: its module initializer
  holds an `ldtoken` of every library it links, whose resolution runs that library's module
  initializer, and with it the touch and phase 1, before `main` (recon `p2/exports-multiasm.md`
  6.1). `spill-race.test` runs that path with each library it builds: a C program linked
  against the library, whose `<Module>::.cctor` holds the `ldtoken` of the library's export
  class, first reads a variable whose address field spilled, then one whose field stayed in
  `'<msil>Data'`, then the sum of all 64, and gets each right. Only a host that loads a library
  itself and first uses it from two threads at once, such as a C# program, has two first uses
  meet, and now its second thread waits.
- **The consistency check.** After it places the fields, `msil-ld` checks two things: that the
  fields of `'<msil>Data'` went to spill classes exactly when it decided that they would, and
  that it set `SpilledData` exactly when they spill and the trailer made `'<msil>Data'::.cctor`,
  phase 1, which `cli::buildTrailer` makes exactly when the library has a phase 1. Either
  mismatch stops the link (`reportFatalInternalError`, so a build without assertions stops too)
  with one text, `msil-ld: the spill decision for '<msil>Data' does not match its fields`. The
  decision and the placement use one rule, and `msil-ld`'s phase-1 condition mirrors
  `cli::buildTrailer`'s, so no input should reach it: it is an internal error (plan section 2),
  not a diagnostic. The second comparison ties the two phase-1 conditions together: a later
  change of what phase 1 holds that left `msil-ld`'s copy behind stops the link instead of
  silently dropping the touch.
- **What FX-1 relies on.** That the second thread waits is the runtime's rule for type
  initializers (ECMA-335 II.10.5.3), which FX-1 relies on and does not prove, and `spill-race`
  (below) can find a wrong value only by chance. With the library's `<Module>::.cctor` removed
  through an ildasm and ilasm round trip (the output without FX-1), its host failed in 9, 20 and
  14 of 30 runs on .NET 10, .NET 10 with `DOTNET_TieredCompilation=0` and .NET 8, and in none of
  30 on the .NET Framework 4.8 (in longer runs, every wrong value on all four was
  `read_spilled`'s `NullReferenceException` at a zero address); with the touch kept through the
  same round trip, no wrong value came in 8,000 rounds on each of the four (measured when the
  test was written). The listings below, those of `shared-data-class.test` and the `TOUCH`
  check of each library that `spill-race.test` links through the clang driver and, under the
  `lto` pipeline, through LTO, and the unit tests are the checks that fail every time the touch
  is missing.
- **Tests.** Unit tests (from the specification): five new `CLITrailerTest` cases run the
  trailer through the file's recording sink and its small CIL interpreter, which now models
  `'<msil>Data'`'s type initializer, `ldtoken` and the order of events:
  `SpilledDataTouchIsTheWholeModuleInitializer` (an image and nothing for phase 2: with the flag
  `<Module>::.cctor` is exactly `ldsfld '<msil>data'; pop; ret` with the `.cctor` flags, without
  it there is none, and `'<msil>Data'::.cctor` is the same in both),
  `SpilledDataTouchPrecedesPhaseTwo` (library types, a cross relocation and a constructor: the
  touch, then exactly the code without the flag; run alone, the module initializer starts phase
  1 at the touch, before the `ldtoken`s), `SpilledDataTouchFollowsPortableGuard` (the guard's
  head, the touch and the `ldtoken`, then the guard's two failure blocks after the last `ret`),
  `SpilledDataTouchWithoutImage` (function addresses only: the sink makes `'<msil>data'` once,
  for the touch, and phase 1 is the same with and without the flag) and
  `CountTrailerDataFields` (0 for one-phase inputs, and on 15 two-phase shapes, with the flag
  where there is a phase 1 and without it, the number of `'<msil>data'` fields that the sink saw
  `buildTrailer` make). `lld/test/MSIL/shared-data-class.test` (from the specification, listings
  through `listing.py`): the touch alone in `spill.dll` at `--msil-type-member-limit=4`, with
  `members.py` still finding the limit kept, and no `<Module>::.cctor` without the limit; the
  edge of the limit (at 11 the eleven fields of `'<msil>Data'` fit and there is no touch, at 10
  one spills and the touch is there); the same touch through
  `llc -mtriple=x86_64-unknown-linux-gnu-msil`; the touch, then a library input's `ldtoken` and
  `pop`; on `msil64-unknown-dotnet`, through `llvm-cil-dump --forms=canon`, the guard's ten
  instructions L0-L9, then the touch (or, without the limit, `L10: ret`), with the guard's two
  failure blocks after the last `ret`, also with a library input; a library without an image
  whose `'<msil>data'` exists for the touch alone (at limit 3; at 4 its four fields fit); a
  library whose methods spill into two spill classes that hold no field while the three fields
  of its `'<msil>Data'` fit (at limit 3), which has a phase 1 but gets no touch and no
  `<Module>::.cctor`, since the touch is keyed on the fields of `'<msil>Data'`, not on spill
  classes; a library whose phase 1 holds only data imports (no data and no export: a
  constructor reads four variables of the `libc.so.6` stub), in which at limit 3 `environ` and
  `optind` spill, `'<msil>data'` is made for the touch alone, `'<msil>Data'::.cctor` only calls
  `'<msil>init_dataimports'` and `<Module>::.cctor` is the touch, then the constructor's call,
  while without the limit nothing spills, with no `'<msil>data'` and no touch; and fields that
  spill with no phase 1 (three undefined weak variables at limit 2), which get no touch and
  link silently. Execution: `msil/test/M3/09-threads/spill-race.test` (a new directory;
  `REQUIRES: msil-csc`, in `08-atomics/barrier-spin.test`'s form): a `-shared` library of 64
  `static volatile int` variables, each with its own value, built at `-O0` and `-O2` and linked
  with `--msil-type-member-limit=8`, whose `%msil_canon` listing is checked first, for the
  touch at the start of `<Module>::.cctor` (`TOUCH`) and for the placement (a helper prints the
  classes of the address fields of `v00`, which must be `'<msil>Data'`, and of `v63`, which
  must be a spill class), inside a C# host that runs 64 rounds, each a first use of a fresh
  copy (`Assembly.Load(byte[])`) by two threads that one `Barrier` releases, the second after
  `Thread.SpinWait(1000 * r)` in round r; the host prints `spill race: 64 rounds, 0 wrong` and
  exits 0, when the library is bound to no reference pack or to the .NET Framework's or
  .NET 8's, on the leg's runtime and on each `msil_also_run` runtime, and, on the Windows
  triples with the library bound to mscorlib, on the .NET Framework 4.8. A C program, `main.c`,
  linked against each library with no member limit and verified and force-JITted with it as a
  dependency, calls `read_spilled`, `read_data` and `sum_all` and exits 11, 12 or 13 on a
  wrong value; FileCheck requires the `ldtoken` of `[spill]Race.Native` in its
  `<Module>::.cctor` (`INIT`) and `[exit 0]` (`PROG`) on the leg's runtime, in every reference
  mode, and, on the Windows triples with the library bound to mscorlib, on the .NET Framework
  4.8, but not on the `msil_also_run` runtimes, whose substitution force-JITs and
  runs an image without its dependencies. The test has no `.expected` file (a C# host has no
  native oracle, and the program's transcript is FileChecked). Its threads are C#'s because
  C's own thread functions are link errors until M28. It runs in `p3-full` and `wsl-p3`, and
  FX-1's gate also runs it on .NET 8 and through LTO on both host x86_64 triples;
  msil/test/README.md lists it.

Tests in the tree after FX-1: `lld/test/MSIL` 146 (unchanged; `shared-data-class.test`
extended), `msil/test/M3` 90 (one in the new `09-threads`), `CLITests` with 499 tests in 23
suites (new: five of `CLITrailerTest`, which has 34), and, unchanged, `llvm/test/CodeGen/MSIL`
186, `clang/test/CodeGen/MSIL` 48, `msil/test/Portable` 48, `msil/test/Programs` 248,
`msil/test/harness` 160 and `MSILTests` with 136 tests in 12 suites.

#### `%L` in formats built at run time: clang's check of `long double` arguments (FX-5)

FX-5 (plan section 6, FX-5) makes the usual case of `%L` in a format built at run time loud on the
Linux triples. Their C libraries, glibc and musl, read an `L` conversion (`%Lf`, `%Lg`, ...) as
their own 16-byte `long double` (the x87 format on x86_64, IEEE binary128 on aarch64), while
MSIL's `long double` is the 8-byte `double` (section 3), so `printf` reads, and `scanf` stores, 16
bytes where MSIL passed or owns 8. M26's checks see an `L` only in a format that is a string
literal; at a call whose format is not one, the format cannot be seen, but the arguments' types
can. FX-5 also corrects M26's checks on x86_64 windows-gnu, where they reported correct programs.
It applies the user's answer "(a) Park FX-3, go on" to Claude's question on FX-3 (2026-11-25),
whose option (a) said 'A small compiler step comes first: a `long double` passed straight to
`printf` warns, and to `scanf` fails (and the false error on MinGW goes).' The design is Claude's
(plan section 12's row 'FX-5's design'), shown to the user with FX-5's text, which the user
approved as shown ("(a) Apply as shown", 2026-11-26). FX-5's review rounds 1 and 2 added four
rules, Claude's choices, not shown to the user with that text (each is marked below where it is
described): round 1's check of `__printf_chk` and `__fprintf_chk`, which glibc before 2.40 calls
in place of `printf` and `fprintf`; round 1's check, where it is, of a format that a function
hands on under a format attribute of clang's own; round 2's rule for every format that a
function hands on, which replaced round 1's second rule and covers its case; and round 1's
report of a pointer to an array of `long double` in a `scanf`-family call. Nothing changes in
compiled code, in `msil-ld` or in any output file; a program without the calls below compiles as
before.

FX-5.0's probe, compiled with `clang -fsyntax-only --target=x86_64-unknown-linux-gnu-msil` and
glibc 2.43's headers (the glibc sysroot of FX-5's gate):

```c
#include <stdio.h>
#include <syslog.h>

int probe(long double x, double y, char *b, const char *s, const char *fmt) {
  printf(fmt, x);
  fprintf(stderr, fmt, 1, x);
  snprintf(b, 16, fmt, x);
  syslog(LOG_INFO, fmt, x);
  printf("%Lf\n", x);
  snprintf(b, 16, "%Lf", x);
  return sscanf(s, fmt, &x) + fscanf(stdin, fmt, &y, &x);
}
```

With those headers, before FX-5 clang reported M26's warning at the two literal `%Lf` (lines 9
and 10) and nothing else, and exited 0; with `-O2 -D_FORTIFY_SOURCE=1` only at line 9 (glibc's
overload of `snprintf` hid line 10), and at levels 2 and 3 nothing (the overload of `printf` hid
line 9 too). Since FX-5 it gives with them, in all four forms (plain, and `-O2` with
`-D_FORTIFY_SOURCE=1`, `=2` and `=3`), T-FX5-1 at the `x` of the four calls with `fmt` (lines 5
to 8), M26's warning at both literal `%Lf` and T-FX5-2 at the `&x` of `sscanf` and `fscanf`, and
exits 1 (here the first warning, one of M26's and the first error):

```text
probe.c:5:15: warning: 'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target [-Wformat]
probe.c:9:12: warning: the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target [-Wformat]
probe.c:11:25: error: 'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target [-Wformat]
```

With `-fno-builtin` it gives T-FX5-1 at the `x` of `snprintf` and `syslog` and M26's warning at
the literal `snprintf` only, and exits 0: glibc's `<stdio.h>` declares `snprintf` and its
`<sys/syslog.h>` declares `syslog` with a format attribute, but `printf`, `fprintf`, `sscanf` and
`fscanf` without one, and `-fno-builtin` drops clang's built-in one, so clang checks no format of
those four calls (case (4) of item 7 of 'Silent states with the user's OK' above).

glibc before 2.40 has no overloads for clang: at `_FORTIFY_SOURCE` levels 2 and 3 its macros turn
the calls of `printf` and `fprintf` (lines 5, 6 and 9) into calls of `__printf_chk` and
`__fprintf_chk`, which FX-5 checks with the format attributes of the C library's `printf` and
`fprintf` ("glibc's `_FORTIFY_SOURCE` wrappers" below), and the probe's other wrapped calls go
to `__builtin___snprintf_chk` and `__syslog_chk`, which have format attributes of their own.
glibc 2.39, Ubuntu 24.04's, whose headers the CI's Linux job compiles its hosted tests against,
is such a glibc; FX-5's gate compiles the probe with glibc 2.43's headers only.

- **What is checked, and where (plan 5.15.2's '`long double` formats (R15)' as section 12's row
  'FX-5's design' amends it).** `getMSILLongDoubleMismatchSize` in `SemaChecking.cpp` holds the
  one table of the C library's `long double` per MSIL host triple (x86_64 Linux: x87 extended
  precision in 16 bytes; aarch64 Linux: IEEE binary128 in 16 bytes; the Windows triples,
  windows-msvc and windows-gnu on x86_64 and aarch64, whose C runtimes are `msvcrt.dll` and the
  UCRT: IEEE double in 8 bytes). It returns the C library's size when that format differs from the
  compiler's `long double` (`TargetInfo::getLongDoubleFormat`), and 0 otherwise, also on the
  portable triples, whose C library is compiled with the compiler's own `long double`: today 16 on
  the four Linux triples and 0 on the six others. It compares formats, not triples, so it goes
  quiet by itself on a triple whose compiler `long double` becomes the C library's, and fires
  again there under `-mlong-double-64`, which clang accepts on the x86_64 triples only. M26's two
  checks call it in place of M26's helper. On a triple where it returns a size,
  `checkMSILLongDoubleArguments`, called in `Sema::CheckFormatArguments` right after a literal
  format returns and before every other diagnostic of a format that is not a literal (so
  `-Wformat-nonliteral`, `-Wformat-security` and `-Wmissing-format-attribute` do not change
  whether it fires at a call that it checks; a second call, through
  `checkMSILHandedOnFormatArguments` right before that return, takes the formats that a function
  hands on, below), reports T-FX5-1 at each data argument of type `long double` of a
  `printf`-family call and T-FX5-2 at each data argument of type `long double *` of a
  `scanf`-family call, once per argument, with the argument's range (typedefs and qualifiers seen
  through, `_Atomic` among them; an array argument has decayed to a pointer, and a pointer to an
  array of `long double` (or of arrays of it), such as `&a` for an array `a` or a two-dimensional
  array that has decayed to one, is reported too (Claude's choice from FX-5's review round 1, not
  shown to the user with FX-5's text, which named a pointer to `long double`); an argument of a
  dependent type is skipped). A
  call is checked wherever clang checks its format: a function with a `printf` or `scanf` format
  attribute, written in its declaration or clang's built-in one (the C library's `printf`,
  `fprintf`, `sprintf`, `snprintf`, `scanf`, `fscanf`, `sscanf` and their `v` forms), variadic or
  not, explicit imports (`import_module` and `import_name`) included, and a call through a pointer
  or field declared with such an attribute. A format that is a literal on every path never reaches
  the check; one with a literal branch (`c ? "%Lf" : fmt`) gets M26's text for that branch where
  clang checks it and T-FX5-1 or T-FX5-2 for the argument (Claude's choice: both are reported). A
  format that clang treats as checked elsewhere, a parameter of the enclosing function that the
  call hands on under a format attribute of that function (`SLCT_UncheckedLiteral`), is checked by
  `checkMSILHandedOnFormatArguments`. FX-5's text had such a format checked at the function's
  callers only; review round 1 checked it where it is when the function's only matching attribute
  was clang's own, and review round 2 replaced that with the rule below, which covers that case
  (both Claude's choices, not shown to the user with FX-5's text). When the function's matching
  attribute, of the call's format type and naming the format parameter, is written, not clang's
  own, on its first declaration, which its callers see, every data argument of the call is checked
  as for a format that is not a literal, except one that hands on a parameter of the function's
  own at one of the attribute's data positions whose type the check reports at the function's
  callers (`long double`; for `scanf`, a pointer to `long double`), as it is or through
  parentheses, casts, `std::forward` or `std::move`: the callers report those, by M26's checks or
  this one (`std::forward` and `std::move` count there only as clang's builtins, which
  `-fno-builtin` and `-ffreestanding` turn off, as `-fno-builtin-std-forward` and
  `-fno-builtin-std-move` turn off the one each names; under those switches such an argument is
  reported inside the function too, as well as at its callers).
  Otherwise every data argument of the call is checked there: when the function's only
  matching attribute is clang's own, such as the one that `-Wmissing-format-attribute` adds where
  its warning suggests one (the switch is also on with `-Wformat-nonliteral`, `-Wformat=2` and
  `-Weverything`), which clang adds in this translation unit only, so that callers in other files
  never see it; when the written attribute is only on the definition after a prototype without it,
  or on a later declaration; and when the attribute that names the parameter has another format
  type than the call's, which clang warns of. A `va_list` handed on has no data arguments to
  check. A caller in a file whose own declaration of the function lacks the attribute makes a call
  that clang does not check as a format call: case (4) of item 7 of 'Silent states with the user's
  OK' above, by Claude's reading, which the user confirmed (2026-12-21; plan section 12's row
  'Claude's four readings of the user's OKs (FX-5), confirmed'). With `-Wmissing-format-attribute`
  the calls of a function that clang has given such an attribute are checked too, as calls of any
  function with a format attribute. Other format types (`NSString`, `os_log`, `kprintf`, `strfmon`,
  `strftime`) and other targets do not change.
- **The two texts** (in the group `Format`, as M26's two are: `-Wno-error=format` makes T-FX5-2 a
  warning, and `-Wno-format` silences both with every other format check). T-FX5-1, the warning
  `warn_msil_printf_long_double_arg`: `'long double' argument with a format that is not a string
  literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long
  double' is an 8-byte 'double' on this MSIL target`. T-FX5-2, `warn_msil_scanf_long_double_arg`,
  an error by default (`DefaultError`): `'long double *' argument with a format that is not a
  string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into
  an 8-byte 'double' on this MSIL target`. The size is the C library's (16 on the four Linux
  triples). M26's two texts do not change.
- **System headers.** All four diagnostics, M26's two and FX-5's, carry `ShowInSystemHeader`, so
  they are reported in a system header too, such as an inline function of an installed library's
  header. Before FX-5 clang dropped M26's reports there, its `DefaultError` `scanf` one included:
  a literal `sscanf` `%Lf` in such a function compiled silently. Clang's own format warnings stay
  hidden there, as upstream (Claude's choice).
- **glibc's `_FORTIFY_SOURCE` wrappers, and the format checks that come back for their calls.**
  With `_FORTIFY_SOURCE` and optimization, glibc's headers put functions of their own in the place
  of some of the C library's, in one of two forms. From glibc 2.40 (FX-5's gate uses 2.43),
  `<bits/stdio2.h>` and `<bits/syslog.h>` declare for clang, beside the C library's own
  declarations, functions of the same names that are `overloadable`, take a `pass_object_size`
  parameter (`pass_dynamic_object_size` at level 3) and have no format attribute: `sprintf`,
  `vsprintf`, `snprintf` and `vsnprintf` from level 1, `syslog` and `vsyslog` from level 1 unless
  a strict standard mode is asked for, and `printf`, `fprintf`, `vprintf`, `dprintf` and, with
  `_GNU_SOURCE`, `asprintf`, `__asprintf` and `obstack_printf` from level 2. Overload resolution
  picks them, and clang gives an `overloadable` or `static` function no built-in format attribute,
  so before FX-5 clang checked no format of those calls, a literal `%L` included, with one
  exception: clang gives every function named `asprintf` or `vasprintf` at file scope in C (in
  C++, in an `extern "C"` block) a format attribute by its name (`format(printf, 2, 3)` or
  `format(printf, 2, 0)`, in `Sema::AddKnownFunctionAttributes`, also under `-fno-builtin`), so
  the overload of `asprintf` has one and clang checked its calls before FX-5 too. On the four
  Linux triples `getMSILFortifyLibraryDecl` finds, for a callee at file scope that is
  `overloadable` and has no format attribute, the file-scope declaration of its name that is not
  `overloadable`, has format attributes (written, as glibc's `snprintf`, `dprintf` and `syslog`
  have, or clang's built-in one, as its `printf` has) and has the callee's type apart from the
  marks on its parameters (`pass_object_size` is part of a function's type), and `Sema::checkCall`
  checks the call with that declaration's format attributes; the overload of `asprintf`, which has
  an attribute of its own, is not matched, and its calls are checked once, by that attribute.
  Before glibc 2.40, whose headers have no overloads for clang, levels 2 and 3 make `printf` and
  `fprintf` in C macros that call `__printf_chk` and `__fprintf_chk` with a flag before the format
  (`#define printf(...) __printf_chk (__USE_FORTIFY_LEVEL - 1, __VA_ARGS__)`), and
  `<bits/stdio2-decl.h>` declares both without a format attribute; the other functions that its
  macros call (`__builtin___sprintf_chk`, `__builtin___snprintf_chk`, `__dprintf_chk`,
  `__syslog_chk`, ...) have format attributes. glibc 2.39, Ubuntu 24.04's, is such a glibc. On the
  four Linux triples `getMSILFortifyChkLibraryDecl` finds, for a variadic callee at file scope
  named `__printf_chk` or `__fprintf_chk` that is not `overloadable` and has no format attribute,
  the file-scope declaration of `printf` or `fprintf` that is not `overloadable`, has format
  attributes (written, or clang's built-in one) and has the callee's parameters without the
  integer flag before the format, and `Sema::checkCall` checks the call with that declaration's
  format attributes, their indices moved one place, past the flag, as clang's
  `__builtin___printf_chk` and `__builtin___fprintf_chk` have them. Under `-fno-builtin` or
  `-ffreestanding` glibc's `printf` and `fprintf` have no format attribute, so a call of
  `__printf_chk` or `__fprintf_chk` is not checked there, as the plain calls are not. This second
  rule is Claude's choice from FX-5's review round 1, not shown to the user with FX-5's text,
  which named only the overloads; like the overload rule, which the user approved with that text,
  it brings back clang's other warnings for the calls that it matches. Through either rule a call
  gets M26's checks, FX-5's type check and, since that is how clang's format checker is reached,
  clang's other checks of a format attribute (argument types and counts, `-Wformat-security`;
  `-Wformat-nonliteral` and `-Wmissing-format-attribute` where they are on). Those come back for
  such calls while the triple has the mismatch, as clang checks the same calls without
  `_FORTIFY_SOURCE` and unlike native clang with the same headers, so a `-Werror` build can stop
  at a warning that native clang does not give (`-Wno-error=format` lets it go on for the warnings of the group `Format`; the other format warnings that are on need their own switch, such as `-Wno-error=format-nonliteral` for `-Wformat-nonliteral` and `-Wmissing-format-attribute`, or `-Wno-error=format-pedantic` for `-pedantic`'s `-Wformat-pedantic`). Clang's
  buffer-size warnings (`-Wformat-overflow`, `-Wformat-truncation`, `-Wfortify-source`) stay off
  for these calls, as before. Only calls are checked, not an overload's body, and the overload
  rule cannot see the body: it takes an overload of that type, a program's own included, for a
  variant of the C library's function, as glibc's are. Nothing changes on the other triples or for
  a callee that the rules do not match (an overload of another type, or one with a format
  attribute of its own).
- **x86_64 windows-gnu.** Until FX-5 M26's checks fired on every triple whose native `long double`
  is wider than `double`, x86_64 windows-gnu among them. Its C runtimes, `msvcrt.dll` and the
  UCRT, read and store `%L` as an 8-byte `double`: `05-variadics/msvcrt-ldfmt.test`, a
  windows-msvc program, calls `msvcrt.dll`'s `vsprintf` and `sscanf` as explicit imports and the
  UCRT's `snprintf` and `sscanf`, with formats built at run time; `%.3Lf|%d` of 2.5 and 7 prints
  `2.500|7` through both printing functions, and `%Lf %d` stores 2.5 and 7 through both `sscanf`s
  into a `long double` between two 16-byte guards that stay intact. So M26's reports there were
  false, and they ended; windows-msvc, `aarch64-w64-windows-gnu` and the portable triples get
  no report, as before. A native library's format function built by MinGW's own compilers,
  which reads `%L` as a 16-byte x87 `long double`, is no longer reported there either (case
  (7) of item 7 above).
- **What the check cannot see**, silent with the user's OK until a native-width `long double` or
  FX-3 is in on each Linux triple, at the latest until 2027-01-16, when the orchestrator stops and
  asks the user (item 7 of 'Silent states with the user's OK' above, which lists the cases): a
  `long double` handed on in a `va_list`, wide-character formats, calls through pointers or other
  expressions without a format attribute, calls that clang does not check as format calls (the C
  library's functions under `-fno-builtin` or `-ffreestanding` with glibc's headers, declarations
  without a prototype), a `long double *` converted to another pointer type, another argument
  that holds a `long double` or points to memory meant for one (a structure or union that starts
  with one, a `_Complex long double`, a `char` buffer, a block of its size), and on aarch64
  `strfmon` with `%Ln` or `%Li`. FX-5 adds no check in `msil-ld`, and does not report glibc's `ll`
  and `q` or C23's `w64`, `wf16`, `wf32` and `wf64` before a floating conversion in a literal
  format, which clang's own `-Wformat` warning `length modifier '<m>' results in undefined
  behavior or no effect with 'f' conversion specifier` reports (before C23, clang reads the `w` of C23's modifiers as Microsoft's length modifier: that warning names `'w'` for `%wf16f`, `%wf32f` and `%wf64f`, and `%w64f` gets `invalid conversion specifier '6'` from `-Wformat-invalid-specifier`, which `-Wformat` includes).
- **False positives and the way out.** The check cannot see the format, so it also reports
  correct calls: one whose format has no `L` for that argument, and one of a program's own
  format function (declared with `format(printf, ...)`) that reads an `L` as MSIL's 8-byte
  `long double`. The user accepted this with the answer "(a) Park FX-3, go on" ('The check may
  hit a few correct calls.'). In C++ under `-fno-builtin`, `-ffreestanding`,
  `-fno-builtin-std-forward` or `-fno-builtin-std-move` it also reports, besides a format
  function's callers, the correct call inside the function that hands its own `long double` or
  `long double *` on through `std::forward` or `std::move` (part of review round 2's rule,
  Claude's choice: 'What is checked, and where' above). The way out is the same for every report:
  pass a `double` and drop the `L` (`%f`; for `scanf`, a `double *` with `%lf`), which is the same
  value in an MSIL program. For such a call there is a second way out: hand the parameter on as it
  is, since for a `long double` or a pointer `std::forward` and `std::move` change nothing.
  `-Wno-error=format` makes T-FX5-2 a warning, also for a `-Werror` build that these warnings
  stop, and `-Wno-format` silences all four with every other format check.
- **Its end.** The check stands in for the right answer, which removes its reason on a triple: a
  native-width `long double` there (the user's prov-1 pick, a later fidelity feature, tried in
  Claude's prototype), after which the helper returns 0 there and the checks, and the other
  format checks of glibc's wrappers that FX-5 brings back, go quiet by themselves; or FX-3's
  format wrappers (parked: plan section 12's row 'Run order after FX-1, and FX-3 parked'). If
  neither is in on a Linux triple by 2027-01-16, the orchestrator stops and asks the user.
- **Hooks.** `DiagnosticSemaKinds.td` and `SemaChecking.cpp` keep M26's `hook` blocks in
  `msil/utils/upstream-hooks.txt`, with FX-5's hunks in their comments (no new diagnostic group);
  the `SemaChecking.cpp` block also runs `clang/test/Sema/overloadable.c` and `pass-object-size.c`
  (calls of `overloadable` and `pass_object_size` functions on other targets, which the hunks in
  `Sema::checkCall` leave alone) and, on other targets, where the type check's second call, for a
  format that a function hands on, does nothing, `format-attr-missing.c`,
  `format-attr-missing-gnu.c`, `format-attr-missing.cpp` and `format-attr-missing.m`
  (`-Wmissing-format-attribute`'s warnings, notes and fix-its) and `clang/test/Sema/attr-format.c`
  and `clang/test/SemaCXX/attr-format.cpp` (calls in which non-variadic format functions hand
  their formats on), so the manifest has 494 lit inputs and `min-pass` 450, seven more each (`pass-object-size.c` was an input already, of the `SemaOverload.cpp` block).
- **Tests.** `clang/test/Sema/msil-long-double-format.c`, rewritten for FX-5's keying (22 RUN
  lines), in three sections. The C section (17 RUN lines): the `printf` warnings and the `scanf`
  errors on the four Linux triples (with `-Wno-error=format`, on one x86_64 and one aarch64
  triple, the `scanf` ones as warnings), nothing on `x86_64-w64-windows-gnu-msil` (where M26's
  reports ended), `aarch64-w64-windows-gnu-msil`, both windows-msvc triples,
  `msil64-unknown-dotnet` and `msil32-unknown-dotnet` or under `-Wno-format`, and a FileCheck run
  that pins the flag `[-Wformat]` on T-FX5-1 and on T-FX5-2; M26's literal cases and the `va_list`
  ones; with a format that is a parameter, T-FX5-1 at each `long double` argument of `printf`,
  `fprintf`, `sprintf` and `snprintf` (two in one call give two; an `_Atomic long double` too), of
  a program's own variadic function declared with `format(printf, 1, 2)` (a false positive; also
  with GCC's spelling, `gnu_printf`), of a non-variadic one, of an explicit import and of a call
  through a pointer or a field with a format attribute, and T-FX5-2 at each `long double *`
  argument of `scanf`, `fscanf` and `sscanf`, a decayed array included, and at each pointer to an
  `_Atomic long double` (in each spelling) or to an array of `long double` (`&a`, a
  two-dimensional array that has decayed, and its address); nothing for `double` and `double *`
  arguments, a `long double` before the format, a `va_list` handed to `vprintf` or `vsscanf`, a
  function or a pointer without a format attribute, a wide format and a `long double *` cast to
  `void *`, nor where the type check's two filters keep it out (a `long double` or a `long
  double *` before the format of a `va_list` function, the arguments of a `format_matches`
  function, and other format types: `strfmon` with a `long double` or a `long double *` and
  `kprintf` with a `long double *`); the two forms of `?:`; non-variadic functions that hand their
  formats on under a format attribute written on their first declaration (the definition, or a
  prototype before it): nothing inside for a `long double` or `long double *` parameter of their
  own at the attribute's data positions (handed on as it is, in parentheses or through a cast),
  which T-FX5-1, T-FX5-2 and M26's text report at their
  callers, and T-FX5-1 or T-FX5-2 inside for a `long double` made from a `double` parameter, the
  address of a local `long double` handed to `sscanf`, a `long double` parameter before the data
  positions and a `long double` handed to a non-variadic format function, whose callers pass a
  `double`, a `double *` or an `int` at the data positions and get nothing; two whose attribute is
  only on the definition, after a prototype without it: T-FX5-1 and T-FX5-2 inside, and at the
  calls after the definition; a variadic function that passes a `long double` of its own to
  `printf`: T-FX5-1 inside; a part marked as a system header (a line marker) with all four reports
  and none of clang's own warnings; overloads in the shape of glibc's for `printf`, `snprintf`,
  `vsnprintf`, `dprintf` and `syslog` in that part, and one outside it for a format function of
  the program's own, whose calls get M26's text, T-FX5-1 and clang's own warnings for a `%d` with
  a `double` and for `-Wformat-security`, and nothing through an overload of another type or on
  the other triples; the overload rule's guards: an overload with a format attribute of its own
  and one in the shape of glibc's `asprintf` (clang's attribute by its name), each call reported
  once, and nothing through an overload when every declaration of its name with a format attribute
  is `overloadable`; a second part marked as a system header, in the shape of glibc 2.39's
  headers, with `printf` and `fprintf` as macros that call `__printf_chk` and `__fprintf_chk`,
  declared without a format attribute, whose calls get M26's text, T-FX5-1 and clang's own
  warnings; and a `-DPLAIN` pair that declares the C library's functions without format
  attributes, as glibc's `<stdio.h>` does: the same reports through clang's built-in attributes,
  and nothing with `-fno-builtin`. The `-Wformat=2` section (two RUN lines with `-DFORMAT2`, on
  `x86_64-unknown-linux-gnu-msil` and `x86_64-w64-windows-gnu-msil`):
  `-Wmissing-format-attribute`'s warning and note at the first call that hands a function's format
  on, and on Linux T-FX5-1 or T-FX5-2 at that call when it passes a `long double` or a `long
  double *` (reported before the warning) and at the calls after it, which the implicit attribute
  leaves to callers that never see it, also where the format reaches the parameter through a
  `const` local's initializer; nothing inside a function whose attribute is written. The C++
  section (three RUN lines with `-x c++ -std=c++17`, on `x86_64-unknown-linux-gnu-msil`,
  `aarch64-unknown-linux-musl-msil` and, with nothing, `x86_64-w64-windows-gnu-msil`): the calls
  of member functions (a method and a constructor, whose attributes count the implicit `this`, and
  a static one), the overload rule in C++ (an overload in an `extern "C"` block is matched, among
  C++ overloads of the name the one of the overload's type is taken, and an overload in a
  namespace or with another exception specification is not checked), an `__fprintf_chk` with a
  format attribute of its own, whose calls are reported once, a `long double` handed on under a
  written attribute through clang's builtin `std::forward` (a function template's pack) or
  `std::move` (a function's own parameter), reported at the callers and not inside, and templates:
  nothing at a definition, a report at each instantiation with `long double` or `long double *`,
  none with `double`, and, in one that hands its format on under a written attribute, a pack
  converted to `long double`, reported in the instantiation, the caller's `double` not. Every text
  is pinned whole. `msil/test/M3/05-variadics/msvcrt-ldfmt.test`
  (Windows triple only, with its `.expected` file): the probe of `msvcrt.dll`'s and the UCRT's
  `%L` above, against the native oracle, which calls the UCRT's `vsprintf` and `sscanf` in place
  of `msvcrt.dll`'s; it compiles without a diagnostic, since the Windows triples have no mismatch.
  FX-5 adds no unit test.

Tests in the tree after FX-5: `msil/test/M3` 91 (one more in `05-variadics`, which has nine),
`clang/test/Sema/msil-long-double-format.c` rewritten, and, unchanged, `llvm/test/CodeGen/MSIL`
186, `clang/test/CodeGen/MSIL` 48, `lld/test/MSIL` 146, `msil/test/Portable` 48,
`msil/test/Programs` 248, `msil/test/harness` 160, `CLITests` with 499 tests in 23 suites and
`MSILTests` with 136 tests in 12 suites.

#### Calls through native function pointers: the temporary warning (FX-4)

FX-4 (plan section 6, FX-4) makes `msil-ld` warn, until M28, when a program's own code calls
`GetProcAddress`, `dlsym` or `dlvsym`. Each returns the address of a native function that it
looks up at run time, and C calls such a pointer with a managed `calli`, Phase 2's form of every
indirect call (section 2, "C and LLVM IR"), which enters the native code with no transition from
managed code (plan section 12's row 'Known limitation until M28 (Claude's record; it decides
nothing for the user)'; section 3's row "Native functions called from C through pointers" says
what that does to a program). FX-4 carries out the user's answer "C" to Claude's question on
calls through native function pointers (NFP, 2026-11-23 00:27 CST), whose option (c) read 'A
temporary warning (the same sketch and way out)'. The design is Claude's (plan section 12's row
'Calls through native function pointers until M28'), shown to the user with FX-4's text, which
the user approved as shown ("(a) Apply as shown", 2026-11-23); the user kept the step with the
answer "a" to Claude's question whether FX-4 still earns its step (2026-12-21), which Claude reads
as the pick of '(a) Keep FX-4' (plan section 12's row 'FX-4 kept, with the user's OK for the
silence until its commit'). The warning changes no binding, stub or byte of the output: a warned
program links and runs as before.

FX-4.0's probe `gpa.c` declares the two functions that it calls (no system header) and is
compiled with `clang -c -O2 --target=x86_64-pc-windows-msvc-msil`:

```c
typedef void *HMODULE;
typedef long long (*FARPROC)(void);
typedef unsigned long (*GetTickCountFn)(void);

HMODULE GetModuleHandleA(const char *ModuleName);
FARPROC GetProcAddress(HMODULE Module, const char *ProcName);

int main(void) {
  GetTickCountFn Tick = (GetTickCountFn)GetProcAddress(
      GetModuleHandleA("kernel32.dll"), "GetTickCount");
  if (!Tick)
    return 1;
  return Tick() == 0 ? 2 : 0;
}
```

Linked by the driver (`clang --target=x86_64-pc-windows-msvc-msil gpa.o -o gpa.exe`), it prints
T-FX4-1 once and exits 0:

```text
msil-ld: warning: native function 'GetProcAddress' (KERNEL32.dll) returns native function pointers; a call through one skips the transition to native code, which is not supported for MSIL yet; declare the function it looks up and call it directly
>>> referenced by gpa.o:(main)
```

Its twin `dls.c` calls `dlsym(dlopen((void *)0, 2), "abs")` (2 is `RTLD_NOW`) and is compiled
and linked for `x86_64-unknown-linux-gnu-msil` with a sysroot of Linux libraries; its link
prints the same text for `'dlsym' (libc.so.6)`. Both images are byte for byte those that HEAD's
build linked from the same objects before FX-4 (1,536 bytes each; FX-4.0's comparison, which
FX-4's gate repeats), and the listing of `gpa.exe` shows `GetModuleHandleA` and
`GetProcAddress` as P/Invokes of `KERNEL32.dll` and the call through the pointer as
`calli int32()`.

- **What is checked, and where (plan section 12's rows for FX-4, as built).**
  `isNativeFunctionPointerSource`, in the new `lld/MSIL/NativeFunctionPointers.cpp`, holds the
  sorted table of the three names (`dlvsym` is glibc's versioned `dlsym`; including it is
  Claude's design), and `getNativeFunctionPointerWarningText` builds T-FX4-1. Two hooks call
  them among the checks that `msil-ld` already makes of natively bound functions (the callback
  list's among them), and match a function as the callback list does, by the name of the symbol,
  its import name or the native entry that it binds to, but without the list's exemption of
  explicit imports: in a link that writes an image (CIL objects and archive members, and bitcode
  through LTO, whose result `msil-ld` binds after LTO), `CallBinder::checkNativeReferences` warns
  for each natively bound function with live references, before and besides that function's
  other checks; for `--lto-emit-asm` text, `annotateImports` warns for a used declaration that
  binds natively, in its explicit-import branch when the symbol's name or its import name is
  listed, and in its lookup branch after the data check.
  Only one of the two runs in a link (`--lto-emit-asm` takes no CIL objects), so a program gets
  one warning per symbol and link, with up to three `>>> referenced by <file>:(<function>)`
  lines and then `>>> referenced <n> more times`: the lines of the undefined-symbol report's
  error path (plan 5.10.10), which `SymbolTable::reportUnresolved` and
  `SymbolTable::reportReference` now print through lld's `warn()` when their new parameter
  `isWarning` is set, while every existing caller keeps its error. With bitcode inputs (LTO with
  an image, `--lto-emit-asm`, or an object beside a bitcode file), the lines are still those of
  the undefined-symbol report: they name each function or variable of a bitcode file whose code or
  initializer refers to the symbol before LTO, also one that LTO then removes, and come before the
  CIL objects' lines, which name only live methods and data (those that `--gc-sections` keeps);
  the warning itself needs a live reference, one that the output keeps. An archive member is named
  `<archive>(<member>):(<function>)`. `<name>` is the symbol that the code references (an
  `import_name` declaration's C name, never its entry) and `<module>` the module that it binds
  to: an explicit import's own module as written (`kernel32.dll`), else the module that the
  binding found (`KERNEL32.dll` from the Windows SDK's `kernel32.lib`, `libc.so.6` from glibc,
  `libc.so` from musl). T-FX4-1 carries no phase or milestone number (plan 5.15.1 rule 2).
- **What warns, and what does not.** On every host triple, through CIL objects, LTO with an
  image and `--lto-emit-asm`: calls and address-only references (the function's address stored
  in a table), `dllimport` declarations as `<windows.h>` writes them, `import_name` declarations
  (`my_lookup` bound to `dlsym` is named `my_lookup`), explicit imports (`import_module` with or
  without `import_name`), a name that an `oldnames.lib`-style weak alias resolves to one of the
  three (matched by its native entry), and archive members. A `-shared` library's own code warns
  at the library's own link, through CIL objects and LTO with an image (`--lto-emit-asm` cannot
  write a `-shared` library); a program linked against it that calls none of the three itself does
  not warn. No warning: code that the link drops (a function that nothing calls, which an object
  link's `--gc-sections` (the default) and LTO remove; with `--no-gc-sections` an object link
  keeps it, and its call warns), a declaration that nothing references, a program's own definition
  of one of the names, the data-import helper's own `LoadLibraryW` and `GetProcAddress` (Windows)
  or `dlopen` and `dlsym` (Linux) P/Invokes, which no input references (plan 5.10.12; a program
  that imports native data and also calls `dlsym` itself warns once, for its own call), and
  `msil64-unknown-dotnet`, where nothing binds natively (a `dlsym` call there keeps its
  undefined-symbol error). The warning follows what the output keeps ("What is checked, and where"
  above): LTO keeps a function that nothing calls only at `--lto-O0` and only from bitcode without
  a module summary (as `llvm-as` writes it; clang's `-flto` writes one), and its call then warns
  where the output holds it, in `--lto-emit-asm` text and in an image linked with
  `--no-gc-sections` (Claude's probe, 2026-12-24).
- **The way out.** Declare the function that the program looks up and call it directly, so that
  `msil-ld` binds it as a P/Invoke, which makes the transition: a `main` that declares
  `unsigned long GetTickCount(void);` and calls it links with no warning on
  `x86_64-pc-windows-msvc-msil`, `GetTickCount` a P/Invoke of `KERNEL32.dll` (Claude's probe,
  2026-12-23). For a function of another native library, link that library or declare the
  function with `import_module` (and `import_name`). A library that the program loads by path at
  run time, or a function that it names only at run time (plug-ins, Lua's `package.loadlib`), has
  no way out before M28: the warning stays, the program links and runs, and a short call through
  the pointer works (section 3). No switch silences the warning; `--fatal-warnings` (clang:
  `-Wl,--fatal-warnings`) makes it an error, by lld's rule: the same lines with
  `msil-ld: error:`, a failed link and no output. Under `--lto-emit-asm` T-FX4-1 comes from the
  import analysis that runs before code generation, which an error skips (plan 5.9.6), so there,
  as an error, it also stops the link before code generation, whose own errors are then not
  printed: a prototype-less `dlsym` whose address alone is used gives T-FX4-1 alone, as an error,
  where before FX-4 the same link printed code generation's
  `the signature of prototype-less function 'dlsym' (libc.so.6) cannot be derived: ...` (which,
  without `--fatal-warnings`, still follows the warning). The analysis's own errors (such as a
  native variadic function's address, a function of the callback list or a native `long double`)
  still print beside it, and a link that writes an image prints the function's own error beside it
  too (Claude's probe, 2026-12-24).
- **The tree's Lua** warns at every link: `loadlib.c`, which implements `package.loadlib` and the
  C searchers of `require`, calls `GetProcAddress` on the Windows triples (Lua's `LUA_DL_DLL`)
  and `dlsym` on the Linux triples (`LUA_USE_DLOPEN`), and `luaL_openlibs` keeps it live, so each
  link of the tree's Lua tests (`lua-embed.test` and `lua-suite.test` in `msil/test/Programs/lua`,
  and `msil/test/Programs/det/lua.test`) prints T-FX4-1 for that function. The tests stay as they
  are; FX-4's gate runs them and checks the warning in the links of `lua-embed.test` on
  `x86_64-pc-windows-msvc-msil` (`GetProcAddress`) and `x86_64-unknown-linux-gnu-msil`
  (`dlsym`).
- **What the check cannot see**, silent with the user's OK until M28 (item 11 of 'Silent states
  with the user's OK' above): a native function pointer that C gets in any other way than its own
  call of one of the three, from another native function (`wglGetProcAddress`,
  `eglGetProcAddress`, `vkGetInstanceProcAddr`), from a structure or a variable that native code
  fills, from a library built by this toolchain (whose own link warns when its code calls one of
  the three) or from a .NET member through a managed call (`NativeLibrary.GetExport`,
  `NativeLibrary.TryGetExport`, `Marshal.GetFunctionPointerForDelegate`); and `clang -S` or llc
  text that declares one of the three with `import_module` and is built with ilasm, which no
  linker sees.
- **Its end.** The warning is a recorded temporary diagnostic ('Recorded temporary workarounds'
  above). M28's dispatch (plan 5.15.3, 'The dispatch') looks every indirect call up in the
  assembly's table of its own C functions and calls a pointer that the table does not hold with
  `calli unmanaged cdecl`, with the transition; M28 removes the check (the two files, their line
  in `lld/MSIL/CMakeLists.txt` and the two hooks) and its test, and keeps the warning form of the
  reference report, which M28's signal warning uses (plan section 12's M28 row for FX-4).
- **Tests.** `lld/test/MSIL/native-fnptr-warning.test` (from the specification; a split-file
  test with inputs of its own: a `kernel32.def` built as `llvm-lib` and `llvm-dlltool` import
  libraries for x64 and ARM64, a `libc.so.6` stand-in with glibc's symbol versions and a musl
  `libc.so`, each for `EM_X86_64` and `EM_AARCH64`, a second `libc.so.6` stand-in for `EM_X86_64`,
  unversioned, that also defines `qsort` and `strtold`, a weak alias in an archive and a native
  data import) checks the cases listed in "What warns, and what does not" above, pinning T-FX4-1
  whole, as a warning and, under `--fatal-warnings`, as an error, with its `>>> referenced by`
  lines. Each case but `msil64-unknown-dotnet`'s runs on one of the two x86_64 execution triples,
  those of `GetProcAddress` on `x86_64-pc-windows-msvc-msil` and those of `dlsym` and `dlvsym` on
  `x86_64-unknown-linux-gnu-msil`, through CIL objects, LTO with an image and `--lto-emit-asm`,
  except `dlvsym`, the `-shared` library and the program linked against it, which are checked
  through an object; the six other host triples run the plain `GetProcAddress` or `dlsym` call
  through objects, each image's machine checked. Two inputs that call `dlsym` (also an object
  beside a bitcode file) give two lines, each checked once, in either order; four give three
  lines, pinned in load order (`quad.o:(main)`, `f2.o:(f2)` and `f3.o:(f3)`, or the `.bc` names),
  then `>>> referenced 1 more times`. Further cases: an input whose `main` and a function that
  nothing calls both call `dlsym` (through an object one line, `main`'s, and both with
  `--no-gc-sections`; through LTO both functions, as in the undefined-symbol report); `dlsym` and
  `dlvsym` called in one function (two warnings, `dlsym`'s first); two symbols on one native
  entry, `my_lookup` (`import_name("dlsym")`) and then `dlsym`, called in one function (two
  warnings, `my_lookup`'s first, each with its one line; the listing and the text have a P/Invoke
  for each, with the entry `dlsym`); a declaration whose C name alone is listed (`dlsym` with
  `import_name("dlopen")`, also as an explicit import); and, with no warning, two bodies that
  nothing calls, which `--lto-O0` keeps but no output holds: a header-style inline copy
  (`linkonce_odr` in a COMDAT) that calls `GetProcAddress` (also through an explicit import) and
  an `available_externally` body that calls `dlsym`. Where another check of the function fails
  too, each link fails and prints T-FX4-1 (as a warning, or under `--fatal-warnings` as an error)
  with its line, an empty line, then that check's error with its own line, through CIL objects,
  LTO with an image and `--lto-emit-asm` alike, for: a prototype-less `dlsym` whose address alone
  is used (`the signature of prototype-less function 'dlsym' cannot be derived: ...`); a variadic
  `dlsym` whose address alone is used (the address of a native variadic function), from
  `libc.so.6` and as an explicit import, `import_module("libc.so.6")`, with no library; a variadic
  `dlsym` that is called (neither a `va_list` variant nor an entry in the fixed-arity list); and
  `dlsym` declared with `import_name("qsort")` (a function of the callback list) or
  `import_name("strtold")` (a native `long double`), linked with the second stand-in. Under
  `--lto-emit-asm` the prototype-less `dlsym`'s error is code generation's, with the module,
  `(libc.so.6)`, and no `>>>` line, and under `--fatal-warnings --lto-emit-asm` T-FX4-1 is that
  link's only error, since the link stops before code generation; the other cases print their
  errors there too. Every warned link that writes its output shows the usual P/Invoke and, where
  the program calls through the pointer, `calli int32()` in its listing (or text); every
  `--fatal-warnings` link fails and writes nothing (the test's `fatal` folder stays empty); and
  every `msil-ld` link checks that it prints nothing beyond its pinned lines (no crash banner and
  no other `error:`, `warning:` or `>>>` line) or, in the quiet cases, nothing at all (`count 0`).
  It also passes with `--param RUN_LLD_MAIN_TWICE=1` (FX-4 keeps no state across links). No other
  test in `lld/test/MSIL` reaches T-FX4-1. FX-4 adds no unit test.

Tests in the tree after FX-4: `lld/test/MSIL` 147 (new: `native-fnptr-warning.test`), and,
unchanged, `llvm/test/CodeGen/MSIL` 186, `clang/test/CodeGen/MSIL` 48, `msil/test/M3` 91,
`msil/test/Portable` 48, `msil/test/Programs` 248, `msil/test/harness` 160, `CLITests` with 499
tests in 23 suites and `MSILTests` with 136 tests in 12 suites.

## 3. What Phase 2 does not do

Phase 2 is the linker phase; most of what it leaves out is Phase 3's (plan section 7, P3-A and
P3-B). The middle column says what a program meets today, the last one where it is planned:
plan section 6 splits Phase 3 into the milestones M24-M35, and the rows that M24, M25, M26,
M27, MC-1, R-a, FX-5 and FX-4 changed name theirs. The rows describe the host triples; what the
portable triple `msil64-unknown-dotnet` leaves out, and until which step, is the table "What
stays loud on msil64" in section 2, "The portable target msil64-unknown-dotnet (P-1a)", and
the last rows below. The link-semantics matrix pins the Phase 2 diagnostic of each P3 row whose
milestone has not come (section 1).

| Feature | Phase 2 | Planned |
|---|---|---|
| Any other external function (`malloc`, `strlen`, `exit`, ...) or external variable (`environ`, `stderr`, ...) that no file of the program defines | `-S` and llc: `... is not a Phase-1 import` and `external global variable ... (phase 2 linker)`; in a CIL object (M19) both are undefined symbols. `msil-ld` binds such functions to the native libraries of the link (M15, section 2) and imports such variables (M20; in M15-M19 `importing native data symbol '<name>' (<module>) is not supported yet`); a symbol that nothing defines is `undefined symbol: <name>`, and a `weak` declaration that nothing defines is null instead (section 2) | linked programs: done (functions M15, variables M20); `-S` and llc compile one module and keep the errors |
| Variadic functions: definitions and calls | done in M26 (section 2, "Variadic functions and acyclic dynamic allocas (M26)"): definitions and calls over a native-layout `va_list`, native variadic functions through their `va_list` variants or with fixed arity per call site, the UCRT's `printf` family on windows-msvc. What stays an error: a floating-point variadic argument or a structure by value passed to a fixed-arity native function (the first on the System V triples only), a native variadic function with neither a variant nor a list entry, the address of a native variadic function (until M28), a `musttail` call, and the backstops for prototype-less and fixed-arity declarations, for the AArch64 Darwin triples and for calling conventions other than C. A C variadic function called through a pointer by native code or by another assembly fails fast from M28. Until M26 every definition and call was an error, and a call of a native variadic function (`printf`) was `native function 'printf' (<module>) is variadic; calls of native variadic functions are not supported for MSIL yet (phase 3)` | done (M26), Design.md 4.7; native addresses M28 |
| The `va_arg` instruction in LLVM IR (other front ends, hand-written IR; clang expands C's `va_arg` itself) | since M26 expanded on the `char *` triples (Windows) and, on the System V and AAPCS64 triples, the error `the va_arg instruction is not supported for MSIL on this triple; clang lowers C's va_arg itself` (until M26 on every triple `the va_arg instruction is not supported for MSIL yet (phase 3 variadics)`). One of a struct or array type is invalid IR on every target since upstream 74a120bff99f (merged at 1838cefa99c0): the IR verifier rejects it with `va_arg with an aggregate type is not supported` (clang: `invalid LLVM IR input: ...`; llc: then `input module cannot be verified`). Only in IR that skipped the verifier (`llc -disable-verify`) does it reach the backend, which reports it with the text above before instruction selection, which crashed on it (as it does natively), and gives its function no method (M12) | phase 3 (Design.md 4.7) |
| `thread_local` / `_Thread_local` | error: `thread-local variable @<name> is not supported for MSIL yet`, also for a `weak` declaration that nothing defines (which is not made null, unlike other weak declarations) | phase 3 (Design.md 4.4) |
| Dynamic `alloca`, VLAs, `stacksave`/`stackrestore`, `__builtin_frame_address` | since M26 a dynamic alloca on no loop of its function is a `localloc` in the middle of the method, and `stacksave`/`stackrestore` in such functions are deleted; one in a loop is `a dynamic stack allocation that can repeat within one call (a VLA or alloca in a loop) is not supported for MSIL yet`, and since M27 so is one that a `longjmp` can re-enter (one after a `setjmp` site with a wrapped call), even with no loop in the source; `__builtin_frame_address` is `llvm.frameaddress is not supported for MSIL yet` (section 2, M26). Until M26 every one was an error (`... phase 3 shadow stack`) | acyclic: done (M26); in loops, after a `setjmp` site with a wrapped call, and `__builtin_frame_address(0)`: M32's shadow stack (Design.md 4.2) |
| `setjmp`/`longjmp` | done in M27 (section 2, "setjmp and longjmp (M27)"): every call that may `longjmp` after a `setjmp` site goes through a wrapper with a whole-body IL `.try` and filter, and `longjmp` throws an `ExternalException` that only the target frame's filter accepts, within one assembly and across library assemblies, on every pipeline and in `-S` and llc text. What stays: every `longjmp` is a first-chance CLR exception (about 26-44 us on the .NET Framework and .NET 8, 7-9 us on .NET 10); a `longjmp` out of a C function that native code called works on Windows and aborts the process on Linux (status 134, from M28 the thunk filter's FailFast), and through another assembly's function pointer it works on both OSes until M28, then on Windows only; `__builtin_setjmp`/`__builtin_longjmp` are `__builtin_setjmp ('llvm.eh.sjlj.setjmp') is not supported for MSIL; use setjmp` (and `longjmp`); taking the address of a `setjmp` name and calling another `returns_twice` function (`vfork`, `getcontext`) are errors; `msil-ld` still refuses to bind the family to a native library (N4), which only an object built without the lowering meets; the windows-gnu, musl and aarch64 spellings are unverified. From M24 to M27 it was an error on every path: on the Linux triples `-S` and llc reported `undefined function '_setjmp' is not defined in this module and is not a Phase-1 import` and `msil-ld` each name of the family, `<file>: '_setjmp' cannot be bound to a native library: setjmp and longjmp are lowered by the compiler`; on the Windows triples clang's `setjmp`, which passes the frame address, stopped at `llvm.frameaddress is not supported for MSIL yet`; and the builtins were `llvm.eh.sjlj.setjmp is not supported for MSIL yet (phase 3 setjmp/longjmp)`. Until M24 this row said only "error", which was wrong for the Linux object pipeline: `msil-ld` bound the functions to `libc.so.6` without a diagnostic, and simple programs ran by accident (backlog recon BL15) | done (M27), Design.md 4.6; native frames and other assemblies' pointers: M28 |
| Calling .NET members from C and C++ | done in MC-1 (section 2, "Managed calls from C and C++ (MC-1)"): `msil_method` on a function declaration makes a stub with one member access, strings, integers, enums and GCHandle handles as conversions, `msil_catch` for listed exceptions; with `dllexport` (Windows triples) a managed call is also exported under its C name, and with `constructor` it runs before `main`; before MC-1 the attribute was unknown and the call an undefined symbol | a `destructor` managed call, an error until M29 (host triples) and P-2 (portable triples); delegates made from C function pointers, refused until P-3; spans and byrefs, structures by value, generic members, field writes, C++ member functions, checked `-S` text and a header generator: the fuller managed calls after Phase 3 |
| .NET objects held in C as references (`T ^`) | done in R-a (section 2, "Real .NET references in C (R-a)"): a `CLI_TYPE` struct names a .NET class, and `T ^` references live in automatic variables and in the parameters and results of `static`, prototyped, non-variadic functions whose address is never taken, with `==`, `!=`, NULL, truth tests, `?:`, the conversion to `System.Object` and C casts that a cast stub checks when the program runs, and pass to managed calls with `ref` and `this-ref`; every other use is a named compile error (T-R1 to T-R24), behind which the backend's backstops (T-RB1 to T-RB12) refuse what other IR brings, and C memory keeps an object only as a ticket, a raw GCHandle number. Before R-a C held objects only as MC-1's GCHandle handles, and `^` was Apple's block pointer, refused without `-fblocks` | C++: R-a2, before P-2; external, exported and cross-file functions, function pointers, callbacks from .NET and perhaps globals: R-b; references across exception handlers and `setjmp`: EH-1 and EH-2; value types (`DateTime d`, `DateTime ^r`): after references VT-1 to VT-9 |
| Atomics (`_Atomic`, `__atomic_*`, `__sync_*`) | error (only fences work): every atomic operation becomes a call of a function of libatomic's interface (`__atomic_load_4`, ...; since M25's lock-free cap of 8 bytes a 16-byte one is the generic `__atomic_load`, `__atomic_store`, ...), which `-S`, llc and `msil-ld --lto-emit-asm` report as `runtime helper '<name>' is an atomic operation that only msil-ld links` (until M25 `runtime helper '<name>' is not available for MSIL yet (phase 3)`). In a CIL object it is an undefined symbol, and since M24 `msil-ld` binds it natively only on the Linux triples, to `libatomic.so.1` when the link names it (`-latomic`, as a native build does; else `undefined symbol: <name>` with `>>> an atomic operation: link with -latomic, as a native build does`), never on the Windows triples (`>>> an atomic operation (libatomic's interface)`); the helper archive defines no `__atomic_*` function (compiler-rt's `atomic.c` stays out of it, R4/R5), and `__sync_*` names are compiler-runtime helpers, which never bind natively | M30 (the native lock path) |
| Global destructors, `atexit` | error, also a destructor table (`.fini_array*`, `.CRT$XT*`) since M20 (`global destructors are not supported yet: <s> in <file>`). `atexit` binds to no native library: glibc defines it only in machine code (`symbol 'atexit' is defined only in native object code (.../libc_nonshared.a(atexit.oS)); MSIL cannot link machine code`), with a glibc sysroot that has `libc_nonshared.a`; with the E7 sysroot, whose `libc.so` script names no `libc_nonshared.a`, and on the Windows triples, whose UCRT does not export it, the link stops with `undefined symbol: atexit` (the matrix rows `p6-dtors`, `fini-array`, `crt-xt` and `atexit-order` pin these errors) | phase 3 (Design.md 4.1), which intercepts `atexit` |
| `long double` | is `double` (8 bytes, 53-bit mantissa) on every MSIL triple, not an error. Differs from native on x86_64 Linux (glibc and musl) and x86_64 MinGW (`x86_64-w64-windows-gnu`), where it is the 80-bit x87 format in 16 bytes, and on aarch64 Linux, where it is IEEE binary128 in 16 bytes; matches native on windows-msvc (x86_64 and aarch64) and `aarch64-w64-windows-gnu`. Where it differs, the helper archive `clang_rt.builtins` forwards since M25 the native `long double` functions that have a `double` counterpart (`sqrtl`, `expl`, `powl`, `strtold`, `nexttoward`, ...: 170 of `msil-ld`'s 174 names) to that counterpart, and a native binding of one of the others (`fromfpl`, `fromfpxl`, `ufromfpl`, `ufromfpxl` and every `_Float64x` and `_Float128` function), or of any of them in a link without the archive, is the permanent link error `native function '<name>' (<module>) takes or returns a native 'long double', which is not supported for MSIL; the helper archive clang_rt.builtins forwards the 'long double' functions that have a 'double' counterpart` (section 2, "Native libraries and P/Invokes" and "The helper archive (M25)"; in M15-M24 every name was `... takes or returns a value that a P/Invoke cannot pass natively yet (phase 3)`); windows-msvc and `aarch64-w64-windows-gnu` bind them. Since M26 clang's format checker reports an `L` length modifier before a floating conversion of a literal `printf` format as a warning and of a `scanf` format as an error, since FX-5 only where the C library reads `%L` as another `long double` than MSIL's: on the Linux triples (until FX-5 also on x86_64 MinGW, whose C runtimes `msvcrt.dll` and the UCRT read `%L` as an 8-byte `double`, so those reports were false). Since FX-5 clang also reports there each `long double` argument of a `printf`-family call whose format is not a string literal (a warning) and each `long double *` argument of such a `scanf`-family call (an error), in system headers too, and checks the calls of glibc's `_FORTIFY_SOURCE` wrappers without a format attribute (its overloads for clang, and before glibc 2.40 `__printf_chk` and `__fprintf_chk`) with the C library's own declarations (section 2, M26 and "`%L` in formats built at run time: clang's check of `long double` arguments (FX-5)"). c-testsuite's `00204`, which prints `%Lf`, is excluded on linux-gnu (section 1). **Known gap** on the Linux triples: what FX-5's check cannot see, in which `printf` reads, and `scanf` stores, a 16-byte native `long double` where MSIL passed or owns 8 bytes, without a diagnostic: a `long double` handed on in a `va_list`, wide-character formats, calls through pointers or other expressions without a format attribute, calls that clang does not check as format calls (the C library's functions under `-fno-builtin` or `-ffreestanding`, declarations without a prototype), a `long double *` converted to another pointer type, another argument that holds a `long double` or points to memory meant for one (a structure or union that starts with one, a `_Complex long double`, a `char` buffer, a block of its size), and on aarch64 `strfmon` with `%Ln` or `%Li`; and on x86_64 MinGW, since FX-5, a `%L` passed to a native library's format function that reads it as a 16-byte `long double` (one built by MinGW's own compilers). These are silent with the user's OK until a native-width `long double` or FX-3 is in on each Linux triple (on x86_64 MinGW, where neither ends it, until FX-6, the small step right after EH-0), at the latest until 2027-01-16, when the orchestrator stops and asks the user (section 2, item 7 of 'Silent states with the user's OK'; plan section 12's rows 'Silent states with the user's OK: the end moved to 2027-01-16' and 'MinGW's `%L` case until FX-6', 2026-12-14). The check also reports a few correct calls; passing a `double` and dropping the `L` avoids every report | permanent (Design.md 3; section 6, item 14); native `long double` functions: forwarded in M25, the others permanent errors; `%L` in formats built at run time: FX-5's check (done), then a native-width `long double` (a later feature) or FX-3 (parked) |
| The compiler-rt helpers: conversions between `_Float16` and `__int128` and from `__int128` to `__bf16` (helpers `__extendhfsf2`, `__truncsfhf2`, `__truncsfbf2`), `_Float16`/`__bf16` arithmetic and the rounding conversions from `float` and `double` to `__bf16` (`__truncsfbf2`, `__truncdfbf2`), C `_Complex` multiplication and division, `__builtin_powi` | done in M25: the helper archive `clang_rt.builtins` defines them (compiler-rt's `GENERIC_SOURCES` and `BF16_SOURCES` less the `*ti*`, fp128, x87, hosted and atomic sources), and `msil-ld` links the members that a program calls into its output, through CIL objects and LTO (section 2, "The helper archive (M25)"). `-S` and llc link no archive, so there a call of such a helper is `runtime helper '<name>' needs the helper archive clang_rt.builtins, which only msil-ld links` (until M25 `runtime helper '<name>' is not available for MSIL yet (phase 3)`, and for the `_Complex` helpers `undefined function '__muldc3' is not defined in this module and is not a Phase-1 import ...`); `msil-ld --lto-emit-asm` gives that text only for a helper call that code generation creates after LTO, and a helper that the program calls itself (`__muldc3`) stops it at the archive's member, `<archive>(<member>): --lto-emit-asm cannot link CIL objects; link without --lto-emit-asm`, or, without the archive, at the undefined-symbol report below. `_Float16 _Complex` products and quotients that clang does not promote to `float` (on the aarch64 triples, or with `-fexcess-precision=16`) call `__mulhc3` and `__divhc3`, which no archive defines, so such a program fails to link. In a link without the archive (`-nostdlib`, `-nodefaultlibs`, an archive not built) a helper is `undefined symbol: <name>` with `>>> a compiler runtime helper: link the toolchain's helper archive clang_rt.builtins`, and one that the archive leaves out the same with `>>> a compiler runtime helper that the toolchain's helper archive clang_rt.builtins does not define`; none binds to a native library (since M24, the `_Complex` helpers since M25; before, a link for a Linux triple that included `libgcc_s.so.1` bound them there). `__int128` division, the plain conversions and those from `__bf16` to `__int128` are inline since M12, the strict (constrained) conversions between floating point and `__int128` since M24 (they named `__fixdfti`, `__floattidf`, ... until then), and `__bf16` parameters, results and the extension to `float` need no helper since M24 (section 2) | done (M25) |
| `__float128` and `x86_fp80`; changing the rounding mode with `__builtin_set_flt_rounds` (`llvm.set.rounding`); LLVM IR's `llvm.get.fpenv`, `llvm.set.fpenv`, `llvm.get.fpmode` and `llvm.set.fpmode` | error (CIL has neither type, rounds to nearest and has no FP exceptions): `floating-point type '<type>' is not supported for MSIL` (where clang accepts `__float128`, and for `x86_fp80` in LLVM IR), `changing the floating-point rounding mode is not supported for MSIL` and `floating-point environment access ('<intrinsic>') is not supported for MSIL` | |
| The C library's floating-point environment on the host triples: `fesetround`, `fegetround`, `feclearexcept`, `fetestexcept` and the rest of `<fenv.h>`, also with `#pragma STDC FENV_ACCESS ON`, `-frounding-math`, `-ffp-model=strict` or `-ffp-exception-behavior=strict` | no diagnostic: the functions bind natively and set or read the thread's own mode and flags, but CIL has one rounding mode and no FP exceptions, so clang's constrained operations compile as plain ones (plan section 12's row 'M5.a extended (constrained floating point and rounding mode)', 2026-10-13, Claude's decision), and the pragma and the options are accepted silently, unlike on `msil64-unknown-dotnet`, where clang says they are ignored. Above `-O0` the compiler moves and folds arithmetic across the calls (Claude's runs, 2026-11-25: at `-O2` on x86_64 Linux 11 of 16 small cases wrong, native clang none, and the 3 tried on Windows wrong); at `-O0` the arithmetic follows the thread's mode on x64, but .NET's JIT may round a division of two constants to nearest; `FLT_ROUNDS` is always 1; on Linux .NET's JIT sets the `inexact` flag when it compiles a function. Until 2026-11-26 this row said `error` for these, which was wrong: there was no error. **Known gap**: silent until a step makes the compiler keep the arithmetic in order against these calls, as far as .NET allows (the user's answer "(b) Make it right" (2026-11-26) to Claude's question on rounding modes; plan section 12's row 'Rounding modes and the floating-point environment kept in order (user, 2026-11-26)'); that step has no text or place yet; until the small step right after EH-0, which adds a warning that only reports (the compiled code unchanged) when a program uses the pragma or these options, the state is silent with the user's OK ("(a) Warn after EH-0", 2026-11-26), and on 2027-01-16 Claude stops and asks the user about whatever is still silent (plan section 12's row 'Silent states with the user's OK: the end moved to 2027-01-16', 2026-12-14). A mode can also reach code that runs in the normal mode, outside the pragma too: on the Linux triples .NET's background compiler, started again by the program's thread while a mode is set, takes that mode, and the functions it then optimizes keep constant arithmetic rounded in it, and threads that .NET starts then keep the mode (Claude's study, 2026-11-26: Linux .NET 8 and 10, x86_64, glibc); on every host triple a function that .NET first compiles while a mode is set keeps constants rounded in it until .NET compiles it again (Claude's reading). Silent with the user's OK ("(a) Warn from FX-6", 2026-12-23) until FX-6's warning, which also fires at each call of `fesetround`, `fesetenv`, `feupdateenv` and `fesetmode` (on the Windows triples also `_controlfp`, `_controlfp_s`, `_control87` and `__control87_2`), at the latest until 2027-01-16; what that warning misses (modes that native code sets, calls through a pointer from `dlsym` or `GetProcAddress`) stays silent with the same OK, at the latest until 2027-01-16 (plan section 12's row 'Rounding modes: .NET's compiles take the program's mode') | the step of the user's answer, not yet designed or placed: the compiler keeps the order; constants that .NET's JIT folds and .NET's `inexact` flag stay wrong, so a warning stays for them |
| Inline and module-level assembly, other than empty `asm` statements with or without operands (section 2; in LLVM IR since M22 also templates of nothing but `/* */` comments): instructions, outputs not tied to an input, condition-flag outputs (`"=@cc<cond>"`, `"+@cc<cond>"`, tied or not), an output in memory tied to an input of another floating-point type, `asm goto`, Microsoft `__asm`, file-scope `asm` | error: clang's `inline assembly is not supported for the MSIL target '...'` (`Microsoft-style inline assembly ...`, `file-scope assembly ...`), llc's `inline assembly is not supported for MSIL` | never (Design.md 3) |
| A section that MSIL cannot lay out: a destructor table (`.fini_array*`, `.CRT$XT*`), `.ctors`/`.dtors`, `.preinit_array*` (Linux triples), another `.CRT$X*` section (`.CRT$XI*`, `.CRT$XL*`, `.CRT$XP*`, ...), thread-local data (`.tdata`, `.tbss`); a constructor-table entry that is not a function address; `__start_`/`__stop_` on the Windows triples | error: `global destructors are not supported yet: <s> in <file>`, `section '<name>' in <file> is not supported` (`.preinit_array` too, which ld.so runs before every `.init_array` entry; `--gc-sections` keeps such segments for the report), `thread-local storage is not supported yet: <s> in <file>`, `constructor table entry at <section>+<off> in <file> is not a function address` (in `-S` and llc text `<file>` is the source file; since M21 a null entry of a `.CRT$XC*` table on the Windows triples is skipped instead, as the MSVC CRT's `_initterm` skips it, while a null `.init_array` entry stays the error). Every other section on a variable (`__attribute__((section(...)))`, `__declspec(allocate(...))`) is laid out since M20, in `-S` and llc text as in `msil-ld`'s image, and constructors registered in `.init_array` or `.CRT$XC*` run (section 2). On the Windows triples `__start_X` stays undefined, as with link.exe and lld-link, and in `-S` text it is D26's external-variable error. In M12-M19 `-S` and llc rejected every section on a variable, `global variable @<name> in section "<section>" is not supported for MSIL yet (phase 2 CIL objects)`, and before M12 they dropped it silently, so such a constructor never ran. A section on a function is ignored, and clang's own sectioned globals (`llvm.metadata`) are not affected | destructor tables: phase 3 (Design.md 4.1); `.preinit_array` (its entries run before every `.init_array` entry): a later milestone; `__start_`/`__stop_` on Windows: never (native COFF links do not define them) |
| Aliases other than those of section 2 (an offset into a function, a function-typed alias of a variable, an alias of an ifunc, a `thread_local` alias of a variable that is not thread-local) and ifuncs (from LLVM IR, and from C on `aarch64-pc-windows-msvc-msil` and `aarch64-w64-windows-gnu-msil`, where clang accepts `__attribute__((ifunc(...)))` because it supports ifuncs on Windows on AArch64; on the other MSIL triples clang ignores it with an `unknown attribute` warning) | error: `alias @<name> is not supported for MSIL`, `ifunc @<name> is not supported for MSIL`. A CIL object (M19) keeps every alias of a definition plus a constant offset (offset 0 for a function) as an alias symbol for `msil-ld`; any other alias there is `alias '<name>' must point to a definition plus a constant offset for MSIL` | ifuncs stay errors |
| Function pointers passed to native code (callbacks) | function pointer values are managed; no Phase-1 import takes a callback. In a program that `msil-ld` links, a native function of the callback list (plan 5.10.14 and 5.15.11: 53 names since M24, `qsort`, `bsearch`, `signal`, `pthread_create`, `CreateThread`, `__cxa_atexit`, `FlsAlloc`, ...; section 2) is a link error, `native function '<name>' (<module>) takes a C function pointer; passing C functions to native code is not supported for MSIL yet` (in M15-M23 `...; passing functions to native code needs phase 3 thunks`). **Known gap:** a function address passed to any other native function (a native library's own callback API, a Win32 callback) is not diagnosed and fails at run time, until M28 (the user's decision of 2026-10-29) | M28: native-callable function pointers (P3-B; Design.md 4.5) |
| Native functions called from C through pointers (`GetProcAddress`, `dlsym`) | a call through a function pointer is a managed `calli` (section 2, "C and LLVM IR"), also when the pointer is a native function's address that `GetProcAddress` or `dlsym` returned at run time, so such a call skips the transition into native code that a P/Invoke makes. A short call works (Claude's probe called `FlushProcessWriteBuffers` this way on the .NET Framework 4.8, .NET 8 and .NET 10, 2026-11-16); a long or blocking native function can stall other threads that need a garbage collection (Claude's understanding; untested), and native variadic functions (`printf`) and some structures passed or returned by value get wrong values (Claude's checks, compiled and not run, 2026-11-17 and 2026-11-22). **Known gap**, with the user's pick on calls through native function pointers ("C", 2026-11-23; plan section 12's rows for FX-4): since FX-4 `msil-ld` warns with T-FX4-1, `native function '<name>' (<module>) returns native function pointers; a call through one skips the transition to native code, which is not supported for MSIL yet; declare the function it looks up and call it directly`, for the program's own live references to `GetProcAddress`, `dlsym` and `dlvsym` (calls and taken addresses, on every host triple; the third name is Claude's design), with up to three `>>> referenced by` lines; a warned program links and runs as before, and `-Wl,--fatal-warnings` makes the warning an error (section 2, "Calls through native function pointers: the temporary warning (FX-4)"). Until FX-4's commit these calls were silent with the user's OK (the answer "a", 2026-12-21, to Claude's question whether FX-4 still earns its step). What the warning cannot see (pointers that C gets in other ways, such as from other native functions or from .NET members like `NativeLibrary.GetExport`, and `clang -S` text built with ilasm; the scope is Claude's reading) stays silent until M28, with the user's OK (section 2, item 11 of 'Silent states with the user's OK') | M28: native-callable function pointers, whose dispatch makes such a call `calli unmanaged cdecl` (Design.md 4.5) and removes FX-4's warning; before it, FX-4's warning (done) |
| Structs by value, `__int128`, vectors and `_Float16` in P/Invoke signatures | none of the standalone imports takes one; a natively bound function that does is `native function '<name>' (<module>) takes or returns a value that a P/Invoke cannot pass natively yet (phase 3)` | phase 3 |
| Exports (`-shared`), assembly-to-assembly linking | done in M22 (section 2, "Libraries and assembly-to-assembly linking"), with the known limits listed there; in M14-M21 `msil-ld` reported `-shared is not supported yet`, and in M21 a .NET library that this toolchain built, given as an input, `<path>: linking .NET libraries built by this toolchain is not supported yet` | done (P2-C, M22), Design.md 2.3 |
| BCL intrinsics (`BitOperations`, `Math`, `MathF`, `Vector128`, ...) | none: bit operations, `fabs` and `copysign` use inline expansions, math calls are P/Invokes (D16) | phase 3 codegen switches |
| The codegen switches for newer .NET APIs of Design.md 7.1 (`DisableRuntimeMarshalling`, `Math.FusedMultiplyAdd`, `UnmanagedCallersOnly` thunks, ...) | none exist; Phase-1 output already is what their defaults will give: code that runs on .NET Framework 4.8 and modern .NET alike. Since M21 `msil-ld`'s binder has the optional request strengths they will use (an attribute dropped, or a call substituted by a helper, when the references lack the member; section 2), with no producer yet | phase 3 (P3-A) |
| Architecture-specific intrinsics (`llvm.x86.*`, `llvm.aarch64.*` from `immintrin.h`, `arm_neon.h`) | error naming the intrinsic: `intrinsic '<name>' is not supported for MSIL` (`llvm.x86.sse42.crc32.32.32` from `_mm_crc32_u32`, `llvm.x86.rdtsc` from `__rdtsc`, ...). Intrinsics that clang lowers to generic IR (`_mm_add_ps`, `_mm_popcnt_u32`, ...) still compile | phase 4 SIMD (Design.md 3.2) |
| SVE and SME scalable vector types (`__SVInt32_t`, `svint32_t`, `__SVCount_t`; in IR `<vscale x N x T>`, `target("aarch64.svcount")`, `llvm.vscale`), reachable on the aarch64 MSIL triples with `-march=...+sve` or `__attribute__((target("sve")))` | error naming the type or intrinsic: `scalable vector type '<vscale x 4 x i32>' is not supported for MSIL` | phase 4 SIMD (Design.md 3.2) |
| Debug information (Portable PDB) | `-g` accepted, nothing emitted | phase 4 |
| Darwin and i686 triples | clang: `unknown target triple '<triple>'`, for a Darwin triple also when the command only links; `msil-ld`: `unsupported target triple '<codegen triple>' for MSIL` (stock-clang bitcode of such a triple, or such a `--target=`) | phases 4 and 5 |
| Stack protector (`-fstack-protector*`, `/GS`), control-flow guard, patchable function entries | ignored with a warning (clang-cl's implicit `/GS` is not passed) | |
| The C library on the portable triple `msil64-unknown-dotnet` | since P-1b the freestanding part of LLVM's libc as the shared assembly `c.dll` (section 2, "The managed C library c.dll (P-1b)"); every OS-dependent function (the heap, stdio streams, `exit` and `atexit`, the environment, clocks and `localtime`, threads, `rand`, signals, fenv) is absent: undeclared through the installed headers, and `undefined symbol: <name>` with `>>> a C library function that the C library c.dll (msil64-unknown-dotnet) does not provide` through a program's own prototype. One errno cell for the whole process, so a multi-threaded .NET host that calls `c.dll` races silently (a documented exception to fail-loudly); `-static` is T-P9 and the build tree's `libc.a` T-P11. Until P-1b a portable program was freestanding only (`-nolibc`) | P-2: the OS layer (stdio, `malloc`, `exit`, time) and destructors; P-3: threads, per-thread errno, `rand`, the lock-path atomics and `-static`; fenv: no step plans it |
| `msil32-unknown-dotnet` | `-fsyntax-only`, `-E` and LLVM IR (`-emit-llvm`) only; code generation, the PE writer and `msil-ld` stop at T-P1, `target 'msil32-unknown-dotnet' is not supported yet: only msil64-unknown-dotnet is implemented` | P-4 |
| Basic block sections, late function splitting, basic block address map, static data partitioning (`-fbasic-block-sections=`, `-fsplit-machine-functions`, `-fbasic-block-address-map`, `-fpartition-static-data-sections`) | `-fsplit-machine-functions`, `-fbasic-block-sections=all` and `=list=`, `-fbasic-block-address-map` and `-fpartition-static-data-sections` are a driver error (`unsupported option '...' for target '...'`), because MSIL is not ELF; `-fbasic-block-sections=none` is accepted, and `-fbasic-block-sections=labels` (a deprecated alias) passes the driver as `-fbasic-block-address-map` and ends in the backend's warning `basic block address map is not supported for MSIL; ignored`. Passed to cc1 or llc directly (`-fsplit-machine-functions`, `-mllvm -function-splitting=`, `--basic-block-sections=`, ...), the options are ignored, the address map with that warning: the IL is the same as without them | never: CIL methods have no sections |

### Known gaps of the Phase 2 exit

- **Cross-host image determinism.** The CI's `determinism` job compares the CIL objects and
  archives that the Linux and the Windows runner build from `msil/test/M1`; no linked image is
  compared across hosts, because the Windows runner has no Linux sysroot and the Linux runner no
  Windows import libraries (plan section 10 item 12, its default kept). Images are compared
  within each host: `det` and `det-wsl` (`msil/test/M2/06-det` and the nine exit programs) and
  the CI's `det` leg.
- **CI licences of the exit corpus** (closed in M24). CoreMark comes under the EEMBC licence
  agreement, and each c-testsuite test carries the licence of its scc or tinycc original; at the
  Phase 2 exit `msil-ci.yml` set `MSIL_CORPUS_SKIP: coremark,c-testsuite`, so CI neither
  fetched nor ran them, and c-testsuite ran only for `x86_64-pc-windows-msvc-msil`. Since M24
  the variable is empty (user decision R23), so CI fetches and runs both, and the WSL leg
  `ctest-wsl` runs c-testsuite for the Linux triple on the development host.
- **No `untested` rows.** Every line of `matrix.txt` has a test; the P3 rows pin today's
  diagnostic, and their transcripts are phase 3's.
- **Callbacks into the program from native code** that are not on the callback list (plan
  5.10.14 and 5.15.11) are not diagnosed (the "Function pointers passed to native code" row
  above); the user confirmed on 2026-10-29 that this stays so until M28.
- **Calls from C through native function pointers** (a `GetProcAddress`, `dlsym` or `dlvsym`
  result called from C) skip the transition into native code until M28 (the "Native functions
  called from C through pointers" row above). The user picked a temporary warning for the usual
  case until M28 ("C", 2026-11-23): since FX-4, `msil-ld` warns with T-FX4-1 when the program's
  own live code calls or takes the address of one of the three, and a warned program links and
  runs as before; what the warning cannot see stays silent until M28, with the user's OK (section
  2, item 11 of 'Silent states with the user's OK').
- **The cost of c-testsuite.** Its 150 tests at two levels took about 18 minutes with 8 workers
  on the loaded development host while M23 was built, and 9, 18, 7 and 11 minutes in M23's four
  phase-gate runs, against the plan's estimate of 4 for the `ctest` leg.
- **The time of the phase gate.** Step 16 took 228, 339, 184 and 275 minutes in M23 (about three
  to six hours, depending on the host's load), against Q32's budget of 70-90 minutes; the cuts
  that lose no coverage would save about 10 minutes, so plan section 12's row 'Q32 amended
  (phase-exit gate time)' keeps every leg and records the measured time (GettingStarted.md
  section 7 has the times per leg).

### Limits

- An IL identifier is at most 1023 bytes, because both ilasms reject longer names; a longer C
  name is a compile error.
- A P/Invoke records only the native library's name (M15): a library of your own must be
  where the runtime's loader finds it when the program runs, next to the program or on the
  system's search path, and on another system the same name may be another build of the
  library (a P/Invoke has no symbol version and binds the running library's default one).
- A native data import (M20, plan 5.10.12 as clarified in section 12) passes the library name
  unchanged to `dlopen(<module>, RTLD_LAZY)` (Linux) or `LoadLibraryW` (Windows), so a bare
  name such as `libnative.so` or `native.dll` is found only through the system loader's own
  search: on Linux `LD_LIBRARY_PATH`, the `ld.so` cache (`/etc/ld.so.cache`) and the default
  directories, never the program's directory (glibc's `dlopen` does not look there); on
  Windows the directory of the host executable (`dotnet.exe` under `dotnet exec`, the program
  itself under .NET Framework), the system directories, the current directory and `PATH`.
  This differs from a P/Invoke, which the runtime also probes in the application directory: on
  Linux, and under `dotnet exec` on Windows when the current directory is another, a library of
  your own next to the program serves its functions but not its variables, whose import stops
  the program with `data import '<name>' not found in <module>` (section 2), so put that
  library on the loader's path. The system's C library is always found. The test
  harness does this for the programs that ship test-built libraries: on Linux, locally and in
  WSL, `msil-run.py` puts the directory into which it copies the `--dep` and `--dep-dir` files
  first in `LD_LIBRARY_PATH` (the analogue of the native oracle's `-rpath '$ORIGIN'`).
  Retrying a failed load in the application directory is left to a later milestone.
- One CIL object holds at most the per-type member counts of the runtimes in `<Module>`
  (65,524 methods, P/Invoke stubs included, and 65,534 fields), because the object writer has
  no spill classes (plan 5.8.3; only `msil-ld`'s images spill, 5.9.12): a larger file fails to
  compile with `cannot write CLI metadata: type '<Module>' has <n> methods (limit 65524)`;
  split it into several files. `msil-ld`'s image moves members past the per-type limits into
  spill classes (section 2). Spilling in objects is a phase 4 (conformance) item.
- Object mode classifies a global as zero data by `isNullOrUndef`, which also accepts
  aggregates of zeros and `undef`s, while whole-program output keeps Phase 1's top-level test,
  so such a global (`{ i32 0, i32 undef }`, rare in C, in no program of `msil/test/M1`) lies in
  the zero part of a one-object link's image but in the initialized part of the `-S` text's.
  The program behaves the same.
- The relocation loop of `<Module>::.cctor` (plan 5.9.10) reads and writes 64-bit pointers
  (`ldind.i`, `stind.i`, 8 bytes wide), as every triple of D6 has 64-bit pointers; the 32-bit
  triples of phase 5 revisit it.
- `--gc-sections` (M20) keeps unreferenced data only when it is `used` or `retain`; lies in a
  constructor or destructor table, an unsupported section (which is then reported) or a section
  that a referenced `__start_`/`__stop_` symbol names; lies in the same named section (and
  COMDAT group) of the same object as a live variable, as ld.lld keeps a whole input section;
  or, on the Windows triples, lies in a named section outside a COMDAT group, which link.exe
  and lld-link always keep. So a table delimited by markers, in one section of one file or, on
  the Windows triples, in `<sec>$a`, `<sec>$m` and `<sec>$z` sections of several files, keeps
  the entries that only pointer arithmetic reaches, as a native link does. What ld.lld drops
  goes here too: on the Linux triples, the entries that one file puts in a named section need
  `__attribute__((used))` when nothing references that file's part of the section and no
  `__start_`/`__stop_` symbol names it. Under `-flto`, LTO drops unreferenced entries before
  `msil-ld` marks anything, as native LTO does, so there the entries of such a table need
  `__attribute__((used))` on every triple. An entry of `.init_array` or `.CRT$XC*` that holds no
  function address is an error; a null entry of `.CRT$XC*` is skipped since M21, as the MSVC
  CRT's `_initterm` skips it (in M20 it was the error too), while a null `.init_array` entry
  stays the error, because glibc calls every entry.
- An image bound to the .NET 8 or .NET 10 reference pack (M21) runs only on that .NET and
  later: CoreCLR loads a framework assembly only at the requested version or a newer one, and
  the .NET Framework has none of them (section 5). Give `msil-ld` the .NET Framework 4.8
  reference assemblies, or no references, for one image that runs everywhere.
- ilasm sets the quiet bit of float32 signaling-NaN constants (`ldc.r4`), with both ilasm versions;
  float64 constants are exact. The backend's encoder (M18) keeps the bits (`ldc.r4` of
  0x7FA00000 encodes as `22 00 00 A0 7F`), so the encoder parity check counts such a constant
  as `snan-quiet` rather than as a mismatch. CIL objects (M19) carry the encoder's bytes, and
  `msil-ld`'s images (M20) keep them, so their constants are exact; only an image that ilasm
  assembles from `-S` or `--lto-emit-asm` text has quieted ones, and the object and
  equivalence oracles compare with `--snan=quiet`.
- In `-S` and llc output, a prototype-less imported function whose address is used but which
  is never called directly cannot get a signature and is an error; whether the optimizer turned
  the indirect call into a direct one decides, so such code can fail at `-O0` and compile at
  `-O2`. Declare imports with a prototype (section 12, M9 row). A CIL object (M19) takes such
  an address through `'<msil>FnAddr'` without an error and has no stub for the function, and
  `msil-ld` reports a native binding of it (M20, plan 5.10.13): `the signature of
  prototype-less function '<f>' cannot be derived: its address is used, but it is never called
  directly; declare it with a prototype`.
- Libraries (M22) have the known limits listed in section 2, "Libraries and
  assembly-to-assembly linking": no interposition across assemblies, the order of phase 2 in a
  cycle, one P/Invoke stub (and so one native function address) per assembly, failures of a
  changed library at JIT time, one assembly per name and the name equal to the file stem, and
  no warning for an imported variable whose declared type is larger than its export, because
  link-info record v1 gives undefined data symbols no size.
- On Linux, as for native programs, only the low 8 bits of the exit status survive.

## 4. Verification policy

Design.md 12 asks that "`ilverify` reports no stack-shape errors". ILVerify alone cannot check that:
it stops at the first error of a method and cannot verify any method that contains `calli`. The
user approved this replacement on 2026-10-12 (decision D21, and its refinement in plan section 12,
rows 'D21 and M0.b item (7) refined' and the user confirmation after it). A module passes when all
of these are clean:

1. **MSILStackCheck**, the last machine pass of the backend, always on: it recomputes the stack
   depth before and after every instruction, checks that every branch and join agrees on it and
   that no block falls off the end of a method, and computes the exact `.maxstack`. A violation is
   an internal compiler error, never a module.
2. **jitall** (`msil/utils/msil-jitall.py`): every method is JIT-compiled with
   `RuntimeHelpers.PrepareMethod` on the runtime under test (in WSL for Linux triples), under a
   timeout and a memory cap. `main` does not run; `<Module>::.cctor` does, as it would before
   `main`.
3. **ILVerify** (`dotnet-ilverify` 10.0.12) with the allow-list `msil/utils/ilverify-allowed.txt`:
   `Unverifiable` (localloc, cpblk, initblk), `InitLocals` (`.locals` without `init`), `StackByRef`
   only as `[found Native Int] Expected ByRef on the stack.`, and `UnmanagedPointer`. Every other
   code fails.
4. **PEVerify** (Windows): every message fails except the unverifiable-by-design ones and exactly
   `[found Native Int][expected unmanaged pointer] Unexpected type on the stack.` (the native-int
   addresses passed to `System.Buffer::MemoryCopy`, D15). Two shapes that D12 and D2 always
   produce are notes only when the second pass runs: the RVA image copy in `<Module>::.cctor`
   and, since M20, the read of the relocation table `'<msil>relocs'` there (`Cannot modify an
   imaged based (RVA) static`, at exactly those `ldsflda`s; since M22 also in
   `'<msil>Data'::.cctor`, phase 1 of a library), and a function address used as a
   `native int` (`ldftn`).
5. **A neutralized second pass** (`msil-verify.py`): an allowed construct hides the errors
   behind it, so the assembly is disassembled with ildasm, every allowed construct is replaced
   by something verifiable with the same stack effect (`localloc`, `ldftn` and the `ldsflda` of
   the image and of the relocation table become `native int` zeros; `cpblk`, `initblk`, `ldind`,
   `stind` and `calli` become calls of checking stubs), reassembled, and verified again by
   ILVerify and PEVerify with no allowance but the `MemoryCopy` message.

Phase 3 amends D21 once, by plan 5.17.16 (the user's decision of 2026-10-28 on R11), with three
parts, each entering `msil-verify.py` with the milestone that first emits its shape. Since M27
the first, exception clauses, holds its filter half: the setjmp wrappers' whole-body `.try`
with a `filter` block that ends in `endfilter` and a handler block, left by `leave` or
`leave.s` (M28's thunk filter will have the same shape; M32 adds `fault` clauses). It needs no
allowance: pass 1 accepts no new ILVerify code or PEVerify message, and `ilverify-allowed.txt`
only names the part in a comment. In pass 2 every clause stays as ildasm prints it, `leave.s`
becomes `leave` like every short branch, `endfilter` stays, and no replaced instruction or
pending prefix moves across a block boundary, so a type error inside a protected block is still
found there (`msil/test/harness/verify-eh-filter.test` and `verify-eh-filter-masked.test`). Neither
ILVerify nor PEVerify reported anything for the filter shape. The other two parts, delegate
construction (M28) and `Interlocked` on a `native int` address (M30), come with their
milestones; any other verifier message on backend output is a defect, or a new D21 question
for the user.
MC-1's managed-call stubs (plan 5.20.11 MT2) need no part of their own: their `.try` and
filter are the M27 shape, and their handle dereference (`GCHandle::FromIntPtr`, `box`,
`unbox`, `get_Target`, then `castclass`, `unbox.any` or `unbox`) is verifiable, so the stubs
pass both passes with the existing allow-list, and a new verifier class in a stub is a defect.
R-a's references need no part either (plan 5.21.11): `object` locals, arguments and results,
`ldnull`, `ceq`, the branches on objects, select triangles and the `castclass` of the stubs pass
both passes with the existing allow-list, which `msil/test/harness/verify-object-locals.test`
pins for the shapes that no earlier measurement covered (section 2, "Real .NET references in C
(R-a)"); `.locals` stay without `init`, because R-a's code writes every `object` local before
it reads it (section 5 says why that matters).

Stack *types* are checked only by the verifiers (the JIT accepts most type errors silently), and
mixing of `native int` and `int64` only by PEVerify, so that check runs on Windows. Every gate
passes `--param msil_require_verify=1`, which makes a missing ILVerify, ildasm, jitall, PEVerify
(Windows), ilasm or runtime an error instead of a skipped step (D38), since M16 also a missing
`mdcanon`, and since M17 a missing `llvm-cil-dump`, the two canonical-listing tools of section 2
(also when an empty `--param msil_mdcanon=` or `msil_cil_dump=` switched one off). On top of
verification, every program runs and its transcript is compared with the native build's, under
Tier-0 and fully optimizing JIT. Since M20 the images that `msil-ld` writes are verified the
same way, and with `--param msil_equiv=1` (since M23 `net8` and `refs-net48`; before, the `obj`
legs) `msil-verify.py --md-baseline` adds
oracle O6: the metadata messages of PEVerify `/md` for the image that runs, with each token
replaced by the row it names, must be among those for ilasm's image of the same file's `-S`
text (on Linux, which has no PEVerify, the check is skipped with a note). Since M21 two tests
skip O6 by a `skip O6` line of `msil/utils/equiv-allowed.txt` (section 2, "CIL object links
and the image"); O6 runs with O3, for `%{msil_c}` and `%{msil_ll}` only, so the `%{msil_prog}`
programs of `msil/test/M3/03-helpers/` need no such line (those that call helper-archive
functions skip only O4; section 2, "The helper archive (M25)"). An image bound to the
.NET 8 or 10 reference pack is verified by ILVerify against that pack with PEVerify left out,
because PEVerify cannot load such an image
(`msil-verify.py --skip-peverify "bound to .NET <n> references"` prints `PEVerify skipped:
<reason>`, and O6 is skipped with it); this happens only in the `refs-net8` and `refs-net10`
legs (and in a lit run whose `msil_references` path names such a pack, which lit treats as
that pack), and in the `05-refs` tests that bind to those packs, and the same programs pass
PEVerify in every other leg. Since M22 a program that links libraries is verified with them
(`msil-verify.py --dep-dir <dir>`: ILVerify references and copies next to the program for
PEVerify), and each library is verified too, with both passes (`--also-verify-deps`).

### The oracles (plan 5.12.6)

Verification checks that an image is well-formed; the oracles check that it means what the C
program means. D21's verification is oracle O5; the others compare with a native build or with
what ilasm makes of the compiler's own text:

| Oracle | What it compares | Where it runs (since M23) |
|---|---|---|
| O1 | the program's transcript (stdout and exit status) against the native build of the same sources: on Windows clang with lld-link and the compiler-rt builtins, for the Linux triple the E7 oracle (built on Windows, run in WSL), on the Linux CI job the system's clang and linker; since M24 the tests of a hosted directory (`msil/test/M3`) use the hosted oracles instead, the DLL C runtime on Windows and E7h (glibc's own start files) for the Linux triple; since M25 E7h also links native compiler-rt's builtins (`msil_linux_rtlib`), so a test that calls a helper of the helper archive compares with compiler-rt's results on both hosts. A test may replace O1 for one OS by a hand-written expected file only under `%{msil_expected_rule}` (none does yet) | every composite (`%{msil_c}`, `%{msil_ll}`, `%{msil_prog}`) in every leg with `msil_native_oracle=required`, and `update-expected.py --check` (`expected`, `expected-linux`) |
| O2 | `msil-ld`'s image through ildasm, ilasm and ildasm again: the two listings equal, and the reassembled image runs (Design.md 5.5) | `roundtrip` (`11-programs`, `07-equiv` and a library under `obj`), `asm-oracle` for the `-S` route |
| O3 | the canonical listing of a one-object link with `--no-gc-sections` against ilasm's image of the same file's `-S` (or llc) text, with the allowances of `msil/utils/equiv-allowed.txt` | `%{msil_c}` and `%{msil_ll}` under `obj` with `msil_equiv=1`: `net8`, `wsl-net10`, `refs-net48` (with `scopes`) |
| O4 | the canonical listing of an LTO image with `--no-gc-sections` against ilasm's image of the same link's `--lto-emit-asm` text | `%{msil_prog}` under `lto` with `msil_equiv=1`: `lto`, `programs-lto`, `programs-lto-wsl` (not `lto-wsl`, whose paths `lto` covers for the Windows triple and the Linux CI job's `lto` for the Linux triple) |
| O5 | D21: MSILStackCheck, jitall, ILVerify with its allow-list and PEVerify, on the image and a neutralized copy | every composite, on every runtime of `msil_also_run` for jitall |
| O6 | the PEVerify `/md` messages of the image that runs, each a subset of those of ilasm's image (Windows only) | with O3 |
| object oracle | the canonical listing of a CIL object against ilasm's object of its object-form text, record included | `obj-text`, `llvm/test/CodeGen/MSIL/object-form-text.ll` |

`equiv-allowed.txt` lists every allowance with its reason and every test whose difference no
allowance removes (`skip` lines, msil/test/README.md); a skipped test runs every other check.

## 5. Runtime differences

What differs between the runtimes that Phases 1 and 2 target, and how the backend and `msil-ld`
deal with it:

| Behaviour | .NET 8 | .NET 10 | .NET Framework 4.8 | Backend and `msil-ld` |
|---|---|---|---|---|
| `conv.r.un` of a 64-bit value | rounds twice | correct | rounds twice | never emitted for 64-bit sources; unsigned 64-bit to FP uses a branch-free sequence of signed conversions (D17) |
| `conv.r4` of an int64 that the JIT constant-folds | correct | correct | folded as `(float)(double)x`, rounds twice | the value is first rounded to odd at bit 11, so both paths give the correctly rounded float |
| Floating point to integer out of range (C undefined behaviour) | x86 "indefinite" value | saturates | indefinite | programs must not depend on it; `llvm.fptosi.sat`/`fptoui.sat` are lowered explicitly |
| Alignment of a constant-size `localloc` of 32 bytes or less | only 8 for 16 and 32 bytes in Tier-0 code, and for 8 bytes in optimized code | same as .NET 8 | only 8 for 8 to 32 bytes | frames assume 8 and realign when an object needs more, over-allocating `MaxAlign - 8` bytes (D13) |
| `localloc` zeroed under `.locals init` | yes | yes | no | `.locals` is never `init`; C does not expect zeroed frames |
| Two `ldftn` of one function in different methods | equal | equal | can differ (precode vs. compiled code) | one address field per function, set once in `<Module>::.cctor` (M9) |
| Overlapping constant-size `cpblk` | not what `memmove` gives | same as .NET 8 | a third result | `cpblk` only for `memcpy`, where overlap is undefined; `memmove` uses `Buffer.MemoryCopy` |
| Inconsistent stack depth at a join | accepted | the JIT hung and grew past 40 GB | not measured | MSILStackCheck rejects such code at compile time |
| `Math.Min(-0.0, +0.0)` | -0.0 | -0.0 | +0.0 | `Math.Min`/`Max` are not used; min/max are compares and selects (D16) |
| Main-thread stack on Windows | 1.5 MB (the reserve of `dotnet.exe`) | same | 4 MB (the default of ilasm's 64-bit `.exe`, `ilasm -stack=` sets another, and of `msil-ld`'s images) | see below |
| `errno` read after the runtime's own native code ran (a `Console.WriteLine`, say) | 0 | 0 | the value the program set | read `errno` right after the call that set it; across assemblies it is shared like every other C library state (M22) |
| An image that references `System.Runtime` and its siblings at 8.0.0.0 (`msil-ld` with the .NET 8 pack, M21) | runs | runs | `System.IO.FileNotFoundException` for `System.Runtime` 8.0.0.0 at start-up | without references, or with the .NET Framework 4.8 reference assemblies, the image references only `mscorlib` 4.0.0.0, which all three load (the runtimes' `mscorlib` facades forward each Phase 1 type in one hop) |
| The same at 10.0.0.0 (the .NET 10 pack) | `System.MissingMethodException` (`Entry point not found in assembly`) at start-up: CoreCLR loads only the requested version or a newer one | runs | `System.IO.FileNotFoundException` | as above |
| How an executable starts | `dotnet <name>.dll` (or `.exe`) with `<name>.runtimeconfig.json`; the SDK adds a native apphost `<name>.exe` | same | `<name>.exe` directly, no configuration file | `msil-ld` writes an EXE image under any name and no runtimeconfig or apphost; since M23 it warns when a `.exe` is bound to .NET's core library or to `netstandard` 2.1 or later, which the .NET Framework cannot start (section 2, "Reference assemblies and the base class library") |
| A program run with an older build of a library than the one it was linked against (a lower `--assembly-version`; M22) | `System.IO.FileNotFoundException` | same | runs (no strong name, so the version is not checked) | the AssemblyRef carries the library's exact version and no public key token (a token would make the .NET Framework refuse the unsigned library; recon exports-multiasm 3), so a newer build of the library serves an older program everywhere |
| When a library's module initializers run (M22) | when the first method that refers to the library is JIT-compiled | same | same (also ReadyToRun) | the program's own `<Module>::.cctor` names every linked library with `ldtoken`, so all of them initialize before `main` |
| The cost of a `longjmp` (M27: a first-chance `ExternalException`, a filter and a `leave`; per round trip, sjlj recon 6.3) | about 26 us on Windows, 44 us on Linux | about 6.6 us on Windows, 8.5 us on Linux | about 27 us | none: the design accepts it (R8); a call that may `longjmp` but does not costs 1-3 ns (5-8 ns on the Framework) for its wrapper; natively a round trip costs about 65 ns with glibc and 2 us with the UCRT |
| A managed exception thrown through native frames (a `longjmp` out of a C function that native code called, such as a `qsort` comparator) | caught on Windows; on Linux the process aborts (SIGABRT, status 134) | same as .NET 8 | caught | before M28 only the undiagnosed callback gap (section 3) puts native frames there; from M28 the Linux thunks fail fast with a message instead (R8) |
| A scalar passed where a method takes a struct (an integer for a value type that is not an enum; MC-1, recon `portable-mc1.md` 3.6) | `System.InvalidProgramException` | same as .NET 8 | accepted silently, with a wrong value (two `int32`s for `DateTime::op_Equality` give `True`) | a managed call passes an integer only for an enum of that width: with `--reference` `msil-ld` checks it against the TypeDef (T-M7, T-M16), and without references any value type but `GCHandle` is T-M8; the stubs of `-S`, llc and `--lto-emit-asm` text test it when they run and throw `System.InvalidProgramException` with T-M7's text |
| An `object` local that a method reads before it writes it, with `.locals` without `init` (2026-11-21: 20,000 calls right after a method that leaves objects in its own locals; R-a's harness experiment, with a `localloc` frame, and review round 1, the same method without one) | null, also with `DOTNET_TieredCompilation=0` | null under tiered compilation; with `DOTNET_TieredCompilation=0` not null in 19,999 calls with the `localloc` frame (the second of two such locals) and in all 20,000 without it (.NET 11 the same) | null | R-a's code never reads an `object` local before writing it: every reference declaration stores NULL, the jumps that would skip that store are refused, the stubs and instruction selection write their locals first, and an undefined reference, which valid C reaches, is `ldnull` at every level (section 2, "Real .NET references in C (R-a)"); only locals that a method never writes were measured null on every runtime (plan 5.21.11's measurement of 2026-11-19, `zinit.il`) |

- **Deep recursion.** `dotnet x.dll` on Windows runs `main` on the host's main thread, whose
  stack is 1.5 MB, while native Linux programs get 8 MB by default (`ulimit -s`, which the Linux
  `dotnet` host's main thread also uses), and a CIL frame (the `localloc` frame plus the JIT's own
  frame) is larger than the native one, at `-O0` especially: about 19,000 frames of an
  `-O0`-shaped recursion fill the .NET 8 main thread on Windows (plan M9.d, review experiment
  `recon/artifacts/review-cil/deep.il`). A stack overflow terminates the .NET process and cannot be
  caught, so a program that recurses deeply natively may fail under .NET.
- **Traps and undefined behaviour** surface as .NET exceptions where native code gets a signal: a
  trap is an unhandled `System.NullReferenceException`, integer division by zero a
  `System.DivideByZeroException`. On Windows an unhandled exception exits with `0xE0434352`.
- **First-chance exceptions.** Every `longjmp` (M27) throws and catches a CLR exception, so a
  debugger that stops on first-chance exceptions stops at each one, and an
  `AppDomain.FirstChanceException` handler of a host sees each one; the exception is a
  `System.Runtime.InteropServices.ExternalException` whose `HResult` is the low 32 bits of the
  target frame's status-block address, thrown by `__msil_sjlj_throw`.
- **Tiered compilation.** Short programs run almost entirely as Tier-0 code, which is why the
  gate repeats the suite with `DOTNET_TieredCompilation=0` (since M23 through `msil_also_run`,
  on the image already verified); no difference in results is known.
- **The Phase 2 exit found no new difference.** The nine exit programs and the link-semantics
  matrix print the same transcripts on .NET 8, .NET 10 and the .NET Framework 4.8 for
  windows-msvc and on WSL .NET 10 and .NET 8 for linux-gnu (c-testsuite runs on .NET 8), and
  the exit programs print the same on both triples, so none of them needs a per-OS or
  per-runtime expected file. TweetNaCl, whose
  `u32` is `unsigned long` (32 bits on windows-msvc, 64 on linux-gnu), matches on both, as its
  native builds do.

## 6. Design.md updates

The 14 Design.md updates this section proposed were applied to [Design.md](Design.md) on
2026-10-21, with the user's approval, together with the Phase 2 plan, the Phase 2 decisions
(recon `p2/decision-brief.md` section 3) and the consistency fixes of recon `p2/backlog.md`
section 7. Item 4 was amended: a `DllImport` names the library as a native link records it (the
ELF `DT_SONAME`, the exact Windows DLL file name), always `ExactSpelling` and `CDecl`, never a bare
name and never `libc` (Design.md 5.3). Where each item went, for the references above:

| Items | Design.md |
|---|---|
| 1, 2, 3, 4, 8, 13 | the "As built (Phase 1)" note at the end of section 12; item 4 also 5.3, item 8 also 4.5 |
| 5, 10, 11, 14 | section 3 (predefines, inline assembly, triple table, `long double`) |
| 6 | 4.2 |
| 7 | section 10, risk 9 |
| 9 | 2.3 |
| 12 | 5.5 |

### Phase 2 as-built items (15-23)

Items 15-22 were proposed here where Phase 2 as built differed from Design.md. Item 15
(two-phase initialization) was applied on 2026-10-27. Items 16-22 and a new item 23 (the
data-import helper of `msil-ld`) were applied to [Design.md](Design.md) on 2026-10-28, with the
user's approval, together with the Phase 3 plan and the Phase 3 decisions (recon
`p3/decision-brief.md`); items 16, 19 and 21 were amended as recon `p3/backlog-p3.md` section 3
says. Where each item went:

| Items | Design.md |
|---|---|
| 15 | 4.1, 5.4 |
| 16 | the "As built (Phase 2)" note after the section 11 table |
| 17, 18 | 5.1 |
| 19 | 5.2, step 1 |
| 20 | 4.1 |
| 21 | section 8 |
| 22 | 5.4 |
| 23 | 5.2, step 2.3, and the 7.1 table |

M25 proposes no Design.md item: what it built is what Design.md already says, in section 3
(`__ELF__` on the Linux triples, no lock-free atomics wider than 8 bytes, and the helper
archive's forwarders of the native `long double` functions), in 5.2, step 1, and in section 8
(the helper archive `clang_rt.builtins`, compiler-rt's builtins as CIL objects per triple).

M26 proposed one item, 24, for 4.7 ("Calling native variadic functions"), where what it built
goes beyond what Design.md says: a variadic declaration with an explicit import
(`import_module`) is called with fixed arity like a function of the built-in list, because
`msil-ld` never renames an explicit import's entry; a structure passed by value to a
fixed-arity native is a compile-time error on every triple, as a floating-point value is on
SysV; and on windows-msvc the module initializer ORs the native C runtime's default bits into the
UCRT's stdio options words (`__local_stdio_printf_options`, `__local_stdio_scanf_options`) when the
program defines them, before its constructors run, as the native start-up does, honouring the
`legacy_stdio_float_rounding` and `iso_stdio_wide_specifiers` opt-outs (section 2, M26). It
was applied to [Design.md](Design.md) 4.7 (items 1 and 2 of "Calling native variadic
functions") on 2026-11-02, with the user's approval.

M27 proposes no Design.md item: what it built is what Design.md 4.6 says (wrappers with an IL
exception filter, `ExternalException` with the status block in `HResult`, the 16-byte
`jmp_buf` prefix, no shared exception type, no native binding of the family, `longjmp` through
native frames on Windows only, and every `longjmp` a first-chance exception), with the details
in plan 5.15.4 and section 2, "setjmp and longjmp (M27)".

MC-1 proposed three items, applied to [Design.md](Design.md) with MC-1's commit,
with the user's approval (chat, 2026-11-16). Item 25, for 5.2 (steps 2.2 and 3): a reference
assembly also binds the member and the types that each managed-call declaration names, any public
member or type and not only the BCL types and members that the generated code needs, by name and
full signature, and `msil-ld` checks each declaration against them. It is the user's pick on the
review page (item mc1-d10, 2026-11-04), "Add a row at MC-1's commit limiting the rule to
compiler-chosen members, and update Design.md 5.2", in the words of MC-1's leftover audit with
Claude's correction of the check list. Item 26, for 2.3 ("Pointer vs integer"): no register,
local, parameter or result of the program's methods is `int64`, and an `int64` is on the stack
only inside a few short instruction sequences, such as those that 2.3 lists. Item 27, for 7.1
("Assembly references"): the rule for links without references and for `-S` output holds for the
members the compiler chooses; the member of a managed-call declaration and the types it names are
the program's choice, and when `msil-ld` writes an assembly it binds them from the references, or
without references only from the built-in table. Items 26 and 27 are Claude's corrections to match
the built code. MC-1's other Design.md edit, section 1's sentence that a first stage of the
managed calls ships during phase 3 while the fuller managed calls and inline IL stay after it, is
one of the decision brief's Design.md edits DM-1 to DM-17, which the user approved together in one
click (question box, 2026-11-01, Q12: "Approve all"); it was applied with the plan (plan 5.20.12
item 8), and the rules of what it built are plan 5.20's and section 2, "Managed calls from C and
C++ (MC-1)".

FX-2 proposes no Design.md item: Design.md names `initblk` among the IL instructions it needs
(7.1) and sets no limit on the length of a fill, and the only `int64` that the guard and the loop
put on the stack is a constant outside the `int32` range, `ldc.i8` then `conv.i`, a sequence
that 2.3 already lists. The rule is D15 as plan section 12's row 'D15 amended (FX-2)' amends it,
and section 2, "The fix steps and the temporary warning after R-a (FX-1 to FX-4)", describes
what FX-2 built.

FX-1's Design.md edit replaced item 22's limit in 5.4 with the fix: a library whose
`'<msil>Data'` fields spill into further classes runs the first phase inside its module
initializer, which reads a `'<msil>Data'` field before its other work (after the guard on the
portable triples), so a second thread that first uses the library at the same time waits for
the module initializer instead of reading a spilled field before the first phase stored it.
It was applied to [Design.md](Design.md) with FX-1's plan commit on 2026-11-23, with the user's
approval of the exact text ("(a) Apply as shown", chat, 2026-11-23; plan section 12's row
'Design.md edit (FX-1), as approved'). Item 22 was the one item of 16-23 that the user's pick
on the review page (2026-11-04, item prov-3) did not approve as applied; section 2, "The fix
steps and the temporary warning after R-a (FX-1 to FX-4)", describes what FX-1 built.

FX-5's Design.md edit replaced 4.7's `long double` bullet, which FX-3's plan commit had made
describe FX-3's wrappers (which the tree does not have while FX-3 is parked), with one that
describes FX-5's check: on the Linux triples clang reports an `L` in a `printf`- or
`scanf`-family format, also where glibc's `_FORTIFY_SOURCE` wrappers stand in for the C
library's functions, and, when the format is not a string literal, a `long double` argument
(to `scanf`, a `long double *`); a `long double` that reaches the C library in a `va_list`,
through a function pointer without a format attribute or with a wide-character format is not
seen; and x86_64 MinGW's C runtimes read `L` as a `double`, so clang reports nothing there. It
was applied to [Design.md](Design.md) with FX-5's plan commit on 2026-11-26, with the user's
approval of the exact text ("(a) Apply as shown", chat, 2026-11-26; plan section 12's row
'Design.md edit (FX-5), as approved'); section 2, "The fix steps and the temporary warning
after R-a (FX-1 to FX-4)", describes what FX-5 built.

FX-4 proposes no Design.md item: Design.md 4.5 describes M28's end state, in which an indirect
call through a pointer that the assembly's table of its own functions does not hold uses
`calli unmanaged cdecl` and the address of a native function is its native entry point, and
FX-4 leaves it as it is: its warning is a temporary diagnostic of `msil-ld` until M28 (plan
section 12's row 'Calls through native function pointers until M28'), and it changes no output.
Section 2, "The fix steps and the temporary warning after R-a (FX-1 to FX-4)", describes what
FX-4 built.
