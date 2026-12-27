/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LS_CRT_EXTERNS_H
#define LS_CRT_EXTERNS_H
struct mach_header_64;
#ifdef __cplusplus
extern "C" {
#endif
char ***_NSGetArgv(void);
int *_NSGetArgc(void);
char ***_NSGetEnviron(void);
char **_NSGetProgname(void);
struct mach_header_64 *_NSGetMachExecuteHeader(void);
#ifdef __cplusplus
}
#endif
#endif
