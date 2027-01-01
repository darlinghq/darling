/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Constant strings with characters that are not ASCII, for the sources of the ppc slices.
 *
 * DARLING_USTR("...") is an NSString constant (Objective-C), DARLING_CFSTR("...") a CFStringRef constant. Both take a
 * UTF-8 string literal and can be used wherever @"..." and CFSTR("...") can: in expressions, as arguments and in the
 * initializers of static variables. Write the characters as UTF-8 or as \u escapes, not as \x or octal escapes of
 * their UTF-8 bytes (in a u"" literal those would be characters of their own).
 *
 * clang stores a constant string that is not all ASCII as UTF-16, so for clang these are just @"..." and CFSTR("...").
 * GCC, which builds the ppc slices, stores every constant string as an 8-bit string of its source bytes: CoreFoundation
 * then reads the UTF-8 bytes of a non-ASCII literal one by one ("Don't Save" with a curly apostrophe turns into three
 * Latin-1 characters). For GCC on ppc these macros build the constant string themselves, in the form clang emits for
 * such a literal: the constant string class, the info word of an immutable Unicode string (0x7d0), a pointer to the
 * NUL-terminated UTF-16 characters in the target's byte order (a u"" literal), and the length in UTF-16 units.
 * CoreFoundation's own constant strings (CONST_STRING_DECL in CFInternal.h) are such records in ordinary constant data
 * too, outside __DATA,__cfstring; unlike the literals of a compiler, equal strings are not merged into one object.
 *
 * Every non-ASCII @"..." and CFSTR("...") literal of a source built for ppc must use these; the ctest
 * ppc_nonascii_literals (tests/ppc-nonascii-literals/ppc-nonascii-literals.py) finds those that don't.
 */
#ifndef DARLING_USTRING_H
#define DARLING_USTRING_H

#if defined(__ppc__) && defined(__GNUC__) && !defined(__clang__)

/* u"" literals: C11, or C99 with the GNU extensions (GCC compiles Objective-C as C89 unless told otherwise) */
#if !defined(__cplusplus) && (!defined(__STDC_VERSION__) || __STDC_VERSION__ < 199901L || \
	(defined(__STRICT_ANSI__) && __STDC_VERSION__ < 201112L))
#error "darling-ustring.h needs -std=gnu99, -std=c11 or later on ppc (for u\"\" literals)"
#endif

/* The layout of a constant CFString (a CFRuntimeBase, then the characters and their count) */
struct __darling_ustring {
	const void *isa;
	unsigned int info;
	const unsigned short *characters;
	long length;
};

/* The class of the constant strings, under a name of its own: the headers declare __CFConstantStringClassReference with
 * different types */
extern int __darling_ustring_class[] __asm__("___CFConstantStringClassReference");

#define __DARLING_USTRING_INFO 0x7d0

#ifdef __cplusplus
/* C++ has no compound literal with static storage: a function-local static, constant-initialized */
#define __DARLING_USTRING(s) ([]() -> const void * { \
		static const __darling_ustring __string = { __darling_ustring_class, __DARLING_USTRING_INFO, \
			(const unsigned short *) u"" s, sizeof(u"" s) / sizeof(char16_t) - 1 }; \
		return &__string; }())
#else
/* A compound literal with static storage (C23, an extension of GCC in the older modes): a constant address, valid in
 * a function and in the initializer of a static variable alike */
#define __DARLING_USTRING(s) ((const void *) &(static const struct __darling_ustring) { __darling_ustring_class, \
		__DARLING_USTRING_INFO, (const unsigned short *) u"" s, sizeof(u"" s) / sizeof(u""[0]) - 1 })
#endif

#define DARLING_CFSTR(s) ((CFStringRef) __DARLING_USTRING(s))
#ifdef __OBJC__
#define DARLING_USTR(s) ((NSString *) (id) __DARLING_USTRING(s))
#endif

#else

#define DARLING_CFSTR(s) CFSTR(s)
#ifdef __OBJC__
#define DARLING_USTR(s) @s
#endif

#endif

#endif /* DARLING_USTRING_H */
