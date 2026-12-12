/* SPDX-License-Identifier: GPL-3.0-only */
/* ppc guest: prints through the private libSystem. Usage: hello [STATUS|ebadf]: exit with the decimal STATUS
 * (default 0), or with the errno of a write to fd 99. */
#include "sys_ppc.h"

int main(int argc, char **argv)
{
	static const char msg[] = "hello from the ppc guest\n";
	if (write(1, msg, sizeof msg - 1) != (long)(sizeof msg - 1)) exit(3);
	if (argc > 1 && argv[1][0] == 'e') {
		if (write(99, msg, 1) != -1) exit(4);
		exit(*__error());
	}
	int code = 0;
	if (argc > 1) for (const char *p = argv[1]; *p >= '0' && *p <= '9'; p++) code = code * 10 + (*p - '0');
	exit(code);
	return 0;
}
