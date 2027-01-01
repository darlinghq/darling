/* SPDX-License-Identifier: GPL-3.0-only */
/* optprobe: prints what getopt returns for OPTSTRING over the remaining arguments. Corpus program. Usage: optprobe [--reset-at-2] OPTSTRING [arg ...] */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	int c;
	if (argc > 2 && !strcmp(argv[1], "--reset-at-2")) { argv++; argc--; optind = 2; optreset = 1; } /* optreset keeps optind */
	if (argc < 2) return 2;
	while ((c = getopt(argc - 1, argv + 1, argv[1])) != -1)
		printf("c %d optind %d optopt %d optarg %s\n", c, optind, optopt, optarg ? optarg : "(null)");
	printf("end optind %d\n", optind);
	return 0;
}
