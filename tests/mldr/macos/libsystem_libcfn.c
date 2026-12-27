/* SPDX-License-Identifier: GPL-3.0-only */
/* Probe of libsystem_libcfn.sh: the libc functions objc4's clients need (directories, readlink, time, setlocale, sscanf, memset_pattern16),
 * run as a guest and as a host program (-DHOST); every `pub.` line must be identical. D:dir names a scratch tree the sh prepared. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
extern void _exit(int);

static const char *dir;

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void list(const char *name, const char *sub, int verbose)
{
	char path[600];
	snprintf(path, sizeof path, "%s/%s", dir, sub);
	DIR *d = opendir(path);
	if (!d) { printf("pub.%s=open failed %d\n", name, errno); return; }
	static char *names[400];
	int n = 0;
	for (struct dirent *e = readdir(d); e && n < 400; e = readdir(d)) {
		char buf[1100];
		snprintf(buf, sizeof buf, "%s/%d", e->d_name, e->d_type);
		names[n++] = strdup(buf);
	}
	qsort(names, (size_t)n, sizeof names[0], cmp);
	printf("pub.%s=%d", name, n);
	unsigned long sum = 0;
	for (int i = 0; i < n; i++) {
		if (verbose) printf(",%s", names[i]);
		for (const char *c = names[i]; *c; c++) sum = sum * 31 + (unsigned char)*c;
		free(names[i]);
	}
	printf(",%lx\n", sum);
	printf("pub.%s_closedir=%d\n", name, closedir(d));
}

static void dirent_cases(void)
{
	list("readdir_small", "small", 1);
	list("readdir_big", "big", 0); /* 300 files: more than one getdirentries call */
	DIR *d;
	char path[600];
	int fd0 = open("/dev/null", O_RDONLY);
	close(fd0);
	snprintf(path, sizeof path, "%s/small", dir);
	d = opendir(path);
	closedir(d);
	int fd1 = open("/dev/null", O_RDONLY);
	printf("pub.closedir_frees_fd=%d\n", fd1 == fd0);
	close(fd1);
	errno = 0; d = opendir("/nonexistent/dir");
	printf("pub.opendir_missing=%d,%d\n", d == 0, errno);
	snprintf(path, sizeof path, "%s/small/a", dir);
	errno = 0; d = opendir(path);
	printf("pub.opendir_file=%d,%d\n", d == 0, errno);
	char link[600], buf[64];
	snprintf(link, sizeof link, "%s/small/lnk", dir);
	long n = readlink(link, buf, sizeof buf);
	printf("pub.readlink=%ld,%.*s\n", n, n > 0 ? (int)n : 0, buf);
	memset(buf, 'x', sizeof buf);
	n = readlink(link, buf, 3);
	printf("pub.readlink_short=%ld,%.4s\n", n, buf); /* cut at 3 bytes, no terminator */
	errno = 0; n = readlink(path, buf, sizeof buf);
	printf("pub.readlink_notlink=%ld,%d\n", n, errno);
	errno = 0; n = readlink("/nonexistent/x", buf, sizeof buf);
	printf("pub.readlink_missing=%ld,%d\n", n, errno);
}

static int entries(const char *path)
{
	DIR *d = opendir(path);
	int n = 0;
	if (!d) return -1;
	while (readdir(d)) n++;
	closedir(d);
	return n;
}

/* Guest only, under launch --vchroot: V:path names a host directory outside the root, which the guest's opendir must not reach. */
static void vchroot_cases(const char *outside)
{
	DIR *d;
	printf("vc.inside=%d\n", entries("/vt") - 2);
	errno = 0; d = opendir(outside);
	printf("vc.outside=%d,%d\n", d == 0, errno);
	printf("vc.dotdot=%d\n", entries("/") > 0 && entries("/") == entries("/.."));
}

int main(int argc, char **argv)
{
	for (int i = 1; i < argc; i++) if (argv[i][0] == 'V' && argv[i][1] == ':') { vchroot_cases(argv[i] + 2); fflush(stdout); _exit(0); }
	for (int i = 1; i < argc; i++) if (argv[i][0] == 'D' && argv[i][1] == ':') dir = argv[i] + 2;
	if (!dir) { printf("no D: argument\n"); return 2; }
	dirent_cases();
	fflush(stdout);
#ifndef HOST
	_exit(0);
#endif
	return 0;
}
