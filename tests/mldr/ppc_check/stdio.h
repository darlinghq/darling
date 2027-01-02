// Hand-written, NOT the SDK's: the toolchain's sysroot stage needs the submodules libc and xnu, which are not checked out here.
// Just enough of the C library for tests/mldr/m68kb_ppc_check.sh: the declarations that the guest sources use, so that they
// compile to real PowerPC objects without a PowerPC C library in the tree. Not the real headers: do not use for anything else.
#ifndef PPC_CHECK_STDIO_H
#define PPC_CHECK_STDIO_H
typedef struct ppc_check_file FILE;
extern FILE *__stderrp;  // as Darwin's stdio.h has it: stderr is a macro for this symbol
#define stderr __stderrp
int fprintf(FILE *, const char *, ...) __attribute__((format(printf, 2, 3)));
int snprintf(char *, __SIZE_TYPE__, const char *, ...) __attribute__((format(printf, 3, 4)));
#endif
