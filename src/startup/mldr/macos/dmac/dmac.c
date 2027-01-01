// SPDX-License-Identifier: GPL-3.0-only
// dmac run: reads the Mach-O slices of PROG (or of a .app bundle's executable), picks the engine, and execs it
// (same PID, engine status is ours).
#include "dmac_bundle.h"
#include "dmac_pick.h"
#include "fat_slice.h"
#include "macos/host/ha_cpu.h"
#include "macos/host/ha_emu.h"
#include "macos/launcher/prefix_account.h"
#include "macos/macho_map.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pwd.h>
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

enum { E_USAGE = 64, E_UNRUNNABLE = 65, E_MALFORMED = 66, E_NO_ENGINE = 67, E_NO_PROG = 68, E_EXEC = 69, E_BUNDLE = 71, E_PREFIX = 72 }; // 70 is the engines' own fault status

static int die(int code, const char *fmt, const char *a, const char *b)
{
	fprintf(stderr, "dmac: ");
	fprintf(stderr, fmt, a, b);
	fputc('\n', stderr);
	return code;
}

static int usage(const char *why)
{
	return die(E_USAGE, "%s\nusage: dmac run [--arch arm64|x86_64|i386|ppc] [--engines DIR] [--root DIR [--vchroot] | --prefix DIR [--vchroot]] [--no-vchroot] [--libsystem DYLIB] [--dylib GUEST_PATH=HOST_PATH]... [--alarm S] [--print-engine] PROG [ARG...]", why, "");
}

// An application, started by its bundle or by the program inside it, whatever links lead there.
static int in_app(const char *prog)
{
	char real[PATH_MAX];
	return !realpath(prog, real) || strcasestr(real, ".app/Contents/") != NULL;
}

static const char *not_found(const struct dmac_engine *e, char *buf, size_t n)
{
	if (e->build) snprintf(buf, n, "not found (build it with %s)", e->build);
	else snprintf(buf, n, "not found (no script builds it on this %s host yet)", HA_CPU_NAME);
	return buf;
}

// What fex_host and ppcg_host both refuse in --dylib (and --libsystem, which is the mapping of LIBSYSTEM_GUEST): the guest
// path limit comes from macho_map.h, which both include; the number of mappings is kMaxDylibs in the one and MAX_DYLIBS in the
// other, stated here and compared with both sources by tests/mldr/macos/dmac/argv_test.sh. Whether the host file exists is theirs to say.
#define DMAC_DYLIB_MAX 8
#define LIBSYSTEM_GUEST "/usr/lib/libSystem.B.dylib"

// Returns 0, or 1 with the reason in msg for the first spec the engines would refuse.
static int bad_dylibs(const char *libsys, const char **spec, int n, char *msg, size_t sz)
{
	if (libsys && !*libsys) return snprintf(msg, sz, "--libsystem host path is empty"), 1; // both engines refuse it
	for (int k = 0; k < n; k++) {
		const char *s = spec[k], *eq = strchr(s, '=');
		size_t glen = eq ? (size_t)(eq - s) : 0;
		if (!eq) snprintf(msg, sz, "--dylib expects GUEST_PATH=HOST_PATH, got '%s'", s);
		else if (glen == 0) snprintf(msg, sz, "--dylib guest path is empty in '%s'", s);
		else if (glen >= MACHO_NAME_MAX) snprintf(msg, sz, "--dylib guest path is %zu bytes, the engines take at most %d", glen, MACHO_NAME_MAX - 1);
		else if (s[0] != '/') snprintf(msg, sz, "--dylib guest path must be absolute in '%s'", s);
		else if (!eq[1]) snprintf(msg, sz, "--dylib host path is empty in '%s'", s);
		else if (libsys && glen == strlen(LIBSYSTEM_GUEST) && memcmp(s, LIBSYSTEM_GUEST, glen) == 0)
			snprintf(msg, sz, "--dylib maps %s, which --libsystem already does", LIBSYSTEM_GUEST);
		else if ((libsys ? 1 : 0) + k + 1 > DMAC_DYLIB_MAX)
			snprintf(msg, sz, "too many --dylib mappings (the engines take %d, --libsystem counts as one)", DMAC_DYLIB_MAX);
		else {
			for (int j = 0; j < k; j++) {
				const char *q = strchr(spec[j], '=');
				if (q && (size_t)(q - spec[j]) == glen && memcmp(spec[j], s, glen) == 0) {
					snprintf(msg, sz, "duplicate --dylib mapping for %.*s", (int)glen, s);
					return 1;
				}
			}
			continue;
		}
		return 1;
	}
	return 0;
}

