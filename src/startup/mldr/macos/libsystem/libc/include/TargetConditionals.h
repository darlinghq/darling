/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal Darwin TargetConditionals.h for the private libSystem, written clean-room from compiler predefined macros. */
#ifndef LS_TARGET_CONDITIONALS_H
#define LS_TARGET_CONDITIONALS_H

#ifndef TARGET_OS_MAC
#define TARGET_OS_MAC 1
#endif
#ifndef TARGET_OS_OSX
#define TARGET_OS_OSX 1
#endif
#ifndef TARGET_OS_WIN32
#define TARGET_OS_WIN32 0
#endif
#ifndef TARGET_OS_UNIX
#define TARGET_OS_UNIX 0
#endif
#ifndef TARGET_OS_LINUX
#define TARGET_OS_LINUX 0
#endif
#ifndef TARGET_OS_EMBEDDED
#define TARGET_OS_EMBEDDED 0
#endif
#ifndef TARGET_OS_IPHONE
#define TARGET_OS_IPHONE 0
#endif
#ifndef TARGET_OS_IOS
#define TARGET_OS_IOS 0
#endif
#ifndef TARGET_OS_TV
#define TARGET_OS_TV 0
#endif
#ifndef TARGET_OS_WATCH
#define TARGET_OS_WATCH 0
#endif
#ifndef TARGET_OS_BRIDGE
#define TARGET_OS_BRIDGE 0
#endif
#ifndef TARGET_OS_MACCATALYST
#define TARGET_OS_MACCATALYST 0
#endif
#ifndef TARGET_OS_SIMULATOR
#define TARGET_OS_SIMULATOR 0
#endif
#ifndef TARGET_OS_DRIVERKIT
#define TARGET_OS_DRIVERKIT 0
#endif
#ifndef TARGET_OS_UIKITFORMAC
#define TARGET_OS_UIKITFORMAC 0
#endif
#ifndef TARGET_OS_NANO
#define TARGET_OS_NANO 0
#endif
#ifndef TARGET_OS_RTKIT
#define TARGET_OS_RTKIT 0
#endif
#ifndef TARGET_OS_XR
#define TARGET_OS_XR 0
#endif
#ifndef TARGET_OS_VISION
#define TARGET_OS_VISION 0
#endif
#ifndef TARGET_ABI_USES_IOS_VALUES
#define TARGET_ABI_USES_IOS_VALUES 0
#endif

#if defined(__arm64__) || defined(__aarch64__)
#define TARGET_CPU_ARM64 1
#define TARGET_CPU_ARM 0
#define TARGET_CPU_X86_64 0
#define TARGET_CPU_X86 0
#define TARGET_CPU_PPC64 0
#define TARGET_CPU_PPC 0
#define TARGET_RT_64_BIT 1
#define TARGET_RT_LITTLE_ENDIAN 1
#define TARGET_RT_BIG_ENDIAN 0
#elif defined(__x86_64__)
#define TARGET_CPU_ARM64 0
#define TARGET_CPU_ARM 0
#define TARGET_CPU_X86_64 1
#define TARGET_CPU_X86 0
#define TARGET_CPU_PPC64 0
#define TARGET_CPU_PPC 0
#define TARGET_RT_64_BIT 1
#define TARGET_RT_LITTLE_ENDIAN 1
#define TARGET_RT_BIG_ENDIAN 0
#elif defined(__i386__)
#define TARGET_CPU_ARM64 0
#define TARGET_CPU_ARM 0
#define TARGET_CPU_X86_64 0
#define TARGET_CPU_X86 1
#define TARGET_CPU_PPC64 0
#define TARGET_CPU_PPC 0
#define TARGET_RT_64_BIT 0
#define TARGET_RT_LITTLE_ENDIAN 1
#define TARGET_RT_BIG_ENDIAN 0
#elif defined(__ppc64__) || defined(__powerpc64__)
#define TARGET_CPU_ARM64 0
#define TARGET_CPU_ARM 0
#define TARGET_CPU_X86_64 0
#define TARGET_CPU_X86 0
#define TARGET_CPU_PPC64 1
#define TARGET_CPU_PPC 0
#define TARGET_RT_64_BIT 1
#if defined(__LITTLE_ENDIAN__)
#define TARGET_RT_LITTLE_ENDIAN 1
#define TARGET_RT_BIG_ENDIAN 0
#else
#define TARGET_RT_LITTLE_ENDIAN 0
#define TARGET_RT_BIG_ENDIAN 1
#endif
#elif defined(__ppc__) || defined(__powerpc__)
#define TARGET_CPU_ARM64 0
#define TARGET_CPU_ARM 0
#define TARGET_CPU_X86_64 0
#define TARGET_CPU_X86 0
#define TARGET_CPU_PPC64 0
#define TARGET_CPU_PPC 1
#define TARGET_RT_64_BIT 0
#if defined(__LITTLE_ENDIAN__)
#define TARGET_RT_LITTLE_ENDIAN 1
#define TARGET_RT_BIG_ENDIAN 0
#else
#define TARGET_RT_LITTLE_ENDIAN 0
#define TARGET_RT_BIG_ENDIAN 1
#endif
#else
#error "unsupported target architecture"
#endif

#define TARGET_RT_MAC_CFM 0
#define TARGET_RT_MAC_MACHO 1
#define TARGET_CPU_MIPS 0
#define TARGET_CPU_SPARC 0
#define TARGET_CPU_ALPHA 0

#endif
