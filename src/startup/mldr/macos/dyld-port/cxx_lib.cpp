// SPDX-License-Identifier: GPL-3.0-only
// dlopen'd C++ library for cxx.sh: throws a type caught in cxx_main and returns polymorphic objects for dynamic_cast/typeid.
#include <typeinfo>
#include "cxx_shared.h"

static CrossDerived g_derived(7, 99);
static CrossSibling g_sibling(8);

extern "C" EXPORT void cxx_lib_throw(int code) { throw CrossErr(code); }
extern "C" EXPORT CrossBase *cxx_lib_get_derived(void) { return &g_derived; }
extern "C" EXPORT CrossBase *cxx_lib_get_sibling(void) { return &g_sibling; }
extern "C" EXPORT const void *cxx_lib_typeinfo(void) { return &typeid(CrossErr); }
