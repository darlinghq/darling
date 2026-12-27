/* SPDX-License-Identifier: GPL-3.0-only */
/* Private vchroot path remap for libSystem.B.dylib. Hidden symbols only so the dylib export set stays unchanged. */
#ifndef MACMLDR_LIBSYSTEM_VCHROOT_H
#define MACMLDR_LIBSYSTEM_VCHROOT_H

#define VCHROOT_MAX 1024
#define VCHROOT_MAX_SYMLINKS 32

#if defined(__GNUC__) || defined(__clang__)
#define VCHROOT_HIDDEN __attribute__((visibility("hidden")))
#else
#define VCHROOT_HIDDEN
#endif

VCHROOT_HIDDEN void libsystem_vchroot_init(char **apple);
VCHROOT_HIDDEN int vchroot_active(void);
VCHROOT_HIDDEN int vchroot_unexpand(const char *host, char *out, unsigned long cap);
VCHROOT_HIDDEN void libsystem_vchroot_strip(char *path);
VCHROOT_HIDDEN long __libsystem_vchroot_open_raw(const char *path, int flags, unsigned int mode);

#ifdef VCHROOT_HOST_UNIT
int vchroot_test_set_root(const char *root);
int vchroot_test_resolve(const char *path, int follow_last, int allow_dev, int dirfd, char *out, unsigned long cap, int *errp);
#endif

#endif
