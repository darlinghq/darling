/* SPDX-License-Identifier: GPL-3.0-or-later */
// Which slice of a universal program an installation can run (slice_choice.h), with the fallback lists of an aarch64
// and an x86_64 host, on made-up programs and dynamic loaders.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "slice_choice.h"
#include "dylinker_path.h"

#define X86 7u
#define PPC 18u
#define X86_64 0x01000007u
#define ARM64 0x0100000cu
#define ANY 0xffffffffu
#define SLICE 0x1000u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void put32(uint8_t* p, uint32_t v, int big)
{
	for (int i = 0; i < 4; i++)
		p[big ? 3 - i : i] = (uint8_t) (v >> (8 * i));
}

// a universal file of 32-bit executables; with `dylinker` each slice names /usr/lib/dyld
static int marked;
// the PowerPC slice names a loader that no installation has
static int ppc_loader_absent;
static void write_fat(const char* path, const uint32_t* cpus, unsigned n, int dylinker)
{
	static uint8_t file[4 * SLICE];
	memset(file, 0, sizeof(file));
	put32(file, 0xcafebabeu, 1);
	put32(file + 4, n, 1);
	for (unsigned i = 0; i < n; i++)
	{
		uint8_t* const row = file + 8 + 20 * i;
		uint8_t* const slice = file + SLICE * (i + 1);
		const int big = cpus[i] == PPC;
		put32(row, cpus[i], 1);
		put32(row + 8, SLICE * (i + 1), 1);
		put32(row + 12, SLICE, 1);
		put32(slice, 0xfeedfaceu, big);
		put32(slice + 4, marked ? cpus[i] + 0x40 : cpus[i], big);
		put32(slice + 16, dylinker ? 1 : 0, big);
		put32(slice + 20, dylinker ? 28 : 0, big);
		put32(slice + 28, 0xe, big); // LC_LOAD_DYLINKER
		put32(slice + 32, 28, big);
		put32(slice + 36, 12, big);
		memcpy(slice + 40, ppc_loader_absent && big ? "/usr/lib/none" : "/usr/lib/dyld", 14);
	}
	FILE* f = fopen(path, "wb");
	if (f == NULL || fwrite(file, 1, SLICE * (n + 1), f) != SLICE * (n + 1) || fclose(f) != 0)
		exit(1);
}

// an installation whose dyld has `cpus`; none without any
static const char* installation(const char* dir, const char* name, const uint32_t* cpus, unsigned n)
{
	static char roots[8][280];
	static unsigned used;
	char* const root = roots[used++];
	char path[300];
	snprintf(root, sizeof(roots[0]), "%s/%s", dir, name);
	mkdir(root, 0700);
	snprintf(path, sizeof(path), "%s/usr", root);
	mkdir(path, 0700);
	snprintf(path, sizeof(path), "%s/usr/lib", root);
	mkdir(path, 0700);
	snprintf(path, sizeof(path), "%s/usr/lib/dyld", root);
	if (n != 0)
		write_fat(path, cpus, n, 0);
	return root;
}

static uint32_t without_backend;
static const char* missing_backend(uint32_t cputype)
{
	return cputype == without_backend || without_backend == ~0u ? "no backend library libx.so" : NULL;
}

struct context { int fd; struct mldr_install install; char why[600]; };
static int runs(const struct mldr_fat_slice* slice, void* p)
{
	struct context* c = p;
	return mldr_slice_can_run(c->fd, slice, &c->install, c->why, sizeof(c->why)) != MLDR_SLICE_CANNOT_RUN;
}

static enum mldr_slice_run state(const char* program, const char* root)
{
	uint8_t header[MLDR_FAT_MAX_HEADER];
	struct mldr_fat_slice slice;
	struct stat st;
	static const uint32_t i386 = X86;
	struct context c = { .fd = open(program, O_RDONLY), .install = { { NULL, root }, missing_backend } };
	const ssize_t got = pread(c.fd, header, sizeof(header), 0);
	if (got < 0 || fstat(c.fd, &st) != 0 ||
			mldr_fat_select_chain(header, got, st.st_size, NULL, 0, 0, &i386, 1, 0, &slice) != MLDR_FAT_OK)
		exit(1);
	const enum mldr_slice_run result = mldr_slice_can_run(c.fd, &slice, &c.install, c.why, sizeof(c.why));
	close(c.fd);
	return result;
}

