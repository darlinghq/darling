/* SPDX-License-Identifier: GPL-3.0-only */
/* genv: changes the environment as the options say, in order, and can print it sorted. Corpus program. Usage:
 * genv [-s NAME:VALUE] [-k NAME:VALUE] [-u NAME] [-g NAME] [-d NAME] [-b N] [-B N] [-S] [-p]  (-k keeps an existing value) */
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

/* a second entry for NAME at the end of the environment, which setenv cannot make */
static void duplicate(const char *name)
{
	size_t n = 0, len = strlen(name) + sizeof "=again";
	while (environ[n]) n++;
	char **v = malloc((n + 2) * sizeof *v), *e = malloc(len);
	if (!v || !e) { fputs("genv: out of memory\n", stderr); exit(1); }
	memcpy(v, environ, n * sizeof *v);
	snprintf(e, len, "%s=again", name);
	v[n] = e;
	v[n + 1] = NULL;
	environ = v;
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

/* the program points environ elsewhere, calls setenv and puts the old array back: its entries must still be there */
static void swap_back(void)
{
	static char *other[] = { NULL };
	char **saved, *volatile junk;
	size_t n = 0;
	setenv("G_OURS", "1", 1); /* from here environ is an array setenv made */
	saved = environ;
	while (saved[n]) n++;
	environ = other;
	setenv("G_ELSE", "1", 1);
	environ = saved;
	for (int i = 0; i < 4; i++) junk = calloc(n + 1, sizeof *saved); /* reuses the array if it was freed */
	(void)junk;
}

int main(int argc, char **argv)
{
	int c;
	char name[32], value[32];
	while ((c = getopt(argc, argv, "s:k:u:g:d:b:B:pNS")) != -1) {
		switch (c) {
		case 's': assign(optarg, 1); break;
		case 'k': assign(optarg, 0); break;
		case 'u': errno = 0; printf("unsetenv(\"%s\") = %d, errno %d\n", optarg, unsetenv(optarg), errno); break;
		case 'g': { const char *v = getenv(optarg); printf("%s=%s\n", optarg, v ? v : "(unset)"); break; }
		case 'S': swap_back(); break;
		case 'd': duplicate(optarg); break;
		case 'b': for (int i = 0; i < atoi(optarg); i++) { snprintf(name, sizeof name, "G_B%d", i); snprintf(value, sizeof value, "value %d", i * 7); setenv(name, value, 1); } break;
		case 'B': for (int i = 0; i < atoi(optarg); i += 2) { snprintf(name, sizeof name, "G_B%d", i); unsetenv(name); } break;
		case 'p': dump(); break;
		case 'N': errno = 0; printf("unsetenv(NULL) = %d, errno %d\n", unsetenv(NULL), errno); break;
		default: return 2;
		}
	}
	return 0;
}