// The engine file at `file` is what will run: its Mach-O slices must hold `want` (see dmac_engine_check). A host tool
// (`macho_only` 0) that cannot be opened for reading, or is not a regular file, is left to execv, which only needs it to be
// executable; the guest dyld is read by the launcher, so it must be readable and regular. The open does not block on a FIFO.
// The read narrows the window between a wrong build and the engine's own error; it does not make the later execv safe
// against a file that changes.
static int engine_file(const char *what, const char *file, enum dmac_arch want, int macho_only, const struct dmac_engine *e)
{
	char w[PATH_MAX + 16], nf[160];
	uint8_t h[MLDR_FAT_MAX_HEADER];
	struct stat st;
	struct dmac_choice c;
	snprintf(w, sizeof w, "%s %s", what, file);
	if (access(file, F_OK) != 0) return die(E_NO_ENGINE, "%s %s", w, not_found(e, nf, sizeof nf));
	int fd = open(file, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd >= 0 && fstat(fd, &st) == 0 && !S_ISREG(st.st_mode)) {
		close(fd);
		return macho_only ? die(E_NO_ENGINE, "%s: not a regular file", w, "") : 0;
	}
	ssize_t got = fd < 0 || fstat(fd, &st) != 0 ? -1 : read(fd, h, sizeof h);
	if (got < 0) return macho_only ? die(E_NO_ENGINE, "%s: %s", w, strerror(errno)) : 0;
	close(fd);
	if (dmac_engine_check(h, (size_t)got, (uint64_t)st.st_size, want, macho_only, &c)) return die(E_NO_ENGINE, "%s: %s", w, c.msg);
	return 0;
}

// 1 when the folder DIR is the one at PATH or one above it (by device and inode), taking the folders by cutting PATH at each
// slash: a step up with ".." would lead from a firmlinked name straight to "/" and skip the folders between. -1 when a folder
// cannot be examined, with errno set.
static int is_or_holds(const struct stat *dir, const char *path)
{
	char p[PATH_MAX];
	snprintf(p, sizeof p, "%s", path);
	for (;;) {
		struct stat st;
		if (stat(p, &st) != 0) return -1;
		if (st.st_dev == dir->st_dev && st.st_ino == dir->st_ino) return 1;
		if (strcmp(p, "/") == 0) return 0;
		char *slash = strrchr(p, '/');
		if (slash == p) p[1] = '\0';
		else *slash = '\0';
	}
}