// what the built mldr writes to stderr for `program`; no darlingserver is there, so it stops before loading
static const char* run_mldr(const char* mldr, const char* program, const char* variable, const char* value, int* status)
{
	static char output[2048];
	char command[2048];
	snprintf(command, sizeof(command), "env __mldr_sockpath=/nonexistent/s DARLING_EMU_BACKEND_PPC=%s DARLING_EMU_BACKEND=%s "
		"%s=%s %s %s 2>&1", program, program, variable, value, mldr, program);
	FILE* p = popen(command, "r");
	if (p == NULL)
		exit(1);
	output[fread(output, 1, sizeof(output) - 1, p)] = '\0';
	*status = pclose(p);
	return output;
}

static struct context last;
// the cputype chosen for `program` on the given installation, 0 for none
static uint32_t choose(const char* program, const char* root, int aarch64)
{
	static const uint32_t arm_list[] = { X86_64, X86, PPC }, intel_list[] = { X86, PPC };
	uint8_t header[MLDR_FAT_MAX_HEADER];
	struct mldr_fat_slice slice;
	struct stat st;
	last = (struct context) { .fd = open(program, O_RDONLY), .install = { { NULL, root }, missing_backend } };
	const ssize_t got = pread(last.fd, header, sizeof(header), 0);
	if (got < 0 || fstat(last.fd, &st) != 0)
		exit(1);
	const enum mldr_fat_result result = mldr_fat_select_runnable(header, got, st.st_size,
		aarch64 ? arm_list : intel_list, aarch64 ? 3 : 2, 9 /* G3 */, runs, &last, &slice);
	close(last.fd);
	return result == MLDR_FAT_OK ? slice.cputype : 0;
}

// as mldr.c's missing_backend() on a host whose address space ends below the x86_64 comm page
static const char* small_address_space(uint32_t cputype)
{
	return cputype == X86_64 ? mldr_x86_64_no_address_space((uintptr_t) 1 << 62) : NULL;
}

