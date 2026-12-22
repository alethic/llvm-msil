// clang's 'long double' format checks on MSIL triples (ImplementationPlan.md
// 5.15.2 'long double formats (R15)': M26's checks, keyed by FX-5 to the C
// library's 'long double'; decision-brief R15). 'long double' is an 8-byte
// 'double' on every MSIL triple, but the C library reads and stores its own
// 'long double' for an 'L' conversion. The checks fire where the C library's
// 'long double' has another format than the compiler's: on the four Linux
// triples, x86_64 and aarch64 with glibc or musl (16 bytes: x87 extended
// precision on x86_64, IEEE binary128 on aarch64). A native-width 'long
// double' on a triple would end them there. On those triples clang reports,
// in the group Format (-Wformat):
// - printf family, an 'L' before a A e E f F g G in a format that is a string
//   literal, the va_list forms included: a warning;
// - scanf family, an 'L' before a floating conversion in such a format: a
//   warning that is an error by default (DefaultError);
// - a format that is not a string literal: a warning at each data argument of
//   type 'long double' of a printf-family call, and a warning that is an
//   error by default at each data argument of type 'long double *' of a
//   scanf-family call (typedefs and qualifiers seen through, '_Atomic' among
//   them; an array has decayed to a pointer, and a pointer to an array of
//   'long double' counts). A format with one literal branch gets both
//   reports: the literal's where clang checks that branch, and the argument's.
// A call is checked wherever clang checks its format: a function with a
// printf or scanf format attribute, written or clang's built-in one, variadic
// or not, explicit imports (import_module, import_name) included, and a
// pointer or field with such an attribute; in a system header too (the first
// part of this file between line markers), where clang shows these four
// reports and none of its other format warnings. Where clang leaves a format
// to the callers of the function F that hands it on (F's own format
// parameter, under F's format attribute: a non-variadic F, to a variadic or
// another non-variadic format function), the call inside F is still checked:
// - when F's attribute is written on F's first declaration, which F's callers
//   see: every data argument but those that F's callers report, the ones that
//   hand on F's own parameters at the attribute's data positions (as they are
//   or through parentheses, casts, or clang's builtin std::forward or
//   std::move) whose types the callers' check reports ('long double'; for
//   scanf, a pointer to 'long double'). So a 'long double' that F makes, the
//   address of a local one and a parameter before the data positions are
//   reported inside;
// - otherwise every data argument: where F's attribute is only on its
//   definition, after a prototype without it (as a header's), or is clang's
//   own (-Wmissing-format-attribute's).
// A va_list handed on has no data arguments; a variadic function that passes
// a 'long double' of its own is checked inside. Under -Wformat=2,
// -Wmissing-format-attribute gives a function that hands its format parameter
// on an implicit format attribute at the first such call, after that call's
// type check; the calls after it that hand that format on are checked inside
// all the same, as the function's callers in other files do not see that
// attribute (the FORMAT2 section).
// Some correct calls are reported too: a call of a program's own format
// function that reads an 'L' as MSIL's 'long double', or with a format that
// has no 'L' for the argument. Passing a 'double' (and dropping the 'L')
// avoids the report.
// Calls of glibc's _FORTIFY_SOURCE overloads for clang ('overloadable', a
// 'pass_object_size' parameter, no format attribute) are checked with the
// format attributes of the declaration of their name that lacks
// 'overloadable' and has their type apart from the marks on its parameters.
// That brings back clang's other format checks of those calls (argument
// types, -Wformat-security) on the four Linux triples, unlike native clang.
// An overload with a format attribute of its own is checked once, by that
// attribute: one written on it, or the one clang gives any C function named
// asprintf, glibc's overload included. An overload is not checked when every
// declaration of its name with a format attribute is 'overloadable'. glibc
// before 2.40 has no such overloads: in C, under _FORTIFY_SOURCE 2 and 3, its
// <bits/stdio2.h> makes printf and fprintf macros that call __printf_chk and
// __fprintf_chk, which glibc declares without a format attribute (the second
// part between line markers). A call of either without a format attribute of
// its own is checked with the format attributes of the C library's printf or
// fprintf, the indices moved past the flag: the same reports, and clang's
// other format checks.
// The Windows triples report nothing: their C runtimes, msvcrt.dll and the
// UCRT, read and store an 'L' conversion as an 8-byte 'double'
// (msil/test/M3/05-variadics/msvcrt-ldfmt.test). Neither do the portable
// triples, whose C library is compiled with the compiler's 'long double'.
// -Wno-error=format makes the scanf errors warnings, and -Wno-format silences
// all of these reports.
// Not seen, and pinned here as unreported: a 'long double' handed on in a
// va_list, a function or pointer without a format attribute, a
// 'long double *' cast to another pointer type, a wide-character format, an
// overload of another type than the C library's declaration (with default
// flags: -Wmissing-format-attribute gives that overload an implicit format
// attribute), and, with -fno-builtin, calls of the functions that glibc's
// <stdio.h> declares without a format attribute. Only the data arguments in
// the call of a printf or scanf format are checked: not a 'long double' or a
// 'long double *' before the format of a va_list form (clang counts such a
// form's data arguments from the call's first argument), nor the arguments
// of a format_matches function. Other format types (strfmon and kprintf
// here) stay as they were.
// In C++ (the __cplusplus section) a call is checked at each instantiation of
// a template, once per instantiation for a dependent argument and not at the
// definition, the rule for a function that hands its format on included (a
// pack converted to 'long double' is reported in the instantiation, a
// 'long double' handed on through std::forward or std::move at the callers);
// a member function's attribute counts the implicit 'this'; the
// overload rule looks for the declaration at file scope, in an 'extern "C"'
// block too, and among C++ overloads takes the one of the overload's type, so
// that an overload in a namespace is not checked, nor one whose exception
// specification differs (part of its type since C++17); and __fprintf_chk
// with a format attribute of its own is checked once, by that attribute.
//
// Verify prefixes: ld (printf family) and err (scanf family; noerr with
// -Wno-error=format) mark reports at calls whose format attribute is written,
// on the four Linux triples; ldb, errb and noerrb mark them at calls of
// printf, fprintf, sprintf, scanf, fscanf and sscanf, which -DPLAIN declares
// without a format attribute, as glibc's <stdio.h> does: clang's built-in
// attributes check them then, and with -fno-builtin nothing does. none: no
// diagnostic at all (the other triples, and -Wno-format). These are the C
// section's. -DFORMAT2 compiles the FORMAT2 section instead, with -Wformat=2:
// f2 marks clang's -Wmissing-format-attribute warnings and notes on an x86_64
// Linux and an x86_64 windows-gnu triple, and f2ld the reports on Linux. The
// option '-x c++' compiles the __cplusplus section: cxx marks the reports on
// an x86_64 glibc and an aarch64 musl triple, and none holds on x86_64
// windows-gnu, where not even clang's own format warnings appear.

// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only -verify=ld,ldb,err,errb -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-musl-msil -fsyntax-only -verify=ld,ldb,err,errb -verify-directives %s
// RUN: %clang_cc1 -triple aarch64-unknown-linux-gnu-msil -fsyntax-only -verify=ld,ldb,err,errb -verify-directives %s
// RUN: %clang_cc1 -triple aarch64-unknown-linux-musl-msil -fsyntax-only -verify=ld,ldb,err,errb -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only -Wno-error=format -verify=ld,ldb,noerr,noerrb -verify-directives %s
// RUN: %clang_cc1 -triple aarch64-unknown-linux-gnu-msil -fsyntax-only -Wno-error=format -verify=ld,ldb,noerr,noerrb -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only -DPLAIN -verify=ld,ldb,err,errb -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only -DPLAIN -fno-builtin -verify=ld,err -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-w64-windows-gnu-msil -fsyntax-only -verify=none -verify-directives %s
// RUN: %clang_cc1 -triple aarch64-w64-windows-gnu-msil -fsyntax-only -verify=none -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-pc-windows-msvc-msil -fsyntax-only -verify=none -verify-directives %s
// RUN: %clang_cc1 -triple aarch64-pc-windows-msvc-msil -fsyntax-only -verify=none -verify-directives %s
// RUN: %clang_cc1 -triple msil64-unknown-dotnet -fsyntax-only -verify=none -verify-directives %s
// RUN: %clang_cc1 -triple msil32-unknown-dotnet -fsyntax-only -verify=none -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only -Wno-format -verify=none -verify-directives %s
// RUN: %clang_cc1 -triple aarch64-unknown-linux-musl-msil -fsyntax-only -Wno-format -verify=none -verify-directives %s
// -Wformat=2, the FORMAT2 section:
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only -DFORMAT2 -Wformat=2 -verify=f2,f2ld -verify-directives %s
// RUN: %clang_cc1 -triple x86_64-w64-windows-gnu-msil -fsyntax-only -DFORMAT2 -Wformat=2 -verify=f2 -verify-directives %s
// C++, the __cplusplus section:
// RUN: %clang_cc1 -x c++ -std=c++17 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only -verify=cxx -verify-directives %s
// RUN: %clang_cc1 -x c++ -std=c++17 -triple aarch64-unknown-linux-musl-msil -fsyntax-only -verify=cxx -verify-directives %s
// RUN: %clang_cc1 -x c++ -std=c++17 -triple x86_64-w64-windows-gnu-msil -fsyntax-only -verify=none -verify-directives %s
// The group's flag on the argument warning and on the argument error:
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu-msil -fsyntax-only %s 2>&1 | FileCheck %s --check-prefix=FLAG

// none-no-diagnostics

// The C section: all but the FORMAT2 and __cplusplus sections at the end.
#if !defined(__cplusplus) && !defined(FORMAT2)

typedef __SIZE_TYPE__ size_t;
typedef __WCHAR_TYPE__ wchar_t;
typedef __builtin_va_list va_list;
typedef struct _FILE FILE;
typedef long double real;
typedef _Atomic long double atomic_real;

// -DPLAIN declares these six as glibc's <stdio.h> does, without a format
// attribute.
#ifdef PLAIN
int printf(const char *restrict, ...);
int fprintf(FILE *restrict, const char *restrict, ...);
int sprintf(char *restrict, const char *restrict, ...);
int scanf(const char *restrict, ...);
int fscanf(FILE *restrict, const char *restrict, ...);
int sscanf(const char *restrict, const char *restrict, ...);
#else
int printf(const char *restrict, ...) __attribute__((format(printf, 1, 2)));
int fprintf(FILE *restrict, const char *restrict, ...) __attribute__((format(printf, 2, 3)));
int sprintf(char *restrict, const char *restrict, ...) __attribute__((format(printf, 2, 3)));
int scanf(const char *restrict, ...) __attribute__((format(scanf, 1, 2)));
int fscanf(FILE *restrict, const char *restrict, ...) __attribute__((format(scanf, 2, 3)));
int sscanf(const char *restrict, const char *restrict, ...) __attribute__((format(scanf, 2, 3)));
#endif
int snprintf(char *restrict, size_t, const char *restrict, ...) __attribute__((format(printf, 3, 4)));
int vprintf(const char *restrict, va_list) __attribute__((format(printf, 1, 0)));
int vfprintf(FILE *restrict, const char *restrict, va_list) __attribute__((format(printf, 2, 0)));
int vsnprintf(char *restrict, size_t, const char *restrict, va_list) __attribute__((format(printf, 3, 0)));
int vscanf(const char *restrict, va_list) __attribute__((format(scanf, 1, 0)));
int vsscanf(const char *restrict, const char *restrict, va_list) __attribute__((format(scanf, 2, 0)));
int wprintf(const wchar_t *restrict, ...);

