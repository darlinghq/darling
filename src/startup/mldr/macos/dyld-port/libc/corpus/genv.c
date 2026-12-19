/* SPDX-License-Identifier: GPL-3.0-only */
/* genv: changes the environment as the options say, in order, and can print it sorted. Corpus program. Usage:
 * genv [-s NAME:VALUE] [-k NAME:VALUE] [-u NAME] [-g NAME] [-b N] [-B N] [-p]  (-k keeps an existing value) */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void dump(void)
{
	size_t n = 0, m = 0;
	while (environ[n]) n++;
	char **v = malloc((n + 1) * sizeof *v);
	if (!v) { fputs("genv: out of memory\n", stderr); exit(1); }
	for (size_t i = 0; i < n; i++)
		if (strncmp(environ[i], "DYLD_", 5)) v[m++] = environ[i]; /* the launcher adds DYLD_ROOT_PATH; it is not the program's */
	qsort(v, m, sizeof *v, cmp);
	for (size_t i = 0; i < m; i++) printf("%s\n", v[i]);
	printf("%zu entries\n", m);
	free(v);
}

static void assign(const char *arg, int overwrite)
{
	const char *colon = strchr(arg, ':');
	char *name = strndup(arg, colon ? (size_t)(colon - arg) : strlen(arg));
	errno = 0;
	int r = setenv(name, colon ? colon + 1 : "", overwrite);
	printf("setenv(\"%s\", overwrite %d) = %d, errno %d\n", name, overwrite, r, errno);
	free(name);
}

int main(int argc, char **argv)
{
	int c;
	char name[32], value[32];
	while ((c = getopt(argc, argv, "s:k:u:g:b:B:pN")) != -1) {
		switch (c) {
		case 's': assign(optarg, 1); break;
		case 'k': assign(optarg, 0); break;
		case 'u': errno = 0; printf("unsetenv(\"%s\") = %d, errno %d\n", optarg, unsetenv(optarg), errno); break;
		case 'g': { const char *v = getenv(optarg); printf("%s=%s\n", optarg, v ? v : "(unset)"); break; }
		case 'b': for (int i = 0; i < atoi(optarg); i++) { snprintf(name, sizeof name, "G_B%d", i); snprintf(value, sizeof value, "value %d", i * 7); setenv(name, value, 1); } break;
		case 'B': for (int i = 0; i < atoi(optarg); i += 2) { snprintf(name, sizeof name, "G_B%d", i); unsetenv(name); } break;
		case 'p': dump(); break;
		case 'N': errno = 0; printf("unsetenv(NULL) = %d, errno %d\n", unsetenv(NULL), errno); break;
		default: return 2;
		}
	}
	return 0;
}
