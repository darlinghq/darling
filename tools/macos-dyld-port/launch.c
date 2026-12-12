/* SPDX-License-Identifier: GPL-3.0-only */
/* Starts a guest dyld like the Darwin kernel. Usage: launch [--root DIR] DYLD PROGRAM [ARG...]; guest env is ours minus DYLD_*, plus GUEST_X=v as X=v.
 * --root sets DYLD_ROOT_PATH to DIR as the kernel names it: the only place dyld may load from. */
#include <stddef.h>
#include "../../src/startup/mldr-macos/macho_map.h"
#include "../../src/startup/mldr-macos/sys_host.h"

#define STACK_SIZE (1ul << 20)
#define F_GETPATH 50
#define PATH_MAX 1024

static int has_prefix(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static size_t slen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }

/* the absolute path of PATH: the kernel's answer to F_GETPATH on an open descriptor */
static const char *abs_path(const char *path, char *out)
{
	long fd = sys_open(path, 0);
	if (fd < 0) macho_die("open program failed");
	if (sys_call6(92 /* fcntl */, fd, F_GETPATH, (long)out, 0, 0, 0) < 0) macho_die("F_GETPATH failed");
	sys_close(fd);
	return out;
}

/* copies S into the string area */
static char *put(char **at, char *end, const char *s)
{
	size_t n = slen(s) + 1;
	if ((size_t)(end - *at) < n) macho_die("argument strings too large");
	char *d = *at;
	for (size_t j = 0; j < n; j++) d[j] = s[j];
	*at += n;
	return d;
}

static uint64_t text_base(const struct macho_image *img)
{
	for (int i = 0; i < img->nsegs; i++)
		if (img->segs[i].mapped && img->segs[i].fileoff == 0 && img->segs[i].filesize) return img->segs[i].vmaddr;
	macho_die("no segment at file offset 0");
}

long start(long argc, char **argv)
{
	char **envp = argv + argc + 1;
	long nenv = 0;
	while (envp[nenv]) nenv++;
	const char *root = 0;
	if (argc > 2 && same(argv[1], "--root")) { root = argv[2]; argv += 2; argc -= 2; }
	if (argc < 3) macho_die("usage: launch [--root DIR] DYLD PROGRAM [ARG...]");

	static struct macho_image dyld, prog;
	macho_map_image(argv[1], &dyld);
	macho_map_image(argv[2], &prog);

	long gargc = argc - 2;
	static char apple[PATH_MAX + 16] = "executable_path=";
	abs_path(argv[2], apple + 16);
	static char rootvar[PATH_MAX + 16] = "DYLD_ROOT_PATH=";
	if (root) {
		abs_path(root, rootvar + 15); /* the kernel's name: dyld compares paths as strings */
		for (const char *c = rootvar + 15; *c; c++) if (*c == ':') macho_die("root contains a colon"); /* a symlink can bring one in */
		if (same(rootvar + 15, "/")) macho_die("root is /");
	}

	/* one region: the vector at its middle (sp+8 is 16-aligned at program entry), the strings in its top 32 KiB (a larger environment is refused) */
	long r = sys_mmap(0, STACK_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (r < 0 && r > -4096) macho_die("stack mmap failed");
	if (sys_mprotect((void *)r, 0x4000, 0) < 0) macho_die("guard page failed"); /* the stack grows down from the middle */
	char **vec = (char **)(r + STACK_SIZE / 2 + 8);
	char *str = (char *)r + STACK_SIZE - 0x8000, *str_end = (char *)r + STACK_SIZE;
	if (2 + (gargc + 1) + (nenv + 2) + 2 > 0x2000) macho_die("too many arguments");
	long k = 0;
	vec[k++] = (char *)text_base(&prog);
	vec[k++] = (char *)gargc;
	for (long i = 0; i < gargc; i++) vec[k++] = put(&str, str_end, argv[2 + i]);
	vec[k++] = 0;
	if (root) vec[k++] = put(&str, str_end, rootvar);
	for (long i = 0; i < nenv; i++) {
		if (has_prefix(envp[i], "DYLD_")) continue;
		if (has_prefix(envp[i], "GUEST_DYLD_ROOT_PATH=") || has_prefix(envp[i], "GUEST_DYLD_PATHS_ROOT=")) macho_die("the root is set only by --root");
		vec[k++] = put(&str, str_end, has_prefix(envp[i], "GUEST_") ? envp[i] + 6 : envp[i]);
	}
	vec[k++] = 0;
	vec[k++] = put(&str, str_end, apple);
	vec[k++] = 0;

	__asm__ volatile("mov sp, %0\n\tbr %1" :: "r"(vec), "r"(dyld.entry) : "memory");
	__builtin_unreachable();
}
