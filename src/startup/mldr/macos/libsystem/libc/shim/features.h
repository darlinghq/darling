/* SPDX-License-Identifier: GPL-3.0-only */
/* Mach-O has no __alias__: weak_alias becomes a weak symbol equate, and a used function keeps a static target alive.
 * Names in the SKIP list are defined in glue.c, so their aliases are dropped (two definitions would clash). */
#include_next <features.h>
#undef weak_alias
#define __WA_SKIP___stdin_used ,
#define __WA_SKIP___stdout_used ,
#define __WA_SKIP___stderr_used ,
#define __wa_third(a, b, c, ...) c
#define __wa_is(...) __wa_third(__VA_ARGS__)
#define __wa_cat2(a, b) a##b
#define __wa_cat(a, b) __wa_cat2(a, b)
/* ppc ld64 emits a lazy stub for intra-dylib calls to .weak_definition symbols; strong aliases stay self-contained. */
#if defined(__ppc__) || defined(__powerpc__)
#define __wa_do_0(old, new) \
	__attribute__((__used__)) static void __keep_##new(void) { __asm__ __volatile__("" :: "r"(&old)); } \
	__asm__(".globl _" #new "\n\t.set _" #new ", _" #old)
#else
#define __wa_do_0(old, new) \
	__attribute__((__used__)) static void __keep_##new(void) { __asm__ __volatile__("" :: "r"(&old)); } \
	__asm__(".globl _" #new "\n\t.weak_definition _" #new "\n\t.set _" #new ", _" #old)
#endif
#define __wa_do_1(old, new) struct __wa_dropped_##new
#define weak_alias(old, new) __wa_cat(__wa_do_, __wa_is(__WA_SKIP_##new 0, 1, 0, ~))(old, new)
