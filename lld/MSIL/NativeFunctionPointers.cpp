//===- NativeFunctionPointers.cpp -----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The temporary warning of msil-ld about calls through native function
// pointers (see NativeFunctionPointers.h). It lasts until M28, whose dispatch
// (plan 5.15.3) calls such a pointer with calli unmanaged cdecl; M28 removes
// it.
//
//===----------------------------------------------------------------------===//

#include "NativeFunctionPointers.h"
#include "llvm/ADT/Twine.h"
#include <algorithm>
#include <cassert>
#include <iterator>

using namespace llvm;

namespace lld::msil {
// The native functions that return native function pointers, which they look
// up at run time: Win32's GetProcAddress, POSIX's dlsym and glibc's versioned
// dlvsym. Sorted in byte order, for binary search.
static const char *const nativeFunctionPointerSources[] = {
    "GetProcAddress",
    "dlsym",
    "dlvsym",
};

bool isNativeFunctionPointerSource(StringRef name) {
  auto less = [](StringRef a, StringRef b) { return a < b; };
  assert(std::is_sorted(std::begin(nativeFunctionPointerSources),
                        std::end(nativeFunctionPointerSources), less) &&
         "the native function pointer sources must be sorted");
  return std::binary_search(std::begin(nativeFunctionPointerSources),
                            std::end(nativeFunctionPointerSources), name, less);
}

std::string getNativeFunctionPointerWarningText(StringRef name,
                                                StringRef module) {
  return ("native function '" + name + "' (" + module +
          ") returns native function pointers; "
          "a call through one skips the transition to native code, which is "
          "not supported for MSIL yet; "
          "declare the function it looks up and call it directly")
      .str();
}
} // namespace lld::msil
