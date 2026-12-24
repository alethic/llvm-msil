set(LLVM_TARGET_DEFINITIONS Options.td)
tablegen(LLVM Options.inc -gen-opt-parser-defs)
add_public_tablegen_target(MSILOptionsTableGen)

add_lld_library(lldMSIL
  AssemblyFiles.cpp
  BCLBinder.cpp
  Driver.cpp
  Exports.cpp
  InputChunks.cpp
  InputFiles.cpp
  LTO.cpp
  ManagedCalls.cpp
  MapFile.cpp
  MarkLive.cpp
  NativeFunctionPointers.cpp
  NativeLibraries.cpp
  OutputSegment.cpp
  ReferenceSet.cpp
  Relocations.cpp
  Signatures.cpp
  SymbolTable.cpp
  Symbols.cpp
  Synthetic.cpp
  TokenMap.cpp
  TrailerDefFile.cpp
  Variadics.cpp
  Writer.cpp

  LINK_COMPONENTS
  ${LLVM_TARGETS_TO_BUILD}
  Analysis
  BinaryFormat
  BitWriter
  BitReader
  CLI
  Core
  IPO
  LTO
  MC
  Object
  Option
  Passes
  Support
  TargetParser

  LINK_LIBS
  lldCommon

  DEPENDS
  MSILOptionsTableGen
  intrinsics_gen
  )
