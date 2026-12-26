# shellcheck shell=bash
# SPDX-License-Identifier: GPL-3.0-only
# Shared LLVM C++ runtime source lists and per-file flags; set ABI, UNW and EXT first.
# Caller adds thread defines (_LIBCXXABI_HAS_NO_THREADS, _LIBUNWIND_HAS_NO_THREADS) and header flags.
CXXRT_ABI_SRCS=(abort_message cxa_aux_runtime cxa_default_handlers cxa_exception cxa_exception_storage cxa_guard cxa_handlers cxa_personality
	cxa_vector cxa_virtual fallback_malloc private_typeinfo stdlib_exception stdlib_new_delete stdlib_stdexcept stdlib_typeinfo)
CXXRT_ABI_FLAGS=(-frtti -fexceptions -I"${ABI:?}/include" -I"${EXT:?}/libcxx/src" -D__DARWIN_NON_CANCELABLE=1 -D_LIBCXXABI_BUILDING_LIBRARY=1
	-D_LIBCPP_BUILDING_LIBRARY=1 -D_LIBCPP_HAS_NO_LIBRARY_ALIGNED_ALLOCATION=1 -D_LIBCPP_DARLING_NO_GCC_EMPTY_STRING_CHECK=1)
CXXRT_STDEXCEPT_FLAGS=(-frtti -fexceptions -I"${EXT:?}/libcxx/src" -I"${ABI:?}/include" -D_LIBCPP_BUILDING_LIBRARY=1 -DLIBCXX_BUILDING_LIBCXXABI=1
	-D_LIBCPP_HAS_NO_LIBRARY_ALIGNED_ALLOCATION=1 -D_LIBCPP_DARLING_NO_GCC_EMPTY_STRING_CHECK=1)
CXXRT_UNW_SRCS=(libunwind.cpp Unwind-EHABI.cpp Unwind_AppleExtras.cpp UnwindLevel1.c UnwindLevel1-gcc-ext.c Unwind-sjlj.c
	UnwindRegistersRestore.S UnwindRegistersSave.S)
CXXRT_UNW_FLAGS=(-fno-rtti -fno-exceptions -funwind-tables -D_LIBUNWIND_IS_NATIVE_ONLY -DNDEBUG=1 -D__DARWIN_UNIX03
	-I"${UNW:?}/libunwind/src" -I"${UNW:?}/libunwind/include" -I"${UNW:?}/darling/include")
