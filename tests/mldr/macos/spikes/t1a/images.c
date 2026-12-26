/* SPDX-License-Identifier: GPL-3.0-only */
/* T1a test images. Built twice: -DIMG_A (calls B through a pointer) and -DIMG_B (writes). Static, no libSystem. */
#include "sys.h"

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
