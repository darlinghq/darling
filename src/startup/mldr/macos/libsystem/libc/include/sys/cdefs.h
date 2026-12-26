/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin/BSD sys/cdefs.h for the private libSystem, written clean-room from POSIX/C/BSD conventions. */
#ifndef LS_SYS_CDEFS_H
#define LS_SYS_CDEFS_H

#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif

#define __P(protos) protos
#define __CONCAT(x, y) x ## y
#define __STRING(x) #x

#if defined(__GNUC__) || defined(__clang__)
#define __dead2 __attribute__((__noreturn__))
#define __pure2 __attribute__((__const__))
#define __pure __attribute__((__pure__))
#define __unused __attribute__((__unused__))
#define __used __attribute__((__used__))
#define __packed __attribute__((__packed__))
#define __aligned(x) __attribute__((__aligned__(x)))
#define __section(x) __attribute__((__section__(x)))
#if !defined(__OBJC__)
#undef __weak
#define __weak __attribute__((__weak__))
#endif
#define __weak_import __attribute__((__weak_import__))
#define __always_inline __inline__ __attribute__((__always_inline__))
#define __noinline __attribute__((__noinline__))
#define __printflike(fmtarg, firstvararg) __attribute__((__format__(__printf__, fmtarg, firstvararg)))
#define __scanflike(fmtarg, firstvararg) __attribute__((__format__(__scanf__, fmtarg, firstvararg)))
#define __result_use_check __attribute__((__warn_unused_result__))
#define __deprecated __attribute__((__deprecated__))
#define __deprecated_msg(msg) __attribute__((__deprecated__(msg)))
#define __unavailable __attribute__((__unavailable__))
#define __exported __attribute__((__visibility__("default")))
#define __hidden __attribute__((__visibility__("hidden")))
#define __predict_true(exp) __builtin_expect((exp), 1)
#define __predict_false(exp) __builtin_expect((exp), 0)
#define __unreachable() __builtin_unreachable()
#else
#define __dead2
#define __pure2
#define __pure
#define __unused
#define __used
#define __packed
#define __aligned(x)
#define __section(x)
#define __weak
#define __weak_import
#define __always_inline inline
#define __noinline
#define __printflike(fmtarg, firstvararg)
#define __scanflike(fmtarg, firstvararg)
#define __result_use_check
#define __deprecated
#define __deprecated_msg(msg)
#define __unavailable
#define __exported
#define __hidden
#define __predict_true(exp) (exp)
#define __predict_false(exp) (exp)
#define __unreachable() do { } while (0)
#endif

#ifndef __restrict
#if defined(__cplusplus) || !defined(__STDC_VERSION__) || __STDC_VERSION__ < 199901L
#define __restrict __restrict__
#else
#define __restrict restrict
#endif
#endif

#ifndef __DARWIN_ONLY_UNIX_CONFORMANCE
#define __DARWIN_ONLY_UNIX_CONFORMANCE 1
#endif
#ifndef __DARWIN_UNIX03
#define __DARWIN_UNIX03 1
#endif
#ifndef __DARWIN_64_BIT_INO_T
#define __DARWIN_64_BIT_INO_T 1
#endif
#ifndef __DARWIN_NON_CANCELABLE
#define __DARWIN_NON_CANCELABLE 1
#endif

#if defined(__arm64__) || defined(__aarch64__) || __DARWIN_ONLY_UNIX_CONFORMANCE || !__DARWIN_UNIX03
#define __LS_DARWIN_SUF_UNIX03 ""
#else
#define __LS_DARWIN_SUF_UNIX03 "$UNIX2003"
#endif
#if !defined(__arm64__) && !defined(__aarch64__) && __DARWIN_64_BIT_INO_T
#define __LS_DARWIN_SUF_64_BIT_INO_T "$INODE64"
#else
#define __LS_DARWIN_SUF_64_BIT_INO_T ""
#endif
#if defined(__arm64__) || defined(__aarch64__)
#define __LS_DARWIN_SUF_1050 ""
#else
#define __LS_DARWIN_SUF_1050 "$1050"
#endif
#if __DARWIN_NON_CANCELABLE
#define __LS_DARWIN_SUF_NON_CANCELABLE ""
#else
#define __LS_DARWIN_SUF_NON_CANCELABLE "$NOCANCEL"
#endif

#ifndef __DARWIN_ALIAS
#define __DARWIN_ALIAS(sym) __asm("_" #sym)
#endif
#ifndef __DARWIN_ALIAS_C
#define __DARWIN_ALIAS_C(sym) __asm("_" #sym __LS_DARWIN_SUF_NON_CANCELABLE __LS_DARWIN_SUF_UNIX03)
#endif
#ifndef __DARWIN_ALIAS_I
#define __DARWIN_ALIAS_I(sym) __asm("_" #sym __LS_DARWIN_SUF_64_BIT_INO_T __LS_DARWIN_SUF_UNIX03)
#endif
#ifndef __DARWIN_INODE64
#define __DARWIN_INODE64(sym) __asm("_" #sym __LS_DARWIN_SUF_64_BIT_INO_T)
#endif
#ifndef __DARWIN_NOCANCEL
#define __DARWIN_NOCANCEL(sym) __asm("_" #sym __LS_DARWIN_SUF_NON_CANCELABLE)
#endif
#ifndef __DARWIN_EXTSN
#define __DARWIN_EXTSN(sym) __asm("_" #sym "$DARWIN_EXTSN")
#endif
#ifndef __DARWIN_1050
#define __DARWIN_1050(sym) __asm("_" #sym __LS_DARWIN_SUF_1050)
#endif
#ifndef __DARWIN_1050ALIAS
#define __DARWIN_1050ALIAS(sym) __asm("_" #sym __LS_DARWIN_SUF_1050)
#endif

#ifndef __DARWIN_NULL
#ifdef __cplusplus
#define __DARWIN_NULL __null
#else
#define __DARWIN_NULL ((void *)0)
#endif
#endif

#ifndef __CAST_AWAY_QUALIFIER
#define __CAST_AWAY_QUALIFIER(variable, qualifier, type) (type)(variable)
#endif

#ifndef __header_inline
#define __header_inline static __inline__
#endif
#ifndef __header_always_inline
#define __header_always_inline static __inline__ __attribute__((__always_inline__))
#endif

#ifndef __COPYRIGHT
#define __COPYRIGHT(s)
#endif
#ifndef __RCSID
#define __RCSID(s)
#endif
#ifndef __FBSDID
#define __FBSDID(s)
#endif

#ifndef __has_feature
#define __has_feature(x) 0
#endif
#ifndef __has_extension
#define __has_extension(x) 0
#endif
#ifndef __has_attribute
#define __has_attribute(x) 0
#endif
#ifndef __has_builtin
#define __has_builtin(x) 0
#endif
#ifndef __has_include
#define __has_include(x) 0
#endif

#if __has_feature(nullability)
#ifndef __nullable
#define __nullable _Nullable
#endif
#ifndef __nonnull
#define __nonnull _Nonnull
#endif
#ifndef __null_unspecified
#define __null_unspecified _Null_unspecified
#endif
#else
#ifndef __nullable
#define __nullable
#endif
#ifndef __nonnull
#define __nonnull
#endif
#ifndef __null_unspecified
#define __null_unspecified
#endif
#endif

#endif
