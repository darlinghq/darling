/* SPDX-License-Identifier: GPL-3.0-only */
/* hostlib_guest.c as a native program: the functions are libtrivial's own, and there are no bridge cases. This is
 * where the golden comes from. */
#include <unistd.h>
#define HG_IMPORT(ret, name, args) extern ret name args
#define TH(name) name
static void hg_write(int fd, const void *p, unsigned n) { (void)!write(fd, p, n); }