// 1 when DIR is the home folder HOME names or a folder that holds it, 0 when it is not (or HOME names nothing that exists), -1 when
// that could not be found out, with the reason in why. The folder is known by two names on macOS (/Users/x and
// /System/Volumes/Data/Users/x, joined by a firmlink) and realpath keeps the one it was given, so both are walked.
static int holds_home(const struct stat *dir, const char *home, char *why, size_t sz)
{
	char real[PATH_MAX], bare[PATH_MAX], abs[PATH_MAX];
	int r;
	if (!home || !*home) return 0;
	if (!realpath(home, real)) {
		int e = errno;
		struct stat hs;
		// realpath says ENOENT for a name that opens, such as /.vol/DEV/INO, so only a name that stat cannot find is nothing
		if (e == ENOENT || e == ENOTDIR) {
			if (stat(home, &hs) != 0) {
				if (errno == ENOENT || errno == ENOTDIR) return 0;
				return snprintf(why, sz, "cannot resolve the home folder %s: %s", home, strerror(errno)), -1;
			}
			return snprintf(why, sz, "the home folder %s exists but cannot be resolved to a path", home), -1;
		}
		errno = e;
		return snprintf(why, sz, "cannot resolve the home folder %s: %s", home, strerror(errno)), -1;
	}
	if ((r = is_or_holds(dir, real)) != 0) return r == 1 ? 1 : (snprintf(why, sz, "cannot examine a folder of %s: %s", real, strerror(errno)), -1);
	// the name as given too, made absolute: when the home folder is a link, the folder that holds the link is above it
	if (home[0] == '/') snprintf(abs, sizeof abs, "%s", home);
	else if (!getcwd(abs, sizeof abs) || strlen(abs) + strlen(home) + 2 > sizeof abs) return snprintf(why, sz, "cannot make the home folder %s absolute", home), -1;
	else strcat(strcat(abs, "/"), home);
	if (strcmp(abs, real) != 0 && (r = is_or_holds(dir, abs)) != 0) return r == 1 ? 1 : (snprintf(why, sz, "cannot examine a folder of %s: %s", abs, strerror(errno)), -1);
	int fd = open(real, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0) return snprintf(why, sz, "cannot open the home folder %s: %s", real, strerror(errno)), -1;
#ifdef F_GETPATH_NOFIRMLINK
	int rc = fcntl(fd, F_GETPATH_NOFIRMLINK, bare), err = errno;
#else
	int rc = -1, err = EINVAL;
#endif
	close(fd);
	if (rc != 0) { // no second name to know: the first walk was the whole check
		if (err == EINVAL || err == ENOTSUP || err == ENOTTY) return 0;
		return snprintf(why, sz, "cannot ask for the name of %s without firmlinks: %s", real, strerror(err)), -1;
	}
	if (strcmp(bare, real) == 0) return 0;
	if ((r = is_or_holds(dir, bare)) < 0) return snprintf(why, sz, "cannot examine a folder of %s: %s", bare, strerror(errno)), -1;
	return r;
}

// The home folder of this user's account, into HOME. Returns 0 when it is known, -1 when there is no usable account (the database has
// no entry, or the entry's home folder is empty or not an absolute path), or the error number of a lookup that failed, also a home
// folder that does not fit (a buffer that is too small is retried with a larger one).
static int account_home(char *home, size_t sz)
{
	for (size_t n = 4096; n <= (size_t)1 << 20; n *= 4) {
		struct passwd pw, *res = NULL;
		char *buf = malloc(n);
		int rc;
		if (!buf) return ENOMEM;
		if ((rc = getpwuid_r(getuid(), &pw, buf, n, &res)) == 0) {
			if (!res || !res->pw_dir || res->pw_dir[0] != '/') rc = -1;
			else if (snprintf(home, sz, "%s", res->pw_dir) >= (int)sz) rc = ENAMETOOLONG;
		}
		free(buf);
		if (rc != ERANGE) return rc;
	}
	return ERANGE;
}

// 1 when the folder DIR is a direct child of /Users (by identity, so under both names), 0 when it is not or there is no /Users, -1 if
// that could not be found out.
static int child_of_users(const char *dir)
{
	char up[PATH_MAX];
	struct stat users, parent;
	char *slash;
	if (stat("/Users", &users) != 0) return errno == ENOENT || errno == ENOTDIR ? 0 : -1;
	snprintf(up, sizeof up, "%s", dir);
	if (!(slash = strrchr(up, '/'))) return -1;
	if (slash == up) up[1] = '\0';
	else *slash = '\0';
	if (stat(up, &parent) != 0) return -1;
	return parent.st_dev == users.st_dev && parent.st_ino == users.st_ino;
}

