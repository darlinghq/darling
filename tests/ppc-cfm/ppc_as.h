/* SPDX-License-Identifier: GPL-3.0-only */
/* The assembler of the ppc toolchain as an oracle for the words of our own PowerPC code: $DARLING_PPC_TOOLCHAIN/bin/
   powerpc-apple-darwin8-as, else the one on PATH, run on a source file, and the bytes of the __text section of its object read
   back. Only our own sources go in and our own object comes out. Plain C for the host. */
#ifndef PPC_AS_H
#define PPC_AS_H

#include <limits.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static inline uint32_t ppc_as_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* The assembler: NULL if DARLING_PPC_TOOLCHAIN names a directory that has none */
static inline const char *ppc_as_find(char *buf, size_t cap)
{
	const char *tc = getenv("DARLING_PPC_TOOLCHAIN");

	if (tc != NULL && *tc != 0) {
		snprintf(buf, cap, "%s/bin/powerpc-apple-darwin8-as", tc);
		return access(buf, X_OK) == 0 ? buf : NULL;
	}
	return "powerpc-apple-darwin8-as";
}

/* The bytes of the __text section of a 32-bit big-endian Mach-O object: its section table is the only part read */
static inline int ppc_as_text_of(const uint8_t *o, size_t len, const uint8_t **text, uint32_t *size)
{
	uint32_t ncmds, off = 28, c;

	if (len < 28 || ppc_as_be32(o) != 0xFEEDFACEu)
		return 0;
	ncmds = ppc_as_be32(o + 16);
	for (c = 0; c < ncmds && off + 8 <= len; c++) {
		uint32_t cmd = ppc_as_be32(o + off), cmdsize = ppc_as_be32(o + off + 4), n, s;

		if (cmd == 1 && off + 56 <= len) {  /* LC_SEGMENT */
			n = ppc_as_be32(o + off + 48);
			for (s = 0; s < n && off + 56 + (s + 1) * 68 <= len; s++) {
				const uint8_t *sec = o + off + 56 + s * 68;

				if (strncmp((const char *)sec, "__text", 16) == 0
					&& ppc_as_be32(sec + 40) + (size_t)ppc_as_be32(sec + 36) <= len) {
					*text = o + ppc_as_be32(sec + 40);
					*size = ppc_as_be32(sec + 36);
					return 1;
				}
			}
		}
		if (cmdsize < 8)
			return 0;
		off += cmdsize;
	}
	return 0;
}

/* Assembles the file at src: 1 and its __text bytes in out (cap bytes at most; *size is their number), 0 if there is no
   assembler, -1 if it failed or the text does not fit. */
static inline int ppc_assemble_file(const char *src, uint8_t *out, size_t cap, size_t *size)
{
	char as[PATH_MAX], dir[PATH_MAX], obj[PATH_MAX + 8];
	uint8_t object[8192];
	const uint8_t *text;
	uint32_t n;
	FILE *f;
	size_t got;
	pid_t pid;
	int status = 0, rc = -1;
	const char *tmp = getenv("TMPDIR");
	char *argv[7];

	if (snprintf(dir, sizeof dir, "%s/ppc_as_XXXXXX", tmp != NULL && *tmp != 0 ? tmp : "/tmp") >= (int)sizeof dir
		|| mkdtemp(dir) == NULL)
		return -1;
	snprintf(obj, sizeof obj, "%s/t.o", dir);
	argv[0] = (char *)(uintptr_t)ppc_as_find(as, sizeof as);
	if (argv[0] == NULL) {
		rc = 0;
		goto out;
	}
	argv[1] = "-arch"; argv[2] = "ppc"; argv[3] = "-o"; argv[4] = obj; argv[5] = (char *)(uintptr_t)src; argv[6] = NULL;
	if (posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ) != 0) {
		rc = 0;  /* not on PATH */
		goto out;
	}
	if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
		goto out;
	f = fopen(obj, "rb");
	if (f == NULL)
		goto out;
	got = fread(object, 1, sizeof object, f);
	fclose(f);
	if (ppc_as_text_of(object, got, &text, &n) && n <= cap) {
		memcpy(out, text, n);
		*size = n;
		rc = 1;
	}
out:
	unlink(obj);
	rmdir(dir);
	return rc;
}

/* The same for source text that is not in a file yet */
static inline int ppc_assemble_text(const char *source, uint8_t *out, size_t cap, size_t *size)
{
	char dir[PATH_MAX], src[PATH_MAX + 8];
	const char *tmp = getenv("TMPDIR");
	FILE *f;
	int rc = -1;

	if (snprintf(dir, sizeof dir, "%s/ppc_src_XXXXXX", tmp != NULL && *tmp != 0 ? tmp : "/tmp") >= (int)sizeof dir
		|| mkdtemp(dir) == NULL)
		return -1;
	snprintf(src, sizeof src, "%s/t.s", dir);
	f = fopen(src, "w");
	if (f != NULL && fputs(source, f) >= 0 && fclose(f) == 0)
		rc = ppc_assemble_file(src, out, cap, size);
	unlink(src);
	rmdir(dir);
	return rc;
}

#endif
