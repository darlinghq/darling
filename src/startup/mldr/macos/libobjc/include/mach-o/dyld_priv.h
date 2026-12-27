/* SPDX-License-Identifier: GPL-3.0-only */
/* The private libSystem's mach-o/dyld_priv.h plus the SDK-version constants objc4 passes to dyld_program_sdk_at_least. Platform 1 is
 * macOS; an os-version set has platform 0xffffffff and the set's code in the version, as libsystem_dyld_objc.c reads it. */
#ifndef LS_OBJC_MACHO_DYLD_PRIV_H
#define LS_OBJC_MACHO_DYLD_PRIV_H
#include_next <mach-o/dyld_priv.h>
#define dyld_platform_version_macOS_10_11 ((dyld_build_version_t){ 1, 0x000a0b00 })
#define dyld_platform_version_macOS_10_12 ((dyld_build_version_t){ 1, 0x000a0c00 })
#define dyld_platform_version_macOS_10_13 ((dyld_build_version_t){ 1, 0x000a0d00 })
/* objc4 ORs these with the macOS one; a macOS program has no SDK on the other platforms */
#define dyld_platform_version_iOS_10_0 ((dyld_build_version_t){ 2, 0x000a0000 })
#define dyld_platform_version_tvOS_10_0 ((dyld_build_version_t){ 3, 0x000a0000 })
#define dyld_platform_version_watchOS_3_0 ((dyld_build_version_t){ 4, 0x00030000 })
#define dyld_platform_version_bridgeOS_2_0 ((dyld_build_version_t){ 5, 0x00020000 })
#define dyld_fall_2018_os_versions ((dyld_build_version_t){ 0xffffffffu, 0x007e20901u })
#define dyld_fall_2020_os_versions ((dyld_build_version_t){ 0xffffffffu, 0x007e40901u })
#endif
