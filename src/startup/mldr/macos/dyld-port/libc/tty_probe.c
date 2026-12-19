/* SPDX-License-Identifier: GPL-3.0-only */
/* Run on a pseudo terminal by pty_run.py: isatty and the stdio buffering policy (line buffered on a terminal, stderr unbuffered). */
#include <stdio.h>
#include <unistd.h>

int main(void)
{
	printf("isatty %d %d %d\n", isatty(0), isatty(1), isatty(2));
	printf("buffered?");
	write(1, "[direct write A]\n", 17);
	printf("line\n");
	write(1, "[direct write B]\n", 17);
	fprintf(stderr, "[stderr]\n");
	printf("tail without newline");
	write(1, "[direct write C]\n", 17);
	return 0;
}