// A format that is a string literal (M26).
void print(FILE *f, char *buf, long double ld, double d) {
  printf("%La", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%LA", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%Le", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%LE", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%Lf", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%LF", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%Lg", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%LG", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("x = %10.3Lf\n", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  fprintf(f, "%Lg", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  sprintf(buf, "%Le", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  snprintf(buf, 64, "%Lf", ld); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}

  // No 'L': nothing to report.
  printf("%f %e %g %a", d, d, d, d);
  printf("%lf %le %lg %la", d, d, d, d);
  printf("%F %E %G %A", d, d, d, d);
  printf("%%Lf");
}

void scan(FILE *f, const char *s, long double *pld, double *pd, float *pf) {
  scanf("%Lf", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  scanf("%Le", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  scanf("%Lg", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  scanf("%La", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  scanf("%LE", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  fscanf(f, "%Lf", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, "%Lg", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}

  // No 'L': nothing to report.
  scanf("%lf %le %lg %la", pd, pd, pd, pd);
  scanf("%f %e %g %a", pf, pf, pf, pf);
  scanf("%%Lf");
}

// The functions that take a va_list, with a literal format: M26's reports.
void va_forms(FILE *f, char *buf, const char *s, va_list ap) {
  vprintf("%Lf", ap); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  vfprintf(f, "%Lf", ap); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  vsnprintf(buf, 64, "%Lf", ap); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  vscanf("%Lf", ap); // err-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  vsscanf(s, "%Lf", ap); // err-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
}

// A format that is not a string literal (FX-5): each argument's type.
int my_printf(const char *restrict, ...) __attribute__((format(printf, 1, 2)));
int my_gnu_printf(const char *restrict, ...) __attribute__((format(gnu_printf, 1, 2)));
int my_gnu_scanf(const char *restrict, const char *restrict, ...) __attribute__((format(gnu_scanf, 2, 3)));
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgcc-compat"
int my_fixed(const char *, long double) __attribute__((format(printf, 1, 2)));
int my_fixed_scan(const char *, const char *, long double *) __attribute__((format(scanf, 2, 3)));
#pragma clang diagnostic pop
int scaled(long double, const char *restrict, ...) __attribute__((format(printf, 2, 3)));
__PTRDIFF_TYPE__ strfmon(char *restrict, size_t, const char *restrict, ...) __attribute__((format(strfmon, 3, 4)));
int c_printf(const char *restrict, ...)
    __attribute__((import_module("libc"), import_name("printf"), format(printf, 1, 2)));
int c_sscanf(const char *restrict, const char *restrict, ...)
    __attribute__((import_module("libc"), import_name("sscanf"), format(scanf, 2, 3)));
int (*print_fn)(const char *restrict, ...) __attribute__((format(printf, 1, 2)));
int (*scan_fn)(const char *restrict, const char *restrict, ...) __attribute__((format(scanf, 2, 3)));
struct sink {
  int (*print)(const char *restrict, ...) __attribute__((format(printf, 1, 2)));
};
int no_format(const char *restrict, ...);
int (*no_format_fn)(const char *restrict, ...);

void print_arg(FILE *f, char *buf, struct sink *sk, const char *fmt,
               long double ld, real r, const long double cld,
               _Atomic long double ald, double d, float fl, int i,
               va_list ap) {
  // FLAG: msil-long-double-format.c:[[@LINE+1]]:15: warning: 'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target [-Wformat]{{$}}
  printf(fmt, ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf(fmt,
         ld,  // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
         d,
         ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  fprintf(f, fmt, i, ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  sprintf(buf, fmt, ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  snprintf(buf, 64, fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf(fmt, r, cld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}} ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  // An '_Atomic' value: lvalue conversion drops the qualifier.
  printf(fmt, ald); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  // A program's own function, variadic or not, is checked as the C library's
  // (a false positive if it reads an 'L' as MSIL's 'long double'), also with
  // GCC's spelling of the printf type; so are an explicit import, a pointer
  // and a field with a format attribute.
  my_printf(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  my_gnu_printf(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  my_fixed(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  c_printf(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  print_fn(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  sk->print(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}

  // Nothing: no 'long double' argument (a 'double' is the way out), a
  // 'long double' before the format, a va_list, no format attribute, a wide
  // format, another format type (strfmon).
  printf(fmt, d, fl, i);
  printf(fmt, (double)ld);
  scaled(ld, fmt, i);
  vprintf(fmt, ap);
  no_format(fmt, ld);
  no_format_fn(fmt, ld);
  wprintf(L"%Lf", ld);
  strfmon(buf, 64, fmt, ld);
  strfmon(buf, 64, "%Ln", ld);
}

void scan_arg(FILE *f, const char *s, const char *fmt, long double *pld,
              volatile long double *vpld, real *pr, _Atomic long double *pald,
              double *pd, va_list ap) {
  long double arr[2];
  long double arr1[1];
  long double m[2][3];
  _Atomic long double ald;
  _Atomic(long double) ald2;
  volatile _Atomic long double vald;
  atomic_real tald;
  // FLAG: msil-long-double-format.c:[[@LINE+1]]:14: error: 'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target [-Wformat]{{$}}
  scanf(fmt, pld); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  fscanf(f, fmt, pld); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt,
         pld,  // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
         pd,
         arr); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, vpld, pr); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  my_gnu_scanf(s, fmt, pld); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  my_fixed_scan(s, fmt, pld); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  c_sscanf(s, fmt, pld); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  scan_fn(s, fmt, pld); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  // '_Atomic' is seen through like a qualifier, in each spelling, and a
  // pointer to an array of 'long double', of any rank, counts as a pointer to
  // its elements.
  sscanf(s, fmt, &ald); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, &ald2); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, &vald); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, &tald); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, pald); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, &arr1); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, &arr); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, m); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, fmt, &m); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  my_gnu_scanf(s, fmt, &ald); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}

  // Nothing: no 'long double *' argument, a va_list, a cast pointer.
  sscanf(s, fmt, pd);
  vsscanf(s, fmt, ap);
  sscanf(s, fmt, (void *)pld);
  sscanf(s, fmt, (void *)&ald);
}

// The type check's two filters. It looks only at the data arguments of a
// call with a printf or scanf format: not at a va_list form's (clang counts
// those from the call's first argument, which would take in a 'long double'
// or a 'long double *' before the format), nor at a format_matches
// function's (whose data arguments are not in the call; clang checks the
// attribute's string at the declaration); and at no other format type.
int vlog_at(long double, const char *, va_list) __attribute__((format(printf, 2, 0)));
int vscan_into(long double *, const char *, const char *, va_list) __attribute__((format(scanf, 3, 0)));
int kp(const char *, ...) __attribute__((format(kprintf, 1, 2)));
int fm(const char *, ...) __attribute__((format_matches(printf, 1, "%Lf"))); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}

void filters(char *buf, const char *s, const char *fmt, long double ld,
             long double *pld, va_list ap) {
  vlog_at(ld, fmt, ap);
  vscan_into(pld, s, fmt, ap);
  fm(fmt, ld);
  strfmon(buf, 64, fmt, pld);
  kp(fmt, pld);
}

// A format chosen by '?:'. Two literals are checked as literals, and nothing
// else is reported. With one literal branch the format is not a literal: its
// arguments are checked, and clang checks the literal of
// 'c ? "%Lf" : fmt' but not that of 'c ? fmt : "%Lf"'.
void choose(const char *s, const char *fmt, long double ld, long double *pld,
            int c) {
  printf(c ? "%Lf" : "%Lg", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}} ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  sscanf(s, c ? "%Lf" : "%Lg", pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  printf(c ? "%Lf" : fmt, ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}} ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf(c ? fmt : "%Lf", ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  sscanf(s, c ? "%Lf" : fmt, pld); // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  sscanf(s, c ? fmt : "%Lf", pld); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
}

// A non-variadic function that hands its own format on under its format
// attribute, where clang leaves the format to the function's callers. With
// the attribute written on the function's first declaration, which its
// callers see, a 'long double' or 'long double *' parameter of its own at the
// attribute's data positions is reported at its callers and not inside: as it
// is (fwd, and hfwd and hscan, whose definitions inherit their prototypes'
// attribute), in parentheses (pfwd and pscan) and through a cast (cfwd and
// cscan).
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgcc-compat"
__attribute__((format(printf, 1, 2))) int fwd(const char *fmt, long double x) {
  return printf(fmt, x);
}

__attribute__((format(printf, 1, 2))) int hfwd(const char *fmt, long double x);
__attribute__((format(scanf, 2, 3))) int hscan(const char *s, const char *fmt, long double *p);

int hfwd(const char *fmt, long double x) {
  return printf(fmt, x);
}

int hscan(const char *s, const char *fmt, long double *p) {
  return sscanf(s, fmt, p);
}

__attribute__((format(printf, 1, 2))) int pfwd(const char *fmt, long double x) {
  return printf(fmt, (x));
}

__attribute__((format(scanf, 2, 3))) int pscan(const char *s, const char *fmt, long double *p) {
  return sscanf(s, fmt, (p));
}

__attribute__((format(printf, 1, 2))) int cfwd(const char *fmt, long double x) {
  return printf(fmt, (long double)x);
}

__attribute__((format(scanf, 2, 3))) int cscan(const char *s, const char *fmt, long double *p) {
  return sscanf(s, fmt, (long double *)p);
}

// Every other data argument of such a call is reported inside, where the
// callers never see it: a 'long double' made from a 'double' parameter, the
// address of a local 'long double', a parameter before the data positions,
// and a 'long double' handed to a non-variadic format function (my_fixed).
__attribute__((format(printf, 1, 2))) int widen_fwd(const char *fmt, double v) {
  long double w = v;
  return printf(fmt, w); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

__attribute__((format(scanf, 2, 3))) int local_scan(const char *s, const char *fmt, double *out) {
  long double t;
  int n = sscanf(s, fmt, &t); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  *out = (double)t;
  return n;
}

__attribute__((format(printf, 1, 3))) int lead_fwd(const char *fmt, long double v, int n) {
  return printf(fmt, v) + n; // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

__attribute__((format(printf, 1, 2))) int fixed_fwd(const char *fmt, double v) {
  long double w = v;
  return my_fixed(fmt, w); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

// The attribute only on the definition, after a prototype without it (as a
// header's): the callers that see only the prototype check nothing, so every
// data argument is reported inside; the calls after the definition see the
// attribute and are checked too.
int def_fwd(const char *fmt, long double x);
int def_scan(const char *s, const char *fmt, long double *p);

__attribute__((format(printf, 1, 2))) int def_fwd(const char *fmt, long double x) {
  return printf(fmt, x); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

__attribute__((format(scanf, 2, 3))) int def_scan(const char *s, const char *fmt, long double *p) {
  return sscanf(s, fmt, p); // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
}
#pragma clang diagnostic pop

// A variadic function's format passed on to printf with a 'long double' of
// its own is checked inside: clang leaves that format to the callers only
// when it goes on with a va_list.
__attribute__((format(printf, 1, 2))) int vfwd(const char *fmt, ...) {
  long double x = 1;
  return printf(fmt, x); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

void forwarders(const char *f2, long double y) {
  fwd(f2, y); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  fwd("%Lf", y); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

// The others' callers, with a format built at run time: hfwd's, hscan's,
// pfwd's, pscan's, cfwd's and cscan's, and those of def_fwd and def_scan after
// their definitions, are checked; widen_fwd, local_scan, lead_fwd and
// fixed_fwd take a 'double', a 'double *' or an 'int' at their data positions
// (lead_fwd's 'long double' comes before them): nothing.
void fixed_forwarders(const char *f, const char *s, long double y,
                      long double *q, double d, double *pd) {
  hfwd(f, y); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  hscan(s, f, q); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  pfwd(f, y); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  pscan(s, f, q); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  cfwd(f, y); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  cscan(s, f, q); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  def_fwd(f, y); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  def_scan(s, f, q); // err-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerr-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  widen_fwd(f, d);
  local_scan(s, f, pd);
  lead_fwd(f, y, 3);
  fixed_fwd(f, d);
}

// From the next line marker to the one that leaves it, this file reads as a
// system header, such as an installed library's: inline functions, then the
// C library's declarations and glibc's _FORTIFY_SOURCE overloads for clang
// in the shape of <bits/stdio2.h> and <bits/syslog.h>: 'static' and
// 'overloadable', a 'pass_object_size' parameter, no format attribute, and a
// body that calls the va_list form; vsnprintf's is 'extern', 'gnu_inline' and
// 'always_inline', and calls __builtin___vsnprintf_chk as glibc's does.
# 380 "msil-long-double-format-system.h" 1 3
static inline int sys_print(const char *fmt, long double x) {
  printf("%Lf", x); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%d", x); // clang's own format warnings stay hidden here
  return printf(fmt, x); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

static inline int sys_scan(const char *s, const char *fmt, long double *p) {
  return sscanf(s, "%Lf", p) + // errb-error {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{the 'L' length modifier makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
         sscanf(s, fmt, p);    // errb-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} noerrb-warning {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
}

#ifdef PLAIN
int printf(const char *restrict, ...);
#else
int printf(const char *restrict, ...) __attribute__((format(printf, 1, 2)));
#endif
int snprintf(char *restrict, size_t, const char *restrict, ...) __attribute__((format(printf, 3, 4)));
int vsnprintf(char *restrict, size_t, const char *restrict, va_list) __attribute__((format(printf, 3, 0)));
int dprintf(int, const char *restrict, ...) __attribute__((format(printf, 2, 3)));
int vdprintf(int, const char *restrict, va_list) __attribute__((format(printf, 2, 0)));
void syslog(int, const char *, ...) __attribute__((format(printf, 2, 3)));
void vsyslog(int, const char *, va_list) __attribute__((format(printf, 2, 0)));

static __attribute__((unused, overloadable)) int
printf(const char *restrict const __attribute__((pass_object_size(1))) fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = vprintf(fmt, ap);
  __builtin_va_end(ap);
  return r;
}

static __attribute__((unused, overloadable)) int
snprintf(char *restrict const __attribute__((pass_object_size(1))) s, size_t n,
         const char *restrict fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = vsnprintf(s, n, fmt, ap);
  __builtin_va_end(ap);
  return r;
}

extern __inline __attribute__((always_inline, gnu_inline, artificial, overloadable)) int
vsnprintf(char *restrict const __attribute__((pass_object_size(1))) s, size_t n,
          const char *restrict fmt, va_list ap) {
  return __builtin___vsnprintf_chk(s, n, 1, __builtin_object_size(s, 1), fmt, ap);
}

static __attribute__((unused, overloadable)) int
dprintf(int fd, const char *restrict const __attribute__((pass_object_size(1))) fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = vdprintf(fd, fmt, ap);
  __builtin_va_end(ap);
  return r;
}

static __attribute__((unused, overloadable)) void
syslog(int pri, const char *const __attribute__((pass_object_size(1))) fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  vsyslog(pri, fmt, ap);
  __builtin_va_end(ap);
}

// A call of an overload in the system header itself.
static inline int sys_fortified(char *b, const char *fmt, long double x) {
  snprintf(b, 16, "%d", x); // clang's own format warnings stay hidden here
  snprintf(b, 16, fmt, x); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  return snprintf(b, 16, "%Lf", x); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}
# 452 "msil-long-double-format.c" 2

// Calls of glibc's overloads, which overload resolution prefers: checked with
// the format attributes of the C library's declarations of their names, so
// M26's reports, the arguments' and clang's other format warnings, on the
// four Linux triples only.
void fortified(char *buf, const char *fmt, long double ld, double d,
               va_list ap) {
  printf("%Lf", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf(fmt, ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%d", d); // ldb-warning {{format specifies type 'int' but the argument has type 'double'}}
  printf(fmt); // ldb-warning {{format string is not a string literal (potentially insecure)}} ldb-note {{treat the string as an argument to avoid this}}
  snprintf(buf, 64, "%Lf", ld); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  snprintf(buf, 64, fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  snprintf(buf, 64, "%d", d); // ld-warning {{format specifies type 'int' but the argument has type 'double'}}
  snprintf(buf, 64, fmt); // ld-warning {{format string is not a string literal (potentially insecure)}} ld-note {{treat the string as an argument to avoid this}}
  vsnprintf(buf, 64, "%Lf", ap); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  dprintf(2, "%Lf", ld); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  dprintf(2, fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  dprintf(2, "%d", d); // ld-warning {{format specifies type 'int' but the argument has type 'double'}}
  dprintf(2, fmt); // ld-warning {{format string is not a string literal (potentially insecure)}} ld-note {{treat the string as an argument to avoid this}}
  syslog(3, "%Lf", ld); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  syslog(3, fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  syslog(3, "%d", d); // ld-warning {{format specifies type 'int' but the argument has type 'double'}}
  syslog(3, fmt); // ld-warning {{format string is not a string literal (potentially insecure)}} ld-note {{treat the string as an argument to avoid this}}
}

// An overload of that shape outside a system header, of a program's own
// function with a format attribute: checked the same way.
int app_log(const char *restrict, ...) __attribute__((format(printf, 1, 2)));
int app_vlog(const char *restrict, va_list) __attribute__((format(printf, 1, 0)));

static __attribute__((unused, overloadable)) int
app_log(const char *restrict const __attribute__((pass_object_size(1))) fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = app_vlog(fmt, ap);
  __builtin_va_end(ap);
  return r;
}

void own_fortified(const char *fmt, long double ld, double d) {
  app_log("%Lf", ld); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  app_log(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  app_log("%d", d); // ld-warning {{format specifies type 'int' but the argument has type 'double'}}
  app_log(fmt); // ld-warning {{format string is not a string literal (potentially insecure)}} ld-note {{treat the string as an argument to avoid this}}
}

// An overload of that shape with a format attribute of its own, beside a
// declaration of its name without 'overloadable' with the same attribute: its
// own attribute checks its calls, and the rule leaves them, so each report
// comes once.
int own_log(const char *restrict, ...) __attribute__((format(printf, 1, 2)));

static __attribute__((unused, overloadable, format(printf, 1, 2))) int
own_log(const char *restrict const __attribute__((pass_object_size(1))) fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = app_vlog(fmt, ap);
  __builtin_va_end(ap);
  return r;
}

// glibc's asprintf and its overload for clang, in the shape of
// <bits/stdio2.h>: clang gives a C function named asprintf the format
// attribute format(printf, 2, 3), with -fno-builtin too, so the overload has
// one of its own and its calls are checked once, by it.
int asprintf(char **restrict, const char *restrict, ...) __attribute__((format(printf, 2, 3)));
int vasprintf(char **restrict, const char *restrict, va_list) __attribute__((format(printf, 2, 0)));

static __attribute__((unused, overloadable)) int
asprintf(char **restrict const __attribute__((pass_object_size(1))) p,
         const char *restrict fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = vasprintf(p, fmt, ap);
  __builtin_va_end(ap);
  return r;
}

// An overload whose name's only declaration with a format attribute is an
// 'overloadable' sibling: no declaration of the name lacks 'overloadable', and
// nothing checks the overload's calls.
int sib_log(const char *, ...) __attribute__((overloadable, format(printf, 1, 2)));

static __attribute__((unused, overloadable)) int
sib_log(const char *const __attribute__((pass_object_size(1))) fmt, ...) {
  return 0;
}

void own_format(char **p, const char *fmt, long double ld) {
  own_log("%Lf", ld); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  own_log(fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  asprintf(p, "%Lf", ld); // ld-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  asprintf(p, fmt, ld); // ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  sib_log("%Lf", ld);
  sib_log(fmt, ld);
}

// An overload whose type differs from the C library's declaration (a 'long'
// where dprintf takes an 'int'), which overload resolution picks for a 'long'
// argument: no declaration's format attributes apply, and with default flags
// nothing checks its calls (-Wmissing-format-attribute would give the
// overload a format attribute of its own).
static __attribute__((unused, overloadable)) int
dprintf(long fd, const char *restrict const __attribute__((pass_object_size(1))) fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = vdprintf((int)fd, fmt, ap);
  __builtin_va_end(ap);
  return r;
}

void other_type(const char *fmt, long double ld, double d) {
  dprintf(2L, "%Lf", ld);
  dprintf(2L, fmt, ld);
  dprintf(2L, "%d", d);
  dprintf(2L, fmt);
}

// From the next line marker to the one that leaves it, this file reads as a
// system header again: glibc's before 2.40, which has no overloads for clang.
// In C, under _FORTIFY_SOURCE 2 and 3, its <bits/stdio2.h> makes printf and
// fprintf macros that call __printf_chk and __fprintf_chk, which its
// <bits/stdio2-decl.h> declares without a format attribute (glibc 2.39's
// shapes; the flag is _FORTIFY_SOURCE - 1).
# 578 "msil-long-double-format-stdio2.h" 1 3
int __printf_chk(int, const char *restrict, ...);
int __fprintf_chk(FILE *restrict, int, const char *restrict, ...);
#define printf(...) __printf_chk(2 - 1, __VA_ARGS__)
#define fprintf(stream, ...) __fprintf_chk(stream, 2 - 1, __VA_ARGS__)
# 583 "msil-long-double-format.c" 2

// Calls through those macros: checked with the format attributes of the C
// library's printf and fprintf, past the flag, so M26's reports, the
// arguments' and clang's other format warnings, on the four Linux triples
// only, through clang's built-in attributes with -DPLAIN, and not with
// -fno-builtin.
void old_glibc(FILE *f, const char *fmt, long double ld, double d) {
  printf("%Lf", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf(fmt, ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  printf("%d", d); // ldb-warning {{format specifies type 'int' but the argument has type 'double'}}
  printf(fmt); // ldb-warning {{format string is not a string literal (potentially insecure)}} ldb-note {{treat the string as an argument to avoid this}}
  fprintf(f, "%Lf", ld); // ldb-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  fprintf(f, fmt, ld); // ldb-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  fprintf(f, "%d", d); // ldb-warning {{format specifies type 'int' but the argument has type 'double'}}
  fprintf(f, fmt); // ldb-warning {{format string is not a string literal (potentially insecure)}} ldb-note {{treat the string as an argument to avoid this}}
}
#undef printf
#undef fprintf

#endif // C section

// The FORMAT2 section (-DFORMAT2 -Wformat=2). -Wmissing-format-attribute,
// which -Wformat=2 turns on, warns at a call that hands a function's format
// parameter on with the function's last parameters as its data arguments,
// and gives the function an implicit format attribute. The type check comes
// first: at that call, a function's only one in first and firsts, it reports
// the 'long double' or 'long double *' argument (f2ld) before that warning
// (f2). From then on clang leaves that format to the function's callers,
// which in other files do not see the attribute; the type check still
// reports the 'long double' and 'long double *' arguments of those later
// calls (f2ld), also where the format reaches the parameter through a const
// local's initializer (alias_show, alias_read). Under a written attribute
// (wfwd) nothing is reported inside, as with default flags.
#if defined(FORMAT2) && !defined(__cplusplus)
int printf(const char *restrict, ...) __attribute__((format(printf, 1, 2)));
int sscanf(const char *restrict, const char *restrict, ...) __attribute__((format(scanf, 2, 3)));

int read_ld(const char *s, const char *fmt, long double *p) {
  int n = sscanf(s, fmt, (double *)p); // f2-warning {{diagnostic behavior may be improved by adding the 'format(scanf, 2, 3)' attribute to the declaration of 'read_ld'}} f2-note@-1 {{'read_ld' declared here}}
  n += sscanf(s, fmt, p); // f2ld-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  return n;
}

void show(const char *fmt, long double v, int n) {
  printf(fmt, n); // f2-warning {{diagnostic behavior may be improved by adding the 'format(printf, 1, 3)' attribute to the declaration of 'show'}} f2-note@-1 {{'show' declared here}}
  printf(fmt, v); // f2ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

void first(const char *fmt, long double v) {
  printf(fmt, v); // f2ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}} f2-warning {{diagnostic behavior may be improved by adding the 'format(printf, 1, 2)' attribute to the declaration of 'first'}} f2-note@-1 {{'first' declared here}}
}

int firsts(const char *s, const char *fmt, long double *p) {
  return sscanf(s, fmt, p); // f2ld-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} f2-warning {{diagnostic behavior may be improved by adding the 'format(scanf, 2, 3)' attribute to the declaration of 'firsts'}} f2-note@-1 {{'firsts' declared here}}
}

void alias_show(const char *fmt, long double v) {
  const char *const f = fmt;
  printf(f, v); // f2ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}} f2-warning {{diagnostic behavior may be improved by adding the 'format(printf, 1, 2)' attribute to the declaration of 'alias_show'}} f2-note@-2 {{'alias_show' declared here}}
  printf(f, v); // f2ld-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

int alias_read(const char *s, const char *fmt, long double *p) {
  const char *const f = fmt;
  int n = sscanf(s, f, p); // f2ld-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}} f2-warning {{diagnostic behavior may be improved by adding the 'format(scanf, 2, 3)' attribute to the declaration of 'alias_read'}} f2-note@-2 {{'alias_read' declared here}}
  return n + sscanf(s, f, p); // f2ld-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgcc-compat"
__attribute__((format(printf, 1, 2))) int wfwd(const char *fmt, long double x) {
  return printf(fmt, x);
}
#pragma clang diagnostic pop
#endif // FORMAT2 section

// The __cplusplus section (-x c++).
#ifdef __cplusplus
typedef __builtin_va_list va_list;
typedef struct _FILE FILE;

extern "C" {
int printf(const char *__restrict, ...);
int sscanf(const char *__restrict, const char *__restrict, ...);
int fprintf(FILE *__restrict, const char *__restrict, ...) __attribute__((format(printf, 2, 3)));
int __fprintf_chk(FILE *__restrict, int, const char *__restrict, ...) __attribute__((format(printf, 3, 4)));
}

// A member function's attribute counts the implicit 'this'.
struct Logger {
  Logger(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
  int log(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
  int scan(const char *s, const char *fmt, ...) __attribute__((format(scanf, 3, 4)));
  static int slog(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
};

void members(Logger &l, const char *fmt, const char *s, long double ld,
             double d, long double *pld) {
  l.log(fmt, ld, d); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  l.log(fmt, d);
  l.scan(s, fmt, pld); // cxx-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
  Logger::slog(fmt, ld); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  Logger l2(fmt, ld); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  (void)l2;
}

// The overload rule in C++. An overload in an 'extern "C"' block is at file
// scope: matched.
extern "C" {
int app_log(const char *__restrict, ...) __attribute__((format(printf, 1, 2)));
int app_vlog(const char *__restrict, va_list) __attribute__((format(printf, 1, 0)));

static __attribute__((unused, overloadable)) int
app_log(const char *__restrict const __attribute__((pass_object_size(1))) fmt, ...) {
  va_list ap;
  __builtin_va_start(ap, fmt);
  int r = app_vlog(fmt, ap);
  __builtin_va_end(ap);
  return r;
}
}

// Several declarations of the name without 'overloadable' (C++ overloads):
// the one of the overload's type is taken.
int cxx_log(int, const char *, ...) __attribute__((format(printf, 2, 3)));
int cxx_log(const char *, ...) __attribute__((format(printf, 1, 2)));

static __attribute__((unused, overloadable)) int
cxx_log(const char *const __attribute__((pass_object_size(1))) fmt, ...) {
  return 0;
}

// An overload in a namespace is not at file scope: not checked.
namespace ns {
int nlog(const char *, ...) __attribute__((format(printf, 1, 2)));

static __attribute__((unused, overloadable)) int
nlog(const char *const __attribute__((pass_object_size(1))) fmt, ...) {
  return 0;
}
} // namespace ns

// An exception specification that differs (part of the type since C++17):
// no match, not checked.
extern "C" int nx_log(const char *, ...) noexcept __attribute__((format(printf, 1, 2)));

static __attribute__((unused, overloadable)) int
nx_log(const char *const __attribute__((pass_object_size(1))) fmt, ...) {
  return 0;
}

void overloads(FILE *f, const char *fmt, long double ld) {
  app_log("%Lf", ld); // cxx-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  app_log(fmt, ld); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  cxx_log(fmt, ld); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  ns::nlog("%Lf", ld);
  ns::nlog(fmt, ld);
  nx_log("%Lf", ld);
  nx_log(fmt, ld);
  // __fprintf_chk with a format attribute of its own: checked once, by it.
  __fprintf_chk(f, 1, "%Lf", ld); // cxx-warning {{the 'L' length modifier makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
  __fprintf_chk(f, 1, fmt, ld); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

// tforward, a function template that hands its format on under its written
// attribute, its pack through std::forward, and mfwd, a function that does so
// with its own 'long double' through std::move (clang's builtins:
// one-parameter declarations in namespace std): the callers' 'long double' is
// reported at the calls, while parsing, and nothing inside (in tforward's
// instantiation or in mfwd).
namespace std {
template <class T> struct remove_reference { typedef T type; };
template <class T> struct remove_reference<T &> { typedef T type; };
template <class T> struct remove_reference<T &&> { typedef T type; };
template <class T> constexpr T &&forward(typename remove_reference<T>::type &t) noexcept {
  return static_cast<T &&>(t);
}
template <class T> constexpr typename remove_reference<T>::type &&move(T &&t) noexcept {
  return static_cast<typename remove_reference<T>::type &&>(t);
}
} // namespace std

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgcc-compat"
template <typename... Args>
__attribute__((format(printf, 1, 2))) int tforward(const char *fmt, Args &&...args) {
  return printf(fmt, std::forward<Args>(args)...);
}

__attribute__((format(printf, 1, 2))) int mfwd(const char *fmt, long double x) {
  return printf(fmt, std::move(x));
}
#pragma clang diagnostic pop

int use_tforward(const char *fmt, long double ld) {
  return tforward(fmt, ld); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

int use_mfwd(const char *fmt, long double ld) {
  return mfwd(fmt, ld); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

// A template that hands a dependent argument to printf or sscanf: nothing at
// the definition, and a report at each instantiation for 'long double' or
// 'long double *', none for 'double' or 'double *'. clang instantiates at the
// end of the file, so these come last, each template before its uses.
template <typename T> int tprint(const char *fmt, T v) {
  return printf(fmt, v); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}

int use_tprint(const char *fmt, long double ld, double d) {
  return tprint(fmt, ld) + tprint(fmt, d); // cxx-note {{in instantiation of function template specialization 'tprint<long double>' requested here}}
}

template <typename T> int tscan(const char *s, const char *fmt, T *p) {
  return sscanf(s, fmt, p); // cxx-error {{'long double *' argument with a format that is not a string literal; an 'L' conversion makes the C library store a 16-byte native 'long double' into an 8-byte 'double' on this MSIL target}}
}

int use_tscan(const char *s, const char *fmt, long double *pld, double *pd) {
  return tscan(s, fmt, pld) + tscan(s, fmt, pd); // cxx-note {{in instantiation of function template specialization 'tscan<long double>' requested here}}
}

// A function template that hands its format on under its written attribute,
// its pack converted to 'long double': the caller's 'double' is not reported,
// and the instantiation reports the 'long double', after tscan's.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgcc-compat"
template <typename... Args>
__attribute__((format(printf, 1, 2))) int twiden(const char *fmt, Args... args) {
  return printf(fmt, static_cast<long double>(args)...); // cxx-warning {{'long double' argument with a format that is not a string literal; an 'L' conversion makes the C library read a 16-byte native 'long double', but 'long double' is an 8-byte 'double' on this MSIL target}}
}
#pragma clang diagnostic pop

int use_twiden(const char *fmt, double d) {
  return twiden(fmt, d); // cxx-note {{in instantiation of function template specialization 'twiden<double>' requested here}}
}
#endif // __cplusplus section
