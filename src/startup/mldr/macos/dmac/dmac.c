// SPDX-License-Identifier: GPL-3.0-only
// dmac run: reads the Mach-O slices of PROG (or of a .app bundle's executable), picks the engine, and execs it
// (same PID, engine status is ours).
#include "dmac_bundle.h"
#include "dmac_pick.h"
#include "fat_slice.h"
#include "macos/host/ha_cpu.h"
#include "macos/host/ha_emu.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef DMAC_DEFAULT_ENGINES
#define DMAC_DEFAULT_ENGINES "build-macos"
#endif

// the guest arch this host runs in-process; every other one needs an emulator host
#define DMAC_NATIVE (HA_EMU_NATIVE_GUEST == HA_GUEST_ARM64 ? DMAC_ARM64 : DMAC_X86_64)

enum { E_USAGE = 64, E_UNRUNNABLE = 65, E_MALFORMED = 66, E_NO_ENGINE = 67, E_NO_PROG = 68, E_EXEC = 69, E_BUNDLE = 71 }; // 70 is the engines' own fault status

static int die(int code, const char *fmt, const char *a, const char *b)
{
	fprintf(stderr, "dmac: ");
	fprintf(stderr, fmt, a, b);
	fputc('\n', stderr);
	return code;
}

static int usage(const char *why)
{
	return die(E_USAGE, "%s\nusage: dmac run [--arch arm64|x86_64|i386|ppc] [--engines DIR] [--root DIR] [--libsystem DYLIB] [--alarm S] [--print-engine] PROG [ARG...]", why, "");
}

static const char *not_found(const struct dmac_engine *e, char *buf, size_t n)
{
	if (e->build) snprintf(buf, n, "not found (build it with %s)", e->build);
	else snprintf(buf, n, "not found (no script builds it on this %s host yet)", HA_CPU_NAME);
	return buf;
}