static void check_x86_64_without_room(const char* dir)
{
	char used;
	const uintptr_t page = (uintptr_t) sysconf(_SC_PAGESIZE);
	check(mldr_x86_64_no_address_space((uintptr_t) 1 << 62) != NULL, "an address the host lacks is a reason");
	check(mldr_x86_64_no_address_space((uintptr_t) &used & ~(page - 1)) == NULL, "a page in use is there");

	char both[300], intel[300], arm[300];
	snprintf(both, sizeof(both), "%s/x86_64_i386", dir);
	snprintf(intel, sizeof(intel), "%s/x86_64_only", dir);
	snprintf(arm, sizeof(arm), "%s/x86_64_arm64", dir);
	write_fat(both, (const uint32_t[]) { X86_64, X86 }, 2, 1);
	write_fat(intel, (const uint32_t[]) { X86_64 }, 1, 1);
	write_fat(arm, (const uint32_t[]) { X86_64, ARM64 }, 2, 1);
	const char* root = installation(dir, "x86", (const uint32_t[]) { X86_64, X86, ARM64 }, 3);

	static uint8_t header[MLDR_FAT_MAX_HEADER];
	static const uint32_t list[] = { X86_64, X86 };
	for (int i = 0; i < 2; i++)
	{
		struct context c = { .fd = open(i ? intel : both, O_RDONLY), .install = { { NULL, root }, small_address_space } };
		struct stat st;
		struct mldr_fat_slice slice = { 0 };
		fstat(c.fd, &st);
		const ssize_t got = pread(c.fd, header, sizeof(header), 0);
		const enum mldr_fat_result result = mldr_fat_select_runnable(header, got, st.st_size, list, 2, 0, runs, &c, &slice);
		close(c.fd);
		if (i == 0)
			check(result == MLDR_FAT_OK && slice.cputype == X86, "i386 where x86_64 has no room");
		else
			check(result != MLDR_FAT_OK && strstr(c.why, "47-bit") != NULL, "x86_64 alone: the reason is named");
	}

	const int fd = open(arm, O_RDONLY);
	struct stat st;
	fstat(fd, &st);
	const ssize_t got = pread(fd, header, sizeof(header), 0);
	close(fd);
	uint32_t out[4];
	check(mldr_prefs_without_x86_64(header, got, st.st_size, (const uint32_t[4]) { X86_64, ANY }, out) && out[0] == ANY
		&& out[1] == 0, "x86_64 preferred, anything accepted: dropped");
	check(mldr_prefs_without_x86_64(header, got, st.st_size, (const uint32_t[4]) { X86_64, ARM64 }, out)
		&& out[0] == ARM64 && out[1] == 0, "x86_64 preferred, arm64 also listed: dropped");
	struct mldr_fat_slice slice = { 0 };
	check(mldr_fat_select(header, got, st.st_size, out, 0, ARM64, 0, &slice) == MLDR_FAT_OK && slice.cputype == ARM64,
		"the arm64 slice runs");
	memset(out, 0, sizeof(out));
	check(!mldr_prefs_without_x86_64(header, got, st.st_size, (const uint32_t[4]) { X86_64 }, out) && out[0] == 0,
		"x86_64 alone asked for: kept");
	check(!mldr_prefs_without_x86_64(header, got, st.st_size, (const uint32_t[4]) { X86_64, X86 }, out),
		"only architectures the file lacks besides: kept");
	check(!mldr_prefs_without_x86_64(header, got, st.st_size, (const uint32_t[4]) { ARM64, ANY }, out),
		"x86_64 not listed: nothing to do");

	unlink(both);
	unlink(intel);
	unlink(arm);
	static const char* const parts[] = { "/usr/lib/dyld", "/usr/lib", "/usr", "" };
	for (unsigned i = 0; i < 4; i++)
	{
		char path[300];
		snprintf(path, sizeof(path), "%s%s", root, parts[i]);
		remove(path);
	}
}

