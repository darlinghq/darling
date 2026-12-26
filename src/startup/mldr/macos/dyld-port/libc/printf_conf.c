/* SPDX-License-Identifier: GPL-3.0-only */
/* printf conformance: every format below prints through printf and snprintf; the output is diffed against the host's libc. */
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int wrap(char *buf, size_t n, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int r = vsnprintf(buf, n, fmt, ap);
	va_end(ap);
	return r;
}

#define T(...) do { char b[256]; int r = snprintf(b, sizeof b, __VA_ARGS__); printf("[%s] %d\n", b, r); printf(__VA_ARGS__); printf("|\n"); } while (0)

int main(void)
{
	T("%d %i %u", -42, 42, 4000000000u);
	T("%x %X %o %#x %#X %#o", 48879, 48879, 511, 255, 255, 8);
	T("%c%c%c", 'a', 'b', 'c');
	T("%s|%10s|%-10s|%.3s|%10.3s", "hello", "hello", "hello", "hello", "hello");
	T("%p %p", (void *)0x1234, (void *)0);
	T("%ld %lld %lu %llu", -1234567890123L, -1234567890123456789LL, 1234567890123UL, 18446744073709551615ULL);
	T("%zu %zd %jd %ju %td", (size_t)123456789012, (ssize_t)-5, (intmax_t)-7, (uintmax_t)7, (ptrdiff_t)-9);
	T("%hd %hhd %hu %hhu", (short)-3, (signed char)-4, (unsigned short)65535, (unsigned char)255);
	T("%5d|%-5d|%05d|%+d|% d|%+05d|%-+5d|", 42, 42, 42, 42, 42, 42, 42);
	T("%.5d|%8.5d|%-8.5d|%.0d|", 42, 42, 42, 0);
	T("%d %d %ld %lld", INT_MIN, INT_MAX, LONG_MIN, LLONG_MIN);
	T("%u %lu", UINT_MAX, ULONG_MAX);
	T("%%|%c", '%');
	T("%*d|%-*d|%.*s|%*.*f", 6, 42, 6, 42, 2, "abcdef", 9, 3, 3.14159);
	T("%e %E %f %F %g %G", 12345.6789, 12345.6789, 12345.6789, 12345.6789, 12345.6789, 12345.6789);
	T("%.0f %.1f %.2f %.10f", 2.5, 0.05, 1.005, 1.0 / 3);
	T("%e %g %g %g", 0.0, 0.0, 1e-5, 1e20);
	T("%g %g %g %g", 100000.0, 1000000.0, 0.0001, 0.00001);
	T("%10.3f|%-10.3f|%010.3f|%+.3f", 3.14159, 3.14159, 3.14159, 3.14159);
	T("%f %f %f", 1e300, -1e-300, 123456789012345678.0);
	T("%f %e %g", 1.0 / 0.0, -1.0 / 0.0, 1.0 / 0.0);
	T("%.3g %.10g %#g %#.3g", 1234.5678, 1234.5678, 1.0, 1.0);
	T("%Lf %Le", (long double)1.5, (long double)2.5);
	T("%5c|%-5c|", 'x', 'y');
	T("%s %s", "", "(a string)");
	T("%08.3f|%+08.3f|% 08.3f", -3.14159, 3.14159, 3.14159);
	T("%x %o", (unsigned)-1, (unsigned)-1);
	T("%lx %llx %lX", 0xdeadbeefcafeUL, 0xdeadbeefcafeULL, 0xabcdefUL);
	T("%.15g %.17g", 0.1, 0.1);
	volatile double zero = 0.0, tiny = 5e-324;
	T("%.0e %e %e %.3e", tiny, tiny, 2.2250738585072014e-308, 1e-320);
	T("%.30f|%.100f", 0.1, 1.0 / 3);
	T("%a %a %A %.2a", 1.0, 0.5, 255.5, 3.14159);
	T("%f %F %e %g %5.1f|%-8.1f|", zero / zero, -(zero / zero), zero / zero, -(zero / zero), zero / zero, zero / zero);
	T("%+f % f %010f|%-10f|", zero / zero, zero / zero, zero / zero, zero / zero);
	T("%f %g %e", -0.0, -zero, -zero);
	T("%s|%10s|%-10s|%.2s|%.0s|", (char *)0, (char *)0, (char *)0, (char *)0, (char *)0);
	T("%.0f %.0f %.0f %.0f %#.0f", 0.5, 1.5, 2.5, 1e15, 3.0);
	T("%5.1f|%-8.2e|%08.2E|%G", -9.96, 1234.5, -1234.5, 1e-10);
	T("%c|%-5d|", 0, 5);
	T("%.3d|%+.3d|% .3d|%#.3o|%#.3x", 7, 7, 7, 7, 7);
	char small[8];
	int r = wrap(small, sizeof small, "%s-%d", "abcdefghij", 12345);
	printf("trunc [%s] %d\n", small, r);
	r = snprintf(NULL, 0, "%d items", 12345);
	printf("size query %d\n", r);
	r = snprintf(small, 1, "xyz");
	printf("size 1 [%s] %d\n", small, r);
	char big[600];
	memset(big, 'z', 590); big[590] = 0;
	r = snprintf(small, sizeof small, "%s", big);
	printf("long arg %d\n", r);
	char *a = NULL;
	r = asprintf(&a, "%s=%d", "answer", 42);
	printf("asprintf [%s] %d\n", a, r);
	free(a);
	fputs("fputs", stdout); fputc('\n', stdout); putchar('c'); putchar('\n'); puts("puts");
	fwrite("fwrite\n", 1, 7, stdout);
	fprintf(stderr, "stderr %d\n", 7);
	return 0;
}