// Resolves the --prefix folder GIVEN into REAL, which is what pfx_prepare and the engine get. The folders of the path are
// resolved once here and opened by name again later, so a folder replaced by a link in between is not caught. Returns 0, or 1
// with the reason in msg.
static int check_prefix(const char *given, const char *root, char *real, char *msg, size_t sz)
{
	char other[PATH_MAX], why[512], acct[PATH_MAX] = "", hr[PATH_MAX];
	const char *home = getenv("HOME");
	struct stat st;
	int known, r;
	// under sudo the account's home is root's and the user's own home would be accepted, to get files of root
	if (getuid() == 0 || geteuid() == 0) return snprintf(msg, sz, "--prefix is not accepted with a real or effective uid of 0: the account's home folder could not protect the user's"), 1;
	if (!realpath(given, real)) return snprintf(msg, sz, "--prefix %s: %s", given, strerror(errno)), 1;
	if (stat(real, &st) != 0 || !S_ISDIR(st.st_mode)) return snprintf(msg, sz, "--prefix %s is not a folder", real), 1;
	known = account_home(acct, sizeof acct);
	// /Users and every folder above it is refused whatever is known about the account; then HOME and the account's home
	const char *homes[3] = { "/Users", home, known == 0 ? acct : NULL };
	for (int k = 0; k < 3; k++) {
		r = holds_home(&st, homes[k], why, sizeof why);
		if (r == 1) return snprintf(msg, sz, k ? "--prefix %s is a home folder or holds one; use a folder inside it" : "--prefix %s is /Users or holds it; use a folder inside a home folder", real), 1;
		if (r < 0) return snprintf(msg, sz, "--prefix %s: cannot check it against the home folder: %s", real, why), 1;
	}
	// Without the account (below machsrv the host's database cannot be asked) only HOME protects the home folder, so it must exist
	// and have been checked above, and no direct child of /Users can be trusted. A prefix that has all its account files needs no
	// account; one that lacks a file cannot be written without it.
	if (known != 0) {
		if (!home || !*home || !realpath(home, hr))
			return snprintf(msg, sz, "--prefix %s: no account is known (%s) and HOME is not a folder that exists, so the home folder cannot be checked", real, known > 0 ? strerror(known) : "no usable entry"), 1;
		if ((r = child_of_users(real)) != 0)
			return snprintf(msg, sz, r > 0 ? "--prefix %s is a folder directly inside /Users and no account is known to tell whose" : "--prefix %s: cannot tell whether it is directly inside /Users", real), 1;
		const char *missing = pfx_missing_account_file(real);
		if (missing) return snprintf(msg, sz, "--prefix %s: the lookup of the account of uid %u %s and the prefix has no %s", real, (unsigned)getuid(), known > 0 ? strerror(known) : "found no usable entry", missing), 1;
	}
	if (root && (!realpath(root, other) || strcmp(other, real) != 0))
		return snprintf(msg, sz, "--prefix %s and --root %s are different folders", real, root), 1;
	return 0;
}

struct launch { const char *path; char **av; };

// What pfx_prepare calls once the prefix is ready; without --prefix dmac calls it directly.
static int handoff(void *ctx)
{
	const struct launch *l = ctx;
	// the registered ports are not emptied yet: that step comes with core's helper and goes right before the execv
	execv(l->path, l->av);
	return die(E_EXEC, "exec %s: %s", l->path, strerror(errno));
}

