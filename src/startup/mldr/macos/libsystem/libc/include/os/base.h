/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin os/base.h for the private libSystem, written clean-room from compiler attributes and C/POSIX conventions. */
#ifndef LS_OS_BASE_H
#define LS_OS_BASE_H

#include <sys/cdefs.h>

#define OS_CONCAT1(x, y) x ## y
#define OS_CONCAT(x, y) OS_CONCAT1(x, y)
#define OS_STRINGIFY1(x) #x
#define OS_STRINGIFY(x) OS_STRINGIFY1(x)

#if defined(__GNUC__) || defined(__clang__)
#define OS_EXPORT extern __attribute__((__visibility__("default")))
#define OS_NOTHROW __attribute__((__nothrow__))
#define OS_NORETURN __attribute__((__noreturn__))
#define OS_INLINE static __inline__
#define OS_ALWAYS_INLINE __attribute__((__always_inline__))
#define OS_NOINLINE __attribute__((__noinline__))
#define OS_UNUSED __attribute__((__unused__))
#define OS_USED __attribute__((__used__))
#define OS_PURE __attribute__((__pure__))
#define OS_CONST __attribute__((__const__))
#define OS_MALLOC __attribute__((__malloc__))
#define OS_WARN_RESULT __attribute__((__warn_unused_result__))
#define OS_WEAK_IMPORT __attribute__((__weak_import__))
#define OS_NONNULL1 __attribute__((__nonnull__(1)))
#define OS_NONNULL2 __attribute__((__nonnull__(2)))
#define OS_NONNULL3 __attribute__((__nonnull__(3)))
#define OS_NONNULL4 __attribute__((__nonnull__(4)))
#define OS_NONNULL5 __attribute__((__nonnull__(5)))
#define OS_NONNULL6 __attribute__((__nonnull__(6)))
#define OS_NONNULL7 __attribute__((__nonnull__(7)))
#define OS_NONNULL_ALL __attribute__((__nonnull__))
#define OS_EXPECT(x, v) __builtin_expect((x), (v))
#ifndef os_unlikely
#define os_unlikely(x) OS_EXPECT(!!(x), 0)
#endif
#define OS_FORMAT_PRINTF(x, y) __attribute__((__format__(__printf__, x, y)))
#define OS_COMPILER_BARRIER() __asm__ __volatile__("" ::: "memory")
#else
#define OS_EXPORT extern
#define OS_NOTHROW
#define OS_NORETURN
#define OS_INLINE static inline
#define OS_ALWAYS_INLINE
#define OS_NOINLINE
#define OS_UNUSED
#define OS_USED
#define OS_PURE
#define OS_CONST
#define OS_MALLOC
#define OS_WARN_RESULT
#define OS_WEAK_IMPORT
#define OS_NONNULL1
#define OS_NONNULL2
#define OS_NONNULL3
#define OS_NONNULL4
#define OS_NONNULL5
#define OS_NONNULL6
#define OS_NONNULL7
#define OS_NONNULL_ALL
#define OS_EXPECT(x, v) (x)
#define OS_FORMAT_PRINTF(x, y)
#define OS_COMPILER_BARRIER() do { } while (0)
#endif

#if __has_attribute(noescape)
#define OS_NOESCAPE __attribute__((__noescape__))
#else
#define OS_NOESCAPE
#endif

#if __has_attribute(not_tail_called)
#define OS_NOT_TAIL_CALLED __attribute__((__not_tail_called__))
#else
#define OS_NOT_TAIL_CALLED
#endif

#if __has_builtin(__builtin_assume)
#define OS_COMPILER_CAN_ASSUME(expr) __builtin_assume(expr)
#else
#define OS_COMPILER_CAN_ASSUME(expr) ((void)(expr))
#endif

#if __has_feature(assume_nonnull)
#define OS_ASSUME_NONNULL_BEGIN _Pragma("clang assume_nonnull begin")
#define OS_ASSUME_NONNULL_END _Pragma("clang assume_nonnull end")
#else
#define OS_ASSUME_NONNULL_BEGIN
#define OS_ASSUME_NONNULL_END
#endif

#if __has_feature(attribute_availability_swift)
#define OS_SWIFT_UNAVAILABLE(_msg) __attribute__((__availability__(swift, unavailable, message=_msg)))
#else
#define OS_SWIFT_UNAVAILABLE(_msg)
#endif

#if __has_attribute(swift_name)
#define OS_SWIFT_NAME(_name) __attribute__((__swift_name__(#_name)))
#else
#define OS_SWIFT_NAME(_name)
#endif

#if __has_attribute(swift_private)
#define OS_REFINED_FOR_SWIFT __attribute__((__swift_private__))
#else
#define OS_REFINED_FOR_SWIFT
#endif

#if __has_feature(objc_fixed_enum) || __has_extension(cxx_strong_enums) || __has_extension(cxx_fixed_enum)
#define OS_ENUM(name, type, ...) typedef enum : type { __VA_ARGS__ } name##_t
#define OS_OPTIONS(name, type, ...) typedef enum : type { __VA_ARGS__ } name##_t
#else
#define OS_ENUM(name, type, ...) enum { __VA_ARGS__ }; typedef type name##_t
#define OS_OPTIONS(name, type, ...) enum { __VA_ARGS__ }; typedef type name##_t
#endif

#if !__has_feature(nullability)
#ifndef _Nullable
#define _Nullable
#endif
#ifndef _Nonnull
#define _Nonnull
#endif
#ifndef _Null_unspecified
#define _Null_unspecified
#endif
#endif

#endif
