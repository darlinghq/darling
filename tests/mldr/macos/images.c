/* SPDX-License-Identifier: GPL-3.0-only */
/* Mapper test images, one source for both arches. Built with -DIMG_A (calls B through a pointer),
 * -DIMG_B (writes) or -DIMG_T (reads a byte range handed in by the driver and reports whether it is zero). */
#include "sys_host.h"

#ifdef IMG_B
static long counter = 41; /* writable data segment */
void b_entry(const char *msg, long n)
{
	sys_write(1, msg, n);
	counter++;
	if (counter == 42) sys_write(1, "b data ok\n", 10);
	else sys_write(1, "b data BAD\n", 11);
}
#endif

#ifdef IMG_A
static char msg[] = "A data ok\n"; /* writable data */
void a_entry(void (*b)(const char *, long))
{
	msg[0] = 'a';
	b(msg, sizeof(msg) - 1);
}
#endif

#ifdef IMG_T
static volatile char data_marker = 1; /* keeps a non-empty __DATA segment in the file */
/* ro: __DATA was made read-only, so a kernel write into it must fail with EFAULT */
void t_entry(const volatile unsigned char *p, long n, long ro)
{
	int zero = 1, readonly = 1;
	if (data_marker != 1) zero = 0; /* read only: the tail_ro variant makes __DATA read-only */
	for (long i = 0; i < n; i++)
		if (p[i]) zero = 0;
	if (ro) {
		long fd = sys_open("/dev/zero", 0);
		readonly = fd >= 0 && sys_read(fd, (void *)p, 1) == -14;
	}
	if (!zero) sys_write(1, "tail NOT zero\n", 14);
	else if (!readonly) sys_write(1, "tail NOT read-only\n", 19);
	else sys_write(1, "tail zero ok\n", 13);
}
#endif
