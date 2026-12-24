//===- NativeFunctionPointers.h ---------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The temporary warning of msil-ld about calls through native function
// pointers (llvm/docs/MSIL/ImplementationPlan.md FX-4). GetProcAddress, dlsym
// and dlvsym return the address of a native function that they look up at run
// time, and C calls such a pointer with a managed calli, which enters the
// native code with no transition from managed code. On the host triples,
// msil-ld warns once per symbol and link when a live call or address
// reference of the link's inputs binds natively to one of them, by its symbol
// name, its import name or its native entry, explicit imports included: the
// writer for CIL objects, archive members and the LTO objects
// (CallBinder::checkNativeReferences), and LTO's import annotation for
// --lto-emit-asm text (annotateImports). The warning changes no binding and no
// byte of the output; --fatal-warnings makes it an error, by lld's rule.
// Nothing binds natively on the portable triples, so it never fires there.
//
// The check is temporary: M28's dispatch (plan 5.15.3, 'The dispatch') calls
// such a pointer with calli unmanaged cdecl, and M28 removes the check: these
// two files, their line in CMakeLists.txt and the two hooks.
//
//===----------------------------------------------------------------------===//

#ifndef LLD_MSIL_NATIVE_FUNCTION_POINTERS_H
#define LLD_MSIL_NATIVE_FUNCTION_POINTERS_H

#include "llvm/ADT/StringRef.h"
#include <string>

namespace lld::msil {
// Returns true if \p name is a native function that returns native function
// pointers, which it looks up at run time: GetProcAddress, dlsym, or glibc's
// versioned dlsym, dlvsym.
bool isNativeFunctionPointerSource(llvm::StringRef name);

// The warning (the plan's T-FX4-1) for a live reference that binds natively
// to a function of isNativeFunctionPointerSource: \p name is the symbol that
// the code references (the C name of an import_name declaration, never the
// entry) and \p module the module that it binds to (an explicit import's own
// module). The text says that a call through a pointer that the function
// returns skips the transition to native code, and gives the way out: declare
// the function that it looks up and call it directly.
std::string getNativeFunctionPointerWarningText(llvm::StringRef name,
                                                llvm::StringRef module);
} // namespace lld::msil

#endif