int main(int argc, char **argv)
{
	const char *engines = getenv("DMAC_ENGINES"), *root = NULL, *libsys = NULL, *alarm = NULL;
	enum dmac_arch forced = DMAC_AUTO;
	int print = 0, i = 2;

	if (!engines || !*engines) engines = DMAC_DEFAULT_ENGINES;
	if (argc < 2 || strcmp(argv[1], "run") != 0) return usage("first argument must be 'run'");
	for (; i < argc && strncmp(argv[i], "--", 2) == 0; i++) {
		const char *o = argv[i], **dst = NULL;
		if (strcmp(o, "--print-engine") == 0) { print = 1; continue; }
		if (strcmp(o, "--engines") == 0) dst = &engines;
		else if (strcmp(o, "--root") == 0) dst = &root;
		else if (strcmp(o, "--libsystem") == 0) dst = &libsys;
		else if (strcmp(o, "--alarm") == 0) dst = &alarm;
		else if (strcmp(o, "--arch") != 0)
			return die(E_USAGE, "unknown option %s (a PROG may not start with --)\nusage: dmac run [options] PROG [ARG...]", o, "");
		if (i + 1 >= argc) return die(E_USAGE, "%s needs a value", o, "");
		if (!dst) {
			forced = dmac_arch_from_name(argv[++i]);
			if (forced == DMAC_AUTO) return die(E_USAGE, "unknown --arch %s", argv[i], "");
		} else *dst = argv[++i];
	}
	if (i >= argc) return usage("missing PROG");
	const char *prog = argv[i];
	char exe[PATH_MAX], why[PATH_MAX + 256];
	if (dmac_is_bundle(prog)) {
		if (dmac_bundle_resolve(prog, exe, sizeof exe, why, sizeof why)) return die(E_BUNDLE, "%s%s", why, "");
		prog = argv[i] = exe;
	}

	int fd = open(prog, O_RDONLY);
	struct stat st;
	if (fd < 0 || fstat(fd, &st) != 0) return die(E_NO_PROG, "%s: %s", prog, strerror(errno));
	uint8_t hdr[MLDR_FAT_MAX_HEADER], sh[32];
	ssize_t got = read(fd, hdr, sizeof hdr);
	if (got < 0) return die(E_NO_PROG, "%s: %s", prog, strerror(errno));

	struct dmac_choice c;
	int rc = dmac_pick(hdr, (size_t)got, (uint64_t)st.st_size, DMAC_NATIVE, forced, &c);
	if (rc == 0 && c.offset) {
		ssize_t n = pread(fd, sh, sizeof sh, (off_t)c.offset);
		size_t have = n < 0 ? 0 : (size_t)n;
		rc = dmac_check_slice(&c, sh, have < c.size ? have : (size_t)c.size);
	}
	if (rc) return die(rc, "%s: %s", prog, c.msg);
	close(fd);

	const struct dmac_engine *e = dmac_engine_for(DMAC_NATIVE, c.arch);
	if (!e) {
		struct dmac_choice other;
		int len = snprintf(why, sizeof why, "no engine runs %s programs on this %s host yet", dmac_arch_name(c.arch), HA_CPU_NAME);
		for (enum dmac_arch a = DMAC_ARM64; c.offset && !forced && a <= DMAC_PPC; a++) // another slice that would run
			if (dmac_engine_for(DMAC_NATIVE, a) && dmac_pick(hdr, (size_t)got, (uint64_t)st.st_size, DMAC_NATIVE, a, &other) == 0) {
				snprintf(why + len, sizeof why - (size_t)len, " (--arch %s picks its %s slice)", dmac_arch_name(a), dmac_arch_name(a));
				break;
			}
		return die(E_NO_ENGINE, "%s: %s", prog, why);
	}
	int native = e->dyld != NULL;
	if (native && (libsys || alarm)) return die(E_USAGE, "%s is not accepted for a native (%s) program", libsys ? "--libsystem" : "--alarm", dmac_arch_name(c.arch));
	if (!native && root) return die(E_USAGE, "--root is only accepted for a native (%s) program, this one is %s", dmac_arch_name(DMAC_NATIVE), dmac_arch_name(c.arch));

	char *av[16], path[4096], dyld[4096];
	int n = 0;
	snprintf(path, sizeof path, "%s/%s", engines, e->path);
	av[n++] = path;
	if (e->mode) { av[n++] = "--mode"; av[n++] = (char *)e->mode; }
	if (root) { av[n++] = "--root"; av[n++] = (char *)root; }
	if (native) {
		snprintf(dyld, sizeof dyld, "%s/%s", engines, e->dyld);
		av[n++] = dyld;
	}
	if (libsys) { av[n++] = "--libsystem"; av[n++] = (char *)libsys; }
	if (alarm) { av[n++] = "--alarm"; av[n++] = (char *)alarm; }
	char **eargv = calloc((size_t)(argc + 16), sizeof *eargv);
	if (!eargv) return die(E_EXEC, "out of memory%s%s", "", "");
	memcpy(eargv, av, (size_t)n * sizeof *av);
	for (int k = i; k < argc; k++) eargv[n++] = argv[k];
	eargv[n] = NULL;

	if (print) {
		printf("arch %s\n", dmac_arch_name(c.arch));
		for (int k = 0; k < n; k++) printf("arg %s\n", eargv[k]);
		if (!native && !alarm) printf("note: the engine's default alarm is 10 s (exit 70)\n");
		return 0;
	}
	if (access(path, F_OK) != 0) return die(E_NO_ENGINE, "engine %s %s", path, not_found(e, why, sizeof why));
	if (native && access(dyld, F_OK) != 0) return die(E_NO_ENGINE, "dyld %s %s", dyld, not_found(e, why, sizeof why));
	execv(path, eargv);
	return die(E_EXEC, "exec %s: %s", path, strerror(errno));
}