int main(int argc, char** argv)
{
	char dir[256];
	const char* const tmp = getenv("TMPDIR");
	snprintf(dir, sizeof(dir), "%s/slice_choice.XXXXXX", tmp ? tmp : "/tmp");
	if (mkdtemp(dir) == NULL)
		return 1;
	char ppc_first[300], i386_first[300], ppc_only[300], i386_only[300], fixed[300];
	snprintf(ppc_first, sizeof(ppc_first), "%s/ppc_first", dir);
	snprintf(i386_first, sizeof(i386_first), "%s/i386_first", dir);
	snprintf(ppc_only, sizeof(ppc_only), "%s/ppc_only", dir);
	snprintf(i386_only, sizeof(i386_only), "%s/i386_only", dir);
	snprintf(fixed, sizeof(fixed), "%s/static", dir);
	write_fat(ppc_first, (const uint32_t[]) { PPC, X86 }, 2, 1);
	write_fat(i386_first, (const uint32_t[]) { X86, PPC }, 2, 1);
	write_fat(ppc_only, (const uint32_t[]) { PPC }, 1, 1);
	write_fat(i386_only, (const uint32_t[]) { X86 }, 1, 1);
	write_fat(fixed, (const uint32_t[]) { PPC, X86 }, 2, 0);
	const char* both = installation(dir, "both", (const uint32_t[]) { X86, PPC, ARM64 }, 3);
	const char* ppc = installation(dir, "ppc", (const uint32_t[]) { PPC, ARM64 }, 2);
	const char* neither = installation(dir, "neither", (const uint32_t[]) { ARM64 }, 1);
	const char* none = installation(dir, "none", NULL, 0);

	for (int aarch64 = 0; aarch64 < 2; aarch64++)
	{
		printf("-- %s list\n", aarch64 ? "aarch64" : "x86_64");
		without_backend = 0;
		check(choose(ppc_first, both, aarch64) == X86 && choose(i386_first, both, aarch64) == X86,
			"i386 before ppc in either order");
		check(choose(ppc_first, ppc, aarch64) == PPC && choose(i386_first, ppc, aarch64) == PPC,
			"ppc where the loader has no i386");
		check(choose(ppc_first, neither, aarch64) == 0 && strstr(last.why, "no dyld for it in ") != NULL,
			"nothing where the loader has neither, and the loader is named");
		check(choose(i386_first, none, aarch64) == X86, "a loader that cannot be read is left to the loading");
		check(choose(ppc_only, both, aarch64) == PPC && choose(i386_only, both, aarch64) == X86
			&& choose(i386_only, ppc, aarch64) == 0, "files with one of them");
		check(choose(fixed, neither, aarch64) == X86, "a static program needs no loader");
		without_backend = X86;
		check(choose(ppc_first, both, aarch64) == PPC, "ppc where the i386 backend is missing");
		without_backend = ~0u;
		check(choose(ppc_first, both, aarch64) == 0 && strstr(last.why, "libx.so") != NULL,
			"nothing without a backend, and the library is named");
	}

	without_backend = 0;
	check(state(i386_first, both) == MLDR_SLICE_RUNS && state(i386_first, ppc) == MLDR_SLICE_CANNOT_RUN
		&& state(i386_first, none) == MLDR_SLICE_UNSEEN && state(fixed, none) == MLDR_SLICE_RUNS,
		"seen to run, seen not to, not seen");

	char dyld[300], has[64] = "";
	snprintf(dyld, sizeof(dyld), "%s/usr/lib/dyld", ppc);
	check(mldr_loader_lacks_arch(dyld, X86, has, sizeof(has)) && strcmp(has, "ppc arm64") == 0
		&& !mldr_loader_lacks_arch(dyld, PPC, has, sizeof(has))
		&& !mldr_loader_lacks_arch("/nonexistent", PPC, has, sizeof(has)), "a loader without the architecture is named");

	check_x86_64_without_room(dir);

	// argv[1]: an arm64 mldr with PowerPC and i386 guests
	if (argc > 1)
	{
		char programs[2][300];
		int status;
		marked = 1;
		for (int i = 0; i < 2; i++)
		{
			snprintf(programs[i], sizeof(programs[i]), "%s/marked%d", dir, i);
			write_fat(programs[i], i ? (const uint32_t[]) { X86, PPC } : (const uint32_t[]) { PPC, X86 }, 2, 1);
		}
		marked = 0;
		for (int i = 0; i < 2; i++)
		{
			const char* const file = programs[i];
			check(strstr(run_mldr(argv[1], file, "__mldr_DYLD_ROOT_PATH", ppc, &status), "cputype: 0x52") != NULL,
				"mldr: ppc with a ppc-only root");
			check(strstr(run_mldr(argv[1], file, "__mldr_DYLD_ROOT_PATH", both, &status), "cputype: 0x47") != NULL,
				"mldr: i386 with an i386 loader");
			check(strstr(run_mldr(argv[1], file, "__mldr_DYLD_ROOT_PATH", neither, &status), "no dyld for it in ") != NULL
				&& status == 0x100, "mldr: neither is an error with status 1");
			check(strstr(run_mldr(argv[1], file, "__mldr_bprefs=7,0,0,0 __mldr_DYLD_ROOT_PATH", ppc, &status),
				"cputype: 0x47") != NULL,
				"mldr: a preferred i386 stays");
			check(strstr(run_mldr(argv[1], file, "__mldr_emulated_arch=I386 __mldr_DYLD_ROOT_PATH", ppc, &status),
				"cputype: 0x47") != NULL, "mldr: a forced i386 stays");
			check(strstr(run_mldr(argv[1], file, "UNUSED", "1", &status), "cputype: 0x47") != NULL,
				"mldr: nothing seen keeps today's choice");
		}
		// an external emulator for i386 does not make this mldr run it; one for ARM is still run
		check(strstr(run_mldr(argv[1], programs[0], "DARLING_EMULATOR_I386=/bin/false __mldr_DYLD_ROOT_PATH", ppc,
			&status), "cputype: 0x52") != NULL, "mldr: ppc with a ppc-only root and an i386 emulator");
		char arm[300];
		snprintf(arm, sizeof(arm), "%s/arm", dir);
		write_fat(arm, (const uint32_t[]) { PPC, 12 }, 2, 0);
		check(strstr(run_mldr(argv[1], arm, "DARLING_EMULATOR_ARM=/bin/echo DARLING_EMULATOR_ARM_LOADER=/the/loader "
			"__mldr_bprefs", "c,0,0,0", &status), "/the/loader") != NULL, "mldr: a wanted external emulator is run");
		unlink(arm);
		check(strstr(run_mldr(argv[1], programs[0], "DARLING_EMU_BACKEND=/nonexistent __mldr_DYLD_ROOT_PATH", both,
			&status), "cputype: 0x52") != NULL, "mldr: ppc where there is no FEX library");

		// the installed layout: <root>/usr/libexec/darling/mldr
		const char* const below[] = { "/usr/libexec", "/usr/libexec/darling", "/usr/libexec/darling/mldr" };
		char installed[3][300], copying[700];
		for (int i = 0; i < 3; i++)
		{
			snprintf(installed[i], sizeof(installed[i]), "%s%s", ppc, below[i]);
			if (i < 2)
				mkdir(installed[i], 0700);
		}
		snprintf(copying, sizeof(copying), "cp %s %s", argv[1], installed[2]);
		if (system(copying) != 0)
			exit(1);
		check(strstr(run_mldr(installed[2], programs[1], "UNUSED", "1", &status), "cputype: 0x52") != NULL,
			"mldr: with no root, the installed layout is seen");
		for (int i = 2; i >= 0; i--)
			remove(installed[i]);

		// no root given: the installation mldr is part of, here <dir>/<name>/bin/mldr
		const char* const around[] = { ppc, neither };
		char unseen[300], copy[2][300];
		snprintf(unseen, sizeof(unseen), "%s/marked_unseen", dir);
		marked = ppc_loader_absent = 1;
		write_fat(unseen, (const uint32_t[]) { PPC, X86 }, 2, 1);
		marked = ppc_loader_absent = 0;
		for (int i = 0; i < 2; i++)
		{
			char make[1000];
			snprintf(copy[i], sizeof(copy[i]), "%s/bin/mldr", around[i]);
			snprintf(make, sizeof(make), "mkdir %s/bin && cp %s %s", around[i], argv[1], copy[i]);
			if (system(make) != 0)
				exit(1);
		}
		check(strstr(run_mldr(copy[0], programs[1], "UNUSED", "1", &status), "cputype: 0x52") != NULL,
			"mldr: with no root, a slice seen to run replaces one seen not to");
		check(strstr(run_mldr(copy[1], programs[1], "UNUSED", "1", &status), "cputype: 0x47") != NULL,
			"mldr: with no root, nothing is refused");
		check(strstr(run_mldr(copy[0], unseen, "UNUSED", "1", &status), "cputype: 0x47") != NULL,
			"mldr: with no root, an unseen slice does not replace the choice");
		for (int i = 0; i < 2; i++)
		{
			char bin[300];
			unlink(copy[i]);
			snprintf(bin, sizeof(bin), "%s/bin", around[i]);
			rmdir(bin);
		}
		unlink(unseen);
		unlink(programs[0]);
		unlink(programs[1]);
	}

	const char* const files[] = { ppc_first, i386_first, ppc_only, i386_only, fixed };
	for (unsigned i = 0; i < 5; i++)
		unlink(files[i]);
	const char* const roots[] = { both, ppc, neither, none };
	for (unsigned i = 0; i < 4; i++)
	{
		static const char* const parts[] = { "/usr/lib/dyld", "/usr/lib", "/usr", "" };
		for (unsigned j = 0; j < 4; j++)
		{
			char path[300];
			snprintf(path, sizeof(path), "%s%s", roots[i], parts[j]);
			remove(path);
		}
	}
	rmdir(dir);
	// 77, a skip for ctest: there was no mldr to run
#ifndef SLICE_CHOICE_UNITS_ONLY
	if (failures == 0 && argc < 2)
		return 77;
#endif
	return failures != 0;
}
