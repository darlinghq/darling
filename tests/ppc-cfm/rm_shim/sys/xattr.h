/* SPDX-License-Identifier: GPL-3.0-only */
/* Darwin's getxattr, which ResourcesImpl.cpp calls with six arguments (Linux's has four), under a name of the test's own: it
   answers from a table of the test (check_rm_real.cpp) instead of from the file system */
#ifndef RM_SHIM_XATTR_H
#define RM_SHIM_XATTR_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

extern "C" ssize_t cfm_test_getxattr(const char *path, const char *name, void *value, size_t size, uint32_t position, int options);
extern "C" int cfm_test_setxattr(const char *path, const char *name, const void *value, size_t size, uint32_t position, int options);
extern "C" int cfm_test_removexattr(const char *path, const char *name, int options);
#define getxattr cfm_test_getxattr
#define setxattr cfm_test_setxattr
#define removexattr cfm_test_removexattr

#endif