int main(int argc, char **argv)
{
	const char *engines = getenv("DMAC_ENGINES"), *root = NULL, *prefix = NULL, *libsys = NULL, *alarm = NULL;
	enum dmac_arch forced = DMAC_AUTO;
	int print = 0, vchroot = 0, no_vchroot = 0, ndylib = 0, i = 2;

	if (!engines || !*engines) engines = DMAC_DEFAULT_ENGINES;
	if (argc < 2 || strcmp(argv[1], "run") != 0) return usage("first argument must be 'run'");
	const char **dylibs = calloc((size_t)argc, sizeof *dylibs);
	if (!dylibs) return die(E_EXEC, "out of memory%s%s", "", "");
	for (; i < argc && strncmp(argv[i], "--", 2) == 0; i++) {
		const char *o = argv[i], **dst = NULL;
		if (strcmp(o, "--print-engine") == 0) { print = 1; continue; }
		if (strcmp(o, "--vchroot") == 0) { vchroot = 1; continue; }
		if (strcmp(o, "--no-vchroot") == 0) { no_vchroot = 1; continue; }
		if (strcmp(o, "--engines") == 0) dst = &engines;
		else if (strcmp(o, "--root") == 0) dst = &root;
		else if (strcmp(o, "--prefix") == 0) {
			if (prefix) return die(E_USAGE, "--prefix given twice%s%s", "", "");
			dst = &prefix;
		}
		else if (strcmp(o, "--libsystem") == 0) dst = &libsys;
		else if (strcmp(o, "--dylib") == 0) dst = &dylibs[ndylib++];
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
	if (native && (libsys || alarm || ndylib)) return die(E_USAGE, "%s is not accepted for a native (%s) program", libsys ? "--libsystem" : alarm ? "--alarm" : "--dylib", dmac_arch_name(c.arch));
	if (!native && root) return die(E_USAGE, "--root is only accepted for a native (%s) program, this one is %s", dmac_arch_name(DMAC_NATIVE), dmac_arch_name(c.arch));
	if (!native && prefix) return die(E_USAGE, "--prefix is only accepted for a native (%s) program, this one is %s", dmac_arch_name(DMAC_NATIVE), dmac_arch_name(c.arch));
	if (!native && vchroot) return die(E_USAGE, "--vchroot is only accepted for a native (%s) program, this one is %s", dmac_arch_name(DMAC_NATIVE), dmac_arch_name(c.arch));
	if (!native && bad_dylibs(libsys, dylibs, ndylib, why, sizeof why)) return die(E_USAGE, "%s%s", why, "");
	if (vchroot && no_vchroot) return die(E_USAGE, "--vchroot and --no-vchroot%s%s", "", "");
	if (vchroot && !root && !prefix) return die(E_USAGE, "--vchroot needs --root or --prefix%s%s", "", "");
	// An application deletes and writes in the home folder it is given, and an emulated one sees the real one.
	if (!native && !print && !no_vchroot && in_app(prog))
		return die(E_USAGE, "%s: an emulated (%s) application would work on this Mac's own folders, and its engine has no --vchroot yet; --no-vchroot starts it all the same", prog, dmac_arch_name(c.arch));
	char prefix_dir[PATH_MAX];
	if (prefix && check_prefix(prefix, root, prefix_dir, why, sizeof why)) return die(E_USAGE, "%s%s", why, "");
	if (prefix) root = prefix_dir;

	char **av = calloc((size_t)(argc + 16), sizeof *av), path[4096], dyld[4096]; // 16: what dmac adds; the rest is a part of argv
	int n = 0;
	if (!av) return die(E_EXEC, "out of memory%s%s", "", "");
	snprintf(path, sizeof path, "%s/%s", engines, e->path);
	av[n++] = path;
	if (e->mode) { av[n++] = "--mode"; av[n++] = (char *)e->mode; }
	if (root) { av[n++] = "--root"; av[n++] = (char *)root; }
	if (vchroot) av[n++] = "--vchroot";
	if (native) {
		snprintf(dyld, sizeof dyld, "%s/%s", engines, e->dyld);
		av[n++] = dyld;
	}
	if (libsys) { av[n++] = "--libsystem"; av[n++] = (char *)libsys; }
	for (int k = 0; k < ndylib; k++) { av[n++] = "--dylib"; av[n++] = (char *)dylibs[k]; }
	if (alarm) { av[n++] = "--alarm"; av[n++] = (char *)alarm; }
	for (int k = i; k < argc; k++) av[n++] = argv[k];
	av[n] = NULL;

	if (print) {
		printf("arch %s\n", dmac_arch_name(c.arch));
		for (int k = 0; k < n; k++) printf("arg %s\n", av[k]);
		if (!native && !alarm) printf("note: the engine's default alarm is 10 s (exit 70)\n");
		return 0;
	}
	// the tool runs on this host; the guest dyld is of the guest's arch
	if ((rc = engine_file("engine", path, DMAC_NATIVE, 0, e))) return rc;
	if (native && (rc = engine_file("dyld", dyld, c.arch, 1, e))) return rc;
	struct launch l = { path, av };
	if (!prefix) return handoff(&l);
	// pfx_prepare writes the account files and links, scrubs `environ` (execv builds the engine's environment from it), then hands over
	struct pfx_ops ops = { pfx_read_host_account, handoff, &l };
	if ((rc = pfx_prepare(root, &ops)) == -1) return die(E_PREFIX, "the prefix %s cannot be prepared", root, "");
	return rc;
}
