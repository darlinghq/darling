/* SPDX-License-Identifier: GPL-3.0-only */
/* The guest of prefix_start.sh's real-engine row: prints the login name of its own uid from the passwd file named by argv[1] (our
 * libSystem has no getpwuid, so it reads the file the launcher wrote) and every entry of its environment, one per line. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char ***_NSGetEnviron(void);
extern unsigned int getuid(void);

int main(int argc, char **argv)
{
	char line[512];
	int found = 0;
	FILE *f = argc > 1 ? fopen(argv[1], "r") : NULL;

	if (!f) return 2;
	while (!found && fgets(line, sizeof line, f)) {
		char *name = line, *uid = strchr(line, ':');
		if (uid && (uid = strchr(uid + 1, ':')) && (unsigned long) atol(uid + 1) == (unsigned long) getuid()) {
			name[strcspn(name, ":")] = '\0';
			printf("login %s\n", name);
			found = 1;
		}
	}
	fclose(f);
	if (!found) return 3;
	for (char **e = *_NSGetEnviron(); e && *e; e++) printf("env %s\n", *e);
	return 0;
}
