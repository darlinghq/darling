/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#if __has_include(<mach-o/loader.h>)
#include <mach-o/loader.h>
#endif
#if __has_include(<mach-o/fat.h>)
#include <mach-o/fat.h>
#endif
#include <dlfcn.h>
#include <endian.h>
#include "commpage.h"
#include "loader.h"
#if DARLING_EMU
#include "emu/emu_bridge.h"
#include "emu/emu_space32.h"
#include "emu/emu_lowheap32.h"
#endif
#if DARLING_EMU_GUEST_PPC
#include "emu/ppc/emu_ppc.h"
#endif
#if DARLING_EMU_GUEST_ARM64
#include "emu/arm64/emu_arm64.h"
#endif
#if DARLING_EMU_COMPAT32
#include "emu/emu_compat32.h"
#endif
#include "socket_bitmap.h"
#include "image_protection.h"
#include "interpreter_path.h"
#include "dylinker_path.h"
#include "fat_slice.h"
#include "slice_choice.h"
#include "exec_target.h"
#include "emu/emu_external.h"
#include "exec_policy.h"
#include <sys/resource.h>
#include <limits.h>
#include <sys/prctl.h>
#include <sys/personality.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <darlingserver/rpc.h>
#include <darlingserver/rpc-supplement.h>
#include "rpc_arch.h"
#include <sys/ptrace.h>
#include <pthread.h>
#include <sys/utsname.h>
#include <signal.h>
#include <kern/cs_blobs.h>

#ifndef PAGE_SIZE
	// Use the host's page size rather than assuming 4K: on 16K-page kernels (e.g. some
	// aarch64 distros) MAP_FIXED mappings at 4K-rounded addresses fail with EINVAL.
#	define PAGE_SIZE	((size_t) sysconf(_SC_PAGESIZE))
#endif
#define PAGE_ALIGN(x) (x & ~(PAGE_SIZE-1))

#if defined(__aarch64__)
// Older libc <sys/prctl.h> may not define these; they are stable in the Linux uapi.
#	ifndef PR_PAC_SET_ENABLED_KEYS
#		define PR_PAC_SET_ENABLED_KEYS	60
#	endif
#	ifndef PR_PAC_APIAKEY
#		define PR_PAC_APIAKEY	(1UL << 0)
#		define PR_PAC_APIBKEY	(1UL << 1)
#		define PR_PAC_APDAKEY	(1UL << 2)
#		define PR_PAC_APDBKEY	(1UL << 3)
#	endif

// Turn off arm64 pointer authentication for arm64e executables, and, when
// DisablePointerAuthentication is set in the org.darlinghq.security domain
// (darling-prefsd hands it to darlingserver), for every Darwin process started
// afterwards.
//
// Why: Darling runs arm64e macOS binaries, which sign and authenticate pointers (return
// addresses, C++ vtable and Objective-C method-list pointers, block invoke pointers, Swift
// function pointers) against Apple's arm64e ABI. Darling's own libraries are plain arm64 and
// do not participate, so a pointer signed by an arm64e binary reaches arm64 code still signed,
// or an arm64e authenticate runs on a value the arm64 side never signed, and the process
// crashes (e.g. _dispatch_client_callout jumping to a signed block invoke, swift_task_create).
// Disabling the keys makes every PAC sign/authenticate instruction behave as a no-op for this
// process and its threads, so arm64 and arm64e code agree on plain pointers.
//
// Security tradeoff: the affected Darwin processes lose PAC hardening against
// memory-corruption exploits (forged return addresses and code pointers). This affects only
// Darling's Darwin processes; the host's Linux processes and any non-Darling process are
// unaffected. arm64e executables get it unconditionally because, with the keys enabled, the
// first signed pointer they hand to libSystem (a qsort() or fts_open() comparator, say)
// crashes them; plain arm64 executables keep PAC unless the opt-in is set.
//
// Disabling a key while a still-live function has signed its return address with it would
// make that function's return fail. This is called directly from main(), which never returns
// (it ends in start_thread()), and the helper is compiled with branch protection off, so no
// live frame holds a signed return address. Keys reset on execve, so every exec'd mldr
// applies this again; threads inherit the setting.
__attribute__((target("branch-protection=none")))
static bool maybe_disable_ptrauth(bool arm64e)
{
	dserver_system_config_t config;

	if (!arm64e && (dserver_rpc_get_system_config(&config, sizeof(config)) != 0 || !config.disable_pointer_authentication))
		return false;

	// enabled_keys = 0 -> all four keys disabled for this process and its future threads.
	return prctl(PR_PAC_SET_ENABLED_KEYS,
	             PR_PAC_APIAKEY | PR_PAC_APIBKEY | PR_PAC_APDAKEY | PR_PAC_APDBKEY,
	             0, 0, 0) == 0;
}
#else
static bool maybe_disable_ptrauth(bool arm64e) { return false; }
#endif

bool mldr_translate_shared_caches(void)
{
	dserver_system_config_t config;

	return dserver_rpc_get_system_config(&config, sizeof(config)) != 0 || !config.disable_shared_cache_translation;
}

static const char* dyld_path = INSTALL_PREFIX "/libexec/darling/usr/lib/dyld";

struct sockaddr_un __dserver_socket_address_data = {
	.sun_family = AF_UNIX,
	.sun_path = "\0",
};

int __dserver_main_thread_socket_fd = -1;
int __dserver_process_lifetime_pipe_fd = -1;

// The idea of mldr is to load dyld_path into memory and set up the stack
// as described in dyldStartup.S.
// After that, we pass control over to dyld.
//
// Additionally, mldr providers access to native platforms libdl.so APIs (ELF loader).

#if defined(__x86_64__) || defined(__aarch64__)
static void load64(int fd, bool expect_dylinker, struct load_results* lr);
#endif
static void maybe_exec_external_emulator(uint32_t cputype, char** argv);
static const char* x86_64_unavailable(void);
static void require_x86_64_address_space(uint32_t cputype);
static void load32(int fd, bool expect_dylinker, struct load_results* lr);
#if defined(__x86_64__)
static bool big_endian_guest_in_process(bool big_endian);
static void require_i386_in_process(void);
#endif
static void load_fat(int fd, cpu_type_t cpu, bool expect_dylinker, char** argv, struct load_results* lr);
static void load(const char* path, cpu_type_t cpu, bool expect_dylinker, char** argv, struct load_results* lr);
static int native_prot(int prot);
static void setup_space(struct load_results* lr, bool is_64_bit);
static int code_signing_gate(int fd, uint64_t image_offset, struct load_results* lr);
static void seal_segment(const char* name, uintptr_t address, uint64_t file_size, int prot);
static void process_special_env(struct load_results* lr);
static void reserve_descriptor_space(void);
static int pass_nofile_on_reexec(void);
static void start_thread(struct load_results* lr);
static bool is_kernel_at_least(int major, int minor);
static void* compatible_mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset);
#if defined(__x86_64__) || defined(__aarch64__)
static void setup_stack64(const char* filepath, struct load_results* lr);
#endif
static void setup_stack32(const char* filepath, struct load_results* lr);

// UUID of the main executable
uint8_t exe_uuid[16];

// globally visible for debugging/core-dumping purposes
// however, this should not be relied on; a pointer to this should passed around to whoever needs the load_results structure
__attribute__((used))
struct load_results mldr_load_results = {0};

static uint32_t stack_size = 0;

// the path of the executable being started, for messages
static const char* exec_path = NULL;

// whether the program path came after the '!' in argv[0] (or from EMU_EXTERNAL_EXEC_PATH_ENV) rather than argv[1]
static bool exec_path_explicit = false;

// set when this mldr is the loader an external emulator runs (emu/emu_external.h): the guest architecture
// the outer mldr chose
static uint32_t external_guest_cputype = 0;

// how many times mldr executed itself again to place the top of the address space
#define LAYOUT_RETRY_ENV "__mldr_layout_retry"
#define LAYOUT_RETRY_MAX 8

static const char* const skip_env_vars[] = {
	"__mldr_bprefs=",
	"__mldr_sockpath=",
	"__mldr_lifetime_pipe",
	"__mldr_nofile=",
};

void* __mldr_main_stack_top = NULL;

static int kernel_major = -1;
static int kernel_minor = -1;

static unsigned int inherited_nofile[2];
static bool have_inherited_nofile = false;

int main(int argc, char** argv, char** envp)
{
	void** sp;
	int pushCount = 0;
	char* filename;
	const char* target;
	enum mldr_exec_target_source target_source;
	size_t arg_strings_total_size_after = 0;
	size_t orig_argv0_len = 0;
	const char* orig_argv1 = NULL;
	const char* exec_path_env;
	const char* external_guest;
	cpu_type_t forced_arch;

	mldr_load_results.kernfd = -1;
	mldr_load_results.argc = argc;
	mldr_load_results.argv = argv;

	while (envp[mldr_load_results.envc] != NULL) {
		++mldr_load_results.envc;
	}
	mldr_load_results.envp = envp;

	// A loader started by an external emulator cannot be given the path in argv[0] (the emulator sets it);
	// see maybe_exec_external_emulator().
	external_guest = getenv(EMU_EXTERNAL_GUEST_ENV);
	if (external_guest != NULL)
	{
		external_guest_cputype = emu_external_arch_cputype(external_guest);
		if (external_guest_cputype == 0)
		{
			fprintf(stderr, "mldr: unknown guest architecture in " EMU_EXTERNAL_GUEST_ENV ": %s\n", external_guest);
			return 1;
		}
		exec_path_env = getenv(EMU_EXTERNAL_EXEC_PATH_ENV);
	}
	else
		exec_path_env = NULL;

	// sys_execve() passes the original file path appended to the mldr path in argv[0].
	target = mldr_exec_target(argc, argv, exec_path_env, &target_source);
	if (target == NULL)
	{
		fprintf(stderr, "mldr is part of Darling. It is not to be executed directly.\n");
		return 1;
	}
	exec_path_explicit = target_source != MLDR_TARGET_ARGV1;

	if (argc <= 1)
		fprintf(stderr, "mldr: warning: Executing with no argv[0]. Continuing anyway, but this is probably a bug.\n");

	filename = (char*) __builtin_alloca(strlen(target)+1);
	strcpy(filename, target);

	// allow any process to ptrace us
	// the only process we really care about being able to do this is the server,
	// but we can't just use the server's PID, since it lies outside our PID namespace.
	prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY, 0, 0, 0);

	process_special_env(&mldr_load_results);

	exec_path = filename;

	// under an external emulator, the slice the outer mldr chose
	forced_arch = (cpu_type_t) external_guest_cputype;
	load(filename, forced_arch, false, argv, &mldr_load_results);

	// this was previously necessary when we were loading the binary from the LKM
	// (presumably because the break was detected incorrectly)
	// but this shouldn't be necessary for loading Mach-O's from userspace (the heap space should already be set up properly).
	// see https://github.com/darlinghq/darling/issues/469 for the issue this originally fixed in the LKM
#if 0
	if (prctl(PR_SET_MM, PR_SET_MM_BRK, PAGE_ALIGN(mldr_load_results.vm_addr_max), 0, 0) < 0) {
		fprintf(stderr, "Failed to set BRK value\n");
		return 1;
	}

	if (prctl(PR_SET_MM, PR_SET_MM_START_BRK, PAGE_ALIGN(mldr_load_results.vm_addr_max), 0, 0) < 0) {
		fprintf(stderr, "Failed to set BRK start\n");
		return 1;
	}
#endif

	// adjust argv (remove mldr's argv[0])
	// NOTE: this code assumes that the current argv array points to contiguous strings.
	//       this is not necessarily true, although AFAIK this is always true on Linux.
	// also note: we do it this way (moving the string contents in addition to the pointers)
	//            so that Linux sees our modified argv array without having to use PR_SET_MM_ARG_START
	//            and PR_SET_MM_ARG_END (since those require CAP_SYS_RESOURCE)

	--mldr_load_results.argc;

	orig_argv0_len = strlen(mldr_load_results.argv[0]) + 1;
	orig_argv1 = mldr_load_results.argv[1];

	for (size_t i = 0; i < mldr_load_results.argc; ++i) {
		mldr_load_results.argv[i] = mldr_load_results.argv[0] + arg_strings_total_size_after;
		arg_strings_total_size_after += strlen(mldr_load_results.argv[i + 1]) + 1;
	}
	mldr_load_results.argv[mldr_load_results.argc] = NULL;

	memmove(mldr_load_results.argv[0], orig_argv1, arg_strings_total_size_after);
	memset(mldr_load_results.argv[0] + arg_strings_total_size_after, 0, orig_argv0_len);

	if (!exec_path_explicit) {
		vchroot_unexpand_interpreter(&mldr_load_results);
	}

	// adjust envp (remove special mldr variables)
	// NOTE: same as for argv; here we assume the envp strings are contiguous
	for (size_t i = 0; i < mldr_load_results.envc; ++i) {
		if (!mldr_load_results.envp[i]) {
			mldr_load_results.envc = i;
			break;
		}

		size_t len = strlen(mldr_load_results.envp[i]) + 1;

		#define ENV_VAR_MATCHES(_name) \
			(len > sizeof(_name) - 1 && strncmp(mldr_load_results.envp[i], _name, sizeof(_name) - 1) == 0)

		// Don't pass these special env vars down to userland
		if (
			ENV_VAR_MATCHES("__mldr_bprefs=")   ||
			ENV_VAR_MATCHES("__mldr_sockpath=") ||
			ENV_VAR_MATCHES("__mldr_nofile=")   ||
			ENV_VAR_MATCHES("__mldr_layout_retry=")
		) {
			size_t len_after = 0;
			const char* orig_envp_i_plus_one = mldr_load_results.envp[i + 1];

			--mldr_load_results.envc;

			for (size_t j = i; j < mldr_load_results.envc; ++j) {
				mldr_load_results.envp[j] = mldr_load_results.envp[i] + len_after;
				len_after += strlen(mldr_load_results.envp[j + 1]) + 1;
			}
			mldr_load_results.envp[mldr_load_results.envc] = NULL;

			memmove(mldr_load_results.envp[i], orig_envp_i_plus_one, len_after);
			memset(mldr_load_results.envp[i] + len_after, 0, len);

			// we have to check this index again because it now points to a different string
			--i;
			continue;
		}
		// __mldr_DYLD_ROOT_PATH is Darling's system root for a program started before the prefix is the
		// root (the container's first program). dyld gets it under a private name, __DARLING_SYSTEM_ROOT,
		// not as DYLD_ROOT_PATH: that variable is the simulators' and applies only to simulator programs,
		// while Darling's root must apply to every program. The two names have the same length, so the
		// string is renamed in place. Children inherit it, and their mldr takes dyld from it too.
		else if (ENV_VAR_MATCHES("__mldr_DYLD_ROOT_PATH=")) {
			_Static_assert(sizeof("__mldr_DYLD_ROOT_PATH") == sizeof("__DARLING_SYSTEM_ROOT"), "names of equal length");
			memcpy(mldr_load_results.envp[i], "__DARLING_SYSTEM_ROOT", sizeof("__DARLING_SYSTEM_ROOT") - 1);
		}
	}

	// Before any of the program's code runs, and before the apple vector is built because
	// that tells dyld the outcome; it needs the darlingserver connection, and it must be
	// called from main() (see the helper).
	mldr_load_results.ptrauth_disabled = maybe_disable_ptrauth(mldr_load_results.arm64e);
#if DARLING_EMU_GUEST_ARM64
	// The emulated CPU always has the address keys off (darling_dynarmic.cpp), the state the helper
	// above gives a native arm64e process. dyld is told for arm64 programs too: it then accepts a library
	// that has no arm64 slice but an arm64e one.
	if (mldr_load_results.emulated_arm64)
		mldr_load_results.ptrauth_disabled = true;
#endif

#if DARLING_EMU_GUEST_ARM64
	if (mldr_load_results.emulated_arm64)
		emu_arm64_copy_arguments(&mldr_load_results);
#endif
	if (mldr_load_results._32on64)
		setup_stack32(filename, &mldr_load_results);
	else
#if defined(__x86_64__) || defined(__aarch64__)
		setup_stack64(filename, &mldr_load_results);
#else
		abort();
#endif

	int status = dserver_rpc_set_dyld_info(mldr_load_results.dyld_all_image_location, mldr_load_results.dyld_all_image_size);
	if (status < 0) {
		fprintf(stderr, "Failed to tell darlingserver about our dyld info\n");
		exit(1);
	}

	if (dserver_rpc_set_executable_path(filename, strlen(filename)) < 0) {
		fprintf(stderr, "Failed to tell darlingserver about our executable path\n");
		exit(1);
	}

	if (dserver_rpc_set_executable_uuid(mldr_load_results.uuid) < 0) {
		fprintf(stderr, "Failed to tell darlingserver about our executable UUID\n");
		exit(1);
	}

	if (dserver_rpc_set_executable_platform(mldr_load_results.platform) < 0) {
		fprintf(stderr, "Failed to tell darlingserver about our executable platform\n");
		exit(1);
	}

	__mldr_main_stack_top = (void*)mldr_load_results.stack_top;

	start_thread(&mldr_load_results);

	__builtin_unreachable();
}

void load(const char* path, cpu_type_t forced_arch, bool expect_dylinker, char** argv, struct load_results* lr)
{
	int fd;
	uint32_t magic;

	fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd == -1)
	{
		fprintf(stderr, "Cannot open %s: %s\n", path, strerror(errno));
		exit(1);
	}

	// forced_arch is the program's here
	char has[64];
	if (expect_dylinker && forced_arch != 0 && mldr_loader_lacks_arch(path, forced_arch, has, sizeof(has)))
	{
		fprintf(stderr, "mldr: cannot run %s: %s needs a dynamic loader of that architecture, %s has: %s\n",
			exec_path ? exec_path : "(unknown)", mldr_arch_name(forced_arch), path, has);
		exit(1);
	}

	// We need to read argv[1] and detect whether it's a 32 or 64-bit application.
	// Then load the appropriate version of dyld from the fat file.
	// In case the to-be-executed executable contains both, we prefer the 64-bit version,
	// unless a special property has been passed to sys_posix_spawn() to force the 32-bit
	// version. See posix_spawnattr_setbinpref_np().

	if (read(fd, &magic, sizeof(magic)) != sizeof(magic))
	{
		fprintf(stderr, "Cannot read the file header of %s.\n", path);
		exit(1);
	}

	// a thin file of an architecture that only an external emulator runs (or that is configured to replace
	// the host's own route) goes to that emulator; universal files are handled in load_fat()
	if (!expect_dylinker && (magic == MH_MAGIC_64 || magic == MH_CIGAM_64 || magic == MH_MAGIC || magic == MH_CIGAM))
	{
		uint32_t cputype;

		if (pread(fd, &cputype, sizeof(cputype), 4) == sizeof(cputype))
		{
			if (magic == MH_CIGAM_64 || magic == MH_CIGAM)
				cputype = __builtin_bswap32(cputype);
			maybe_exec_external_emulator(cputype, argv);
		}
	}

	if (magic == MH_MAGIC_64 || magic == MH_CIGAM_64)
	{
#if defined(__x86_64__) || defined(__aarch64__)
		uint32_t program_cputype;

		if (!expect_dylinker && magic == MH_MAGIC_64 &&
				pread(fd, &program_cputype, sizeof(program_cputype), 4) == sizeof(program_cputype))
			require_x86_64_address_space(program_cputype);
		if (forced_arch != 0)
			lr->cputype = forced_arch;
		lseek(fd, 0, SEEK_SET);
		load64(fd, expect_dylinker, lr);
#else
		abort();
#endif
	}
	else if (magic == MH_MAGIC || magic == MH_CIGAM)
	{
#if !__x86_64__
		lseek(fd, 0, SEEK_SET);
		load32(fd, expect_dylinker, lr);
#else
		// a big-endian image (PowerPC) is not i386
		if (!big_endian_guest_in_process(magic == MH_CIGAM))
		{
			if (magic == MH_CIGAM)
			{
				fprintf(stderr, "mldr: cannot run the PowerPC program %s: this Darling was built without PowerPC support\n", path);
				exit(1);
			}
			require_i386_in_process();
		}
		lseek(fd, 0, SEEK_SET);
		load32(fd, expect_dylinker, lr);
#endif
	}
	else if (mldr_fat_is_magic((const uint8_t*) &magic))
	{
		lseek(fd, 0, SEEK_SET);
		load_fat(fd, forced_arch, expect_dylinker, argv, lr);
	}
	else
	{
		fprintf(stderr, "Unknown file format: %s.\n", path);
		exit(1);
	}

	close(fd);
}

#if (DARLING_EMU_GUEST_I386 || DARLING_EMU_GUEST_X86_64) && !DARLING_EMU_COMPAT32
// emu/emu_engine.cpp
size_t emu_backend_candidate_paths(char* buf, size_t buf_size, size_t max_paths, const char** out, const char* self_exe);

static const char* missing_fex_backend(void)
{
	enum { CANDIDATES = 5 };
	static char buf[CANDIDATES * PATH_MAX];
	char self[PATH_MAX] = "";
	const char* paths[CANDIDATES];

	if (readlink("/proc/self/exe", self, sizeof(self) - 1) < 0)
		self[0] = '\0';
	const size_t count = emu_backend_candidate_paths(buf, sizeof(buf), CANDIDATES, paths, self);
	for (size_t i = 0; i < count; i++)
	{
		if (mldr_library_present(paths[i]))
			return NULL;
	}
	return "no FEX backend library";
}
#endif

// Why there is no room for an x86_64 program, or NULL. Only one emulated on a host whose kernel offers a small user
// address space can lack it.
static const char* x86_64_unavailable(void)
{
#if DARLING_EMU_GUEST_X86_64
	if (mldr_emulated_cputype64(CPU_TYPE_X86_64))
		return mldr_x86_64_no_address_space(commpage_address_arch(true, true));
#endif
	return NULL;
}

// Exits with a message for an x86_64 program that has no room here, before anything of it is loaded
static void require_x86_64_address_space(uint32_t cputype)
{
	if (cputype != CPU_TYPE_X86_64 || x86_64_unavailable() == NULL)
		return;
	fprintf(stderr, "mldr: cannot run the Intel program %s: Darling needs a 47-bit address space for 64-bit Intel "
		"programs, and this system's kernel offers less. Use a kernel built with CONFIG_ARM64_VA_BITS_48=y, or an ARM"
#if DARLING_EMU_GUEST_I386
		" or 32-bit Intel"
#endif
		" version of the program.\n", exec_path ? exec_path : "(unknown)");
	exit(1);
}

static const char* missing_backend(uint32_t cputype)
{
	if (cputype == CPU_TYPE_X86_64)
	{
		const char* const why = x86_64_unavailable();
		if (why != NULL)
			return why;
	}
#if DARLING_EMU_GUEST_PPC
	if (cputype == CPU_TYPE_POWERPC)
		return emu_ppc_missing_backend();
#endif
#if DARLING_EMU_COMPAT32
	if (cputype == CPU_TYPE_X86)
	{
		static char why[160];
		return emu_compat32_supported(why, sizeof(why)) ? NULL : why;
	}
#endif
#if DARLING_EMU_GUEST_ARM64
	if (cputype == CPU_TYPE_ARM64 && mldr_emulated_cputype64(cputype))
		return emu_arm64_missing_backend();
#endif
#if (DARLING_EMU_GUEST_I386 || DARLING_EMU_GUEST_X86_64) && !DARLING_EMU_COMPAT32
	if (cputype == CPU_TYPE_X86 || cputype == CPU_TYPE_X86_64)
		return missing_fex_backend();
#endif
	(void)cputype;
	return NULL;
}

struct slice_check
{
	int fd;
	struct mldr_install install;
	char why[PATH_MAX + 64];
};

static int slice_may_run(const struct mldr_fat_slice* slice, void* context)
{
	struct slice_check* check = context;

	return mldr_slice_can_run(check->fd, slice, &check->install, check->why, sizeof(check->why)) != MLDR_SLICE_CANNOT_RUN;
}

static int slice_seen_to_run(const struct mldr_fat_slice* slice, void* context)
{
	struct slice_check* check = context;

	return mldr_slice_can_run(check->fd, slice, &check->install, check->why, sizeof(check->why)) == MLDR_SLICE_RUNS;
}

// Replaces a slice picked by the fallback order that this installation cannot run by the first one it can. Before
// darlingserver names the prefix only a slice seen to run replaces it, and nothing is refused here.
static void require_runnable_slice(int fd, const uint8_t* header, size_t length, uint64_t file_size,
		const uint32_t* fallbacks, size_t nfallbacks, uint32_t ppc_subtype,
		const struct load_results* lr, struct mldr_fat_slice* slice)
{
	static char installed[2][PATH_MAX];
	struct slice_check check = { .fd = fd, .install = { { lr->dylinker_root, lr->root_path }, missing_backend } };

	if (lr->root_path == NULL)
	{
		// accepted limit: a loader in the prefix's upper layer is not seen here and may differ from this one
		// the prefix is not known yet: the installation that mldr is part of, as <root>/bin/mldr or
		// <root>/usr/libexec/darling/mldr
		char self[PATH_MAX - 16];
		const ssize_t got = readlink("/proc/self/exe", self, sizeof(self) - 1);
		if (got > 0)
		{
			self[got] = '\0';
			char* slash = strrchr(self, '/');
			if (slash != NULL)
			{
				*slash = '\0';
				snprintf(installed[0], PATH_MAX, "%s/..", self);
				snprintf(installed[1], PATH_MAX, "%s/../../..", self);
				check.install.roots[1] = installed[0];
				check.install.roots[2] = installed[1];
			}
		}
	}

	const bool root_known = lr->root_path != NULL;

	if (slice_may_run(slice, &check) || mldr_fat_select_runnable(header, length, file_size, fallbacks, nfallbacks,
			ppc_subtype, root_known ? slice_may_run : slice_seen_to_run, &check, slice) == MLDR_FAT_OK || !root_known)
		return;

	fprintf(stderr, "mldr: cannot run %s:\n", exec_path ? exec_path : "(unknown)");
	for (size_t i = 0; i < nfallbacks; i++)
	{
		struct mldr_fat_slice other;

		if (mldr_fat_select_chain(header, length, file_size, NULL, fallbacks[i], 0, NULL, 0, ppc_subtype, &other)
				!= MLDR_FAT_OK || slice_may_run(&other, &check))
			continue;
		fprintf(stderr, "  %s: %s\n", mldr_arch_name(other.cputype), check.why);
	}
	exit(1);
}

static void load_fat(int fd, cpu_type_t forced_arch, bool expect_dylinker, char** argv, struct load_results* lr) {
	uint8_t header[MLDR_FAT_MAX_HEADER];
	struct mldr_fat_slice slice;
	struct stat st;
	uint32_t native;
	// After the native slice: one the host also runs itself, then the guest architectures of the emulator
	// backend (emu/), in the order they are preferred. The list ends with a 0 that is not counted.
	static const uint32_t fallbacks[] = {
#if defined(__x86_64__)
		CPU_TYPE_X86,
#endif
#if DARLING_EMU_GUEST_X86_64
		CPU_TYPE_X86_64,
#endif
#if DARLING_EMU_GUEST_I386 && !defined(__x86_64__)
		CPU_TYPE_X86,
#endif
#if DARLING_EMU_GUEST_ARM64
		CPU_TYPE_ARM64,
#endif
#if DARLING_EMU_GUEST_PPC
		CPU_TYPE_POWERPC,
#endif
		0
	};
	const size_t nfallbacks = sizeof(fallbacks) / sizeof(fallbacks[0]) - 1;

#if defined(__x86_64__)
	native = CPU_TYPE_X86_64;
#elif defined(__aarch64__)
	native = CPU_TYPE_ARM64;
#else
	#error Unsupported CPU architecture
#endif

	if (fstat(fd, &st) != 0 || st.st_size < 0)
	{
		fprintf(stderr, "Cannot determine the size of the fat file.\n");
		exit(1);
	}

	ssize_t got = pread(fd, header, sizeof(header), 0);
	if (got < 0)
	{
		fprintf(stderr, "Cannot read fat file header.\n");
		exit(1);
	}

#if DARLING_EMU_GUEST_PPC
	const uint32_t ppc_subtype = emu_ppc_model() == EMU_PPC_MODEL_G4 ? MLDR_PPC_SUBTYPE_7400 : MLDR_PPC_SUBTYPE_750;
#else
	const uint32_t ppc_subtype = 0;
#endif

	// a preference for x86_64 where it has no room is not followed when the caller accepts something else
	uint32_t bprefs[4];
	memcpy(bprefs, lr->bprefs, sizeof(bprefs));
	for (int i = 0; !expect_dylinker && forced_arch == 0 && i < 4; i++)
	{
		if (bprefs[i] == CPU_TYPE_X86_64 && x86_64_unavailable() != NULL)
		{
			mldr_prefs_without_x86_64(header, (size_t) got, (uint64_t) st.st_size, lr->bprefs, bprefs);
			break;
		}
	}

	switch (mldr_fat_select_chain(header, (size_t) got, (uint64_t) st.st_size, bprefs, (uint32_t) forced_arch,
			native, fallbacks, nfallbacks, ppc_subtype, &slice))
	{
		case MLDR_FAT_OK:
			// a slice picked by preference or force that only an external emulator runs, or one whose
			// architecture is configured to replace the host's own route
			if (!expect_dylinker)
				maybe_exec_external_emulator(slice.cputype, argv);
			break;
		case MLDR_FAT_NO_MATCH:
			// nothing the host or an in-process backend runs: the first slice an external emulator is
			// configured for
			if (!expect_dylinker && forced_arch == 0)
			{
				static const uint32_t no_prefs[4] = {0, 0, 0, 0};

				for (size_t i = 0; emu_external_arch_order[i] != 0; i++)
				{
					struct mldr_fat_slice guest_slice;

					if (mldr_fat_select(header, (size_t) got, (uint64_t) st.st_size, no_prefs, 0,
							emu_external_arch_order[i], 0, &guest_slice) == MLDR_FAT_OK)
						maybe_exec_external_emulator(guest_slice.cputype, argv);
				}
			}
			fprintf(stderr, "No supported architecture found in fat binary.\n");
			exit(1);
		default:
			fprintf(stderr, "Malformed fat file header.\n");
			exit(1);
	}

	// the native slice runs; a dynamic loader's architecture is given by its program. A forced or preferred slice
	// is taken as given: what it lacks is reported by the loading.
	bool preferred = false;
	for (int i = 0; i < 4; i++)
		preferred = preferred || bprefs[i] == slice.cputype;
	if (!expect_dylinker && slice.cputype != native && external_guest_cputype == 0 && !preferred)
		require_runnable_slice(fd, header, (size_t) got, (uint64_t) st.st_size, fallbacks, nfallbacks, ppc_subtype,
			lr, &slice);

	// the slice offset has to be representable as a file offset (32-bit builds
	// without large file support cannot address more)
	off_t slice_offset = (off_t) slice.offset;
	if (slice_offset < 0 || (uint64_t) slice_offset != slice.offset ||
			lseek(fd, slice_offset, SEEK_SET) == -1)
	{
		fprintf(stderr, "Cannot seek to selected arch in fat binary.\n");
		exit(1);
	}

	if (slice.cputype & CPU_ARCH_ABI64) {
#if defined(__x86_64__) || defined(__aarch64__)
		if (!expect_dylinker)
			require_x86_64_address_space(slice.cputype);
		load64(fd, expect_dylinker, lr);
#else
		abort();
#endif
	} else {
#if !__x86_64__
		load32(fd, expect_dylinker, lr);
#else
		if (!big_endian_guest_in_process(slice.cputype == CPU_TYPE_POWERPC))
		{
			// a PowerPC slice that this build cannot run (no PowerPC guest): not an i386 program
			if (slice.cputype == CPU_TYPE_POWERPC)
			{
				fprintf(stderr, "mldr: cannot run the PowerPC program %s: this Darling was built without PowerPC support\n",
					exec_path ? exec_path : "(unknown)");
				exit(1);
			}
			require_i386_in_process();
		}
		load32(fd, expect_dylinker, lr);
#endif
	}
};

#if defined(__x86_64__) || defined(__aarch64__)
#define GEN_64BIT
#include "loader.c"
#include "stack.c"
#undef GEN_64BIT
#endif

#define GEN_32BIT
#include "loader.c"
#include "stack.c"
#undef GEN_32BIT

int native_prot(int prot)
{
	int protOut = 0;

	if (prot & VM_PROT_READ)
		protOut |= PROT_READ;
	if (prot & VM_PROT_WRITE)
		protOut |= PROT_WRITE;
	if (prot & VM_PROT_EXECUTE)
		protOut |= PROT_EXEC;

	return protOut;
}

// The architecture the calls to darlingserver name (resources/dserver-rpc-defs.h); rpc_arch.h has the rule.
int mldr_rpc_architecture(void)
{
	return mldr_rpc_architecture_of(&mldr_load_results);
}

#if defined(__x86_64__)
// Whether this mldr runs a 32-bit big-endian image (`big_endian`) itself: a PowerPC image, through the emulator
// backend (emu/ppc/emu_ppc.h), when the build has it.
static bool big_endian_guest_in_process(bool big_endian)
{
#if DARLING_EMU_GUEST_PPC
	return big_endian;
#else
	(void)big_endian;
	return false;
#endif
}

// This mldr runs an i386 image itself, in the processor's compatibility mode (emu/emu_compat32.h). Exits when it
// cannot: the build has no i386 backend, or the kernel runs no 32-bit code.
static void require_i386_in_process(void)
{
#if DARLING_EMU_COMPAT32
	char why[160];
	if (emu_compat32_supported(why, sizeof(why)))
		return;
	fprintf(stderr, "mldr: cannot run the i386 program %s: %s\n", exec_path ? exec_path : "(unknown)", why);
#else
	fprintf(stderr, "mldr: cannot run the i386 program %s: this build has no i386 backend (DARLING_EMU_GUESTS)\n",
		exec_path ? exec_path : "(unknown)");
#endif
	exit(1);
}
#endif

// The architecture this mldr is built for, and whether it runs `cputype` itself, as the host's own code
#if defined(__x86_64__)
#define MLDR_SELF_CPU_TYPE CPU_TYPE_X86_64
#elif defined(__aarch64__)
#define MLDR_SELF_CPU_TYPE CPU_TYPE_ARM64
#else
#error Unsupported CPU architecture
#endif

static bool host_runs_cputype(uint32_t cputype)
{
	return cputype == MLDR_SELF_CPU_TYPE;
}

static const char* env_get(const char* name)
{
	return getenv(name);
}

// The external emulator backend (emu/emu_external.h): if an image of `cputype` is to run under an external
// emulator, replaces this process with `<emulator> <its arguments> <loader> <argv[1]...>`. Returns when the
// image stays here; exits if the configuration is unusable or the emulator cannot be executed.
static void maybe_exec_external_emulator(uint32_t cputype, char** argv)
{
	struct emu_external_config config;
	char error[256];
	char self[EMU_EXTERNAL_PATH_MAX];
	char default_loader[EMU_EXTERNAL_PATH_MAX];
	const char* arch = emu_external_arch_name(cputype);
	enum emu_external_config_result result;
	bool in_process;
	int argc = 0;
	char** nargv;
	size_t nargv_size;
	ssize_t len;

	if (arch == NULL || argv == NULL || !emu_external_is_set(cputype, env_get))
		return;

	len = readlink("/proc/self/exe", self, sizeof(self) - 1);
	if (len < 0)
		len = 0;
	self[len] = '\0';
	emu_external_default_loader(self, MLDR_SELF_CPU_TYPE, cputype, default_loader, sizeof(default_loader));

	result = emu_external_config_get(cputype, env_get, default_loader, &config,
			error, sizeof(error));

	in_process = (cputype & CPU_ARCH_ABI64) ? mldr_emulated_cputype64((int32_t) cputype)
		: mldr_emulated_cputype32((int32_t) cputype);
#if DARLING_EMU_COMPAT32
	// i386 runs here only where the kernel runs 32-bit code
	if (in_process && cputype == CPU_TYPE_X86)
	{
		char why[160];
		in_process = emu_compat32_supported(why, sizeof(why));
	}
#endif
	if (!emu_external_wanted(host_runs_cputype(cputype), in_process, result != EMU_EXTERNAL_NOT_CONFIGURED,
			config.replace_native, external_guest_cputype != 0))
		return;

	if (result == EMU_EXTERNAL_INVALID)
	{
		fprintf(stderr, "mldr: cannot run the %s program %s under an external emulator: %s\n", arch, exec_path, error);
		exit(1);
	}

	while (argv[argc] != NULL)
		++argc;

	nargv_size = EMU_EXTERNAL_MAX_WORDS + (size_t) argc + 2;
	nargv = (char**) calloc(nargv_size, sizeof(char*));
	if (nargv == NULL)
	{
		fprintf(stderr, "Out of memory\n");
		exit(1);
	}
	if (emu_external_argv(&config, argc, argv, nargv, nargv_size) < 0)
	{
		fprintf(stderr, "mldr: " EMU_EXTERNAL_ENV_PREFIX "%s has more than %d words\n", arch, EMU_EXTERNAL_MAX_WORDS);
		exit(1);
	}

	// The emulator sets the loader's argv[0] itself, so a path given after the '!' in argv[0] travels in the
	// environment. A path taken from argv[1] is still argv[1] for the loader.
	if (pass_nofile_on_reexec() != 0 || setenv(EMU_EXTERNAL_GUEST_ENV, arch, 1) != 0 ||
			(exec_path_explicit && setenv(EMU_EXTERNAL_EXEC_PATH_ENV, exec_path, 1) != 0))
	{
		perror("mldr: cannot set the environment for the external emulator");
		exit(1);
	}

	execv(nargv[0], nargv);

	fprintf(stderr, "mldr: cannot execute the %s emulator %s: %s\n", arch, nargv[0], strerror(errno));
	exit(1);
}

// Every thread of a Darling process holds a socket to darlingserver, which the socket
// bitmap numbers counting down from the Linux soft limit. A Darwin thread holds no
// descriptor and RLIMIT_NOFILE doesn't count the kernel's own resources, but with the
// usual soft limit of 1024 the sockets took numbers the guest could otherwise use, and
// a process could not have more than about a thousand threads (macOS allows thousands,
// see kern.num_taskthreads). So the limit the guest sees stays the one the process was
// started with (libsystem_kernel keeps and enforces it, see its nofile_limit.c), and the
// Linux soft limit is raised to the top of the bitmap's range where the hard limit allows.
static void reserve_descriptor_space(void) {
	struct rlimit limit;

	if (getrlimit(RLIMIT_NOFILE, &limit) != 0) {
		return;
	}

	if (!have_inherited_nofile) {
		// the first Darling process of its tree: the guest gets the limit it was started with
		inherited_nofile[0] = limit.rlim_cur > UINT_MAX ? UINT_MAX : (unsigned int) limit.rlim_cur;
		inherited_nofile[1] = limit.rlim_max > UINT_MAX ? UINT_MAX : (unsigned int) limit.rlim_max;
		have_inherited_nofile = true;
	}

	rlim_t wanted = limit.rlim_max < SOCKET_BITMAP_MAX_LIMIT ? limit.rlim_max : SOCKET_BITMAP_MAX_LIMIT;
	if (limit.rlim_cur < wanted) {
		limit.rlim_cur = wanted;
		// if it fails, the sockets count down from the old limit as before
		setrlimit(RLIMIT_NOFILE, &limit);
	}
}

// Before mldr executes itself or another loader for the same program, so that the new
// run doesn't take the Linux limit raised by reserve_descriptor_space() for the guest's.
static int pass_nofile_on_reexec(void) {
	char value[32];

	if (!have_inherited_nofile) {
		return 0;
	}

	snprintf(value, sizeof(value), "%u,%u", inherited_nofile[0], inherited_nofile[1]);
	return setenv("__mldr_nofile", value, 1);
}

// Given that there's no proper way of passing special parameters to the binary loader
// via execve(), we must do this via env variables
static void process_special_env(struct load_results* lr) {
	const char* str;
	static char root_path[4096];

	lr->bprefs[0] = lr->bprefs[1] = lr->bprefs[2] = lr->bprefs[3] = 0;
	str = getenv("__mldr_bprefs");

	if (str != NULL) {
		sscanf(str, "%x,%x,%x,%x", &lr->bprefs[0], &lr->bprefs[1], &lr->bprefs[2], &lr->bprefs[3]);
	}

	// Without a path the static address would name an abstract socket, which is not where
	// darlingserver listens.
	str = getenv("__mldr_sockpath");

	if (str == NULL || str[0] == '\0' || strlen(str) > sizeof(__dserver_socket_address_data.sun_path) - 1) {
		fprintf(stderr, "mldr: __mldr_sockpath is missing, empty or too long; start programs through darling\n");
		exit(1);
	}
	strncpy(__dserver_socket_address_data.sun_path, str, sizeof(__dserver_socket_address_data.sun_path) - 1);
	__dserver_socket_address_data.sun_path[sizeof(__dserver_socket_address_data.sun_path) - 1] = '\0';

	lr->socket_path = __dserver_socket_address_data.sun_path;

	lr->lifetime_pipe = -1;
	str = getenv("__mldr_lifetime_pipe");

	if (str != NULL) {
		sscanf(str, "%i", &lr->lifetime_pipe);
	}

	// the Darwin RLIMIT_NOFILE of the process that exec'd us; libsystem_kernel
	// keeps it apart from the Linux limit, which must stay above our RPC sockets
	str = getenv("__mldr_nofile");

	if (str != NULL) {
		unsigned int cur, max;
		if (sscanf(str, "%u,%u", &cur, &max) == 2 && cur <= max) {
			inherited_nofile[0] = cur;
			inherited_nofile[1] = max;
			have_inherited_nofile = true;
		}
	}

	reserve_descriptor_space();

	str = getenv("__mldr_DYLD_ROOT_PATH");

	if (str != NULL && lr->root_path == NULL) {
		strncpy(root_path, str, sizeof(root_path) - 1);
		root_path[sizeof(root_path) - 1] = '\0';
		lr->root_path = root_path;
		lr->root_path_length = strlen(lr->root_path);
	}

	// root_path stays the prefix for such a child: executable paths are made relative to it
	lr->dylinker_root = mldr_inherited_dylinker_root(str, getenv("__DARLING_SYSTEM_ROOT"));
};

static void unset_special_env() {
	unsetenv("__mldr_bprefs");
	unsetenv("__mldr_sockpath");
	unsetenv("__mldr_lifetime_pipe");
	unsetenv("__mldr_nofile");
	unsetenv(LAYOUT_RETRY_ENV);
	unsetenv(EMU_EXTERNAL_GUEST_ENV);
	unsetenv(EMU_EXTERNAL_EXEC_PATH_ENV);
	// main() renames the explicit root to the inherited one's name, and dyld takes the first of two
	if (getenv("__mldr_DYLD_ROOT_PATH"))
		unsetenv("__DARLING_SYSTEM_ROOT");
};

int __mldr_inherited_nofile_limit(unsigned int limits[2]) {
	if (!have_inherited_nofile) {
		return -1;
	}

	limits[0] = inherited_nofile[0];
	limits[1] = inherited_nofile[1];
	return 0;
};

static socket_bitmap_t socket_bitmap = {
	.mutex = PTHREAD_MUTEX_INITIALIZER,
	.next_index = 0,
	.bits = NULL,
	.bit_length = 0,
	.highest = -1,
};

void __mldr_socket_bitmap_prefork(void) {
	socket_bitmap_fork_prepare(&socket_bitmap);
}

void __mldr_socket_bitmap_postfork_parent(void) {
	socket_bitmap_fork_parent(&socket_bitmap);
}

// In a fork's child there is only one thread, but the bitmap's mutex may have
// been held by another thread of the parent at the fork. Reinitialize it, both
// for the libc fork path and for forks that bypass the host libc (where the
// postfork_child elf call runs this first).
void __mldr_socket_bitmap_postfork_child(void) {
	pthread_mutex_init(&socket_bitmap.mutex, NULL);
}

int __mldr_hide_fd(int fd) {
	int hidden = socket_bitmap_place(&socket_bitmap, fd);

	if (hidden != fd)
		close(fd);
	if (hidden >= 0)
		fcntl(hidden, F_SETFD, FD_CLOEXEC);
	return hidden;
}

int __mldr_create_rpc_socket(void) {
	int pre_fd = -1;
	int fd = -1;

	pre_fd = socket(AF_UNIX, SOCK_DGRAM, 0);
	if (pre_fd < 0) {
		goto err_out;
	}

	fd = socket_bitmap_place(&socket_bitmap, pre_fd);
	if (fd < 0) {
		goto err_out;
	}

	if (fd != pre_fd) {
		close(pre_fd);
	}
	pre_fd = -1;

	int fd_flags = fcntl(fd, F_GETFD);
	if (fd_flags < 0) {
		goto err_out;
	}
	if (fcntl(fd, F_SETFD, fd_flags | FD_CLOEXEC) < 0) {
		goto err_out;
	}

	sa_family_t family = AF_UNIX;
	if (bind(fd, (const struct sockaddr*)&family, sizeof(family)) < 0) {
		goto err_out;
	}

	// only darlingserver sends to this socket; the kernel then drops datagrams from any other sender
	if (connect(fd, (const struct sockaddr*)&__dserver_socket_address_data, sizeof(__dserver_socket_address_data)) < 0) {
		goto err_out;
	}

out:
	return fd;

err_out:
	if (fd >= 0) {
		socket_bitmap_put(&socket_bitmap, fd);
		close(fd);
	}

	if (pre_fd >= 0) {
		close(pre_fd);
	}

	return -1;
};

void __mldr_close_rpc_socket(int socket) {
	close(socket);
	socket_bitmap_put(&socket_bitmap, socket);
};

// Blocking calls wait in recvmsg() on a datagram socket, which is not told that darlingserver died. So that no
// process outlives it, the kernel is asked to kill this one when the server's end of its life FIFO closes (without
// a PID namespace nothing else ends the container's processes). The descriptor is the watch: the guest guards it
// and hands it on across execve() in place of the lifetime pipe, and a forked child opens its own.
// Returns -1 when the server has no such FIFO.
static int __mldr_open_server_watch(void) {
	char path[sizeof(__dserver_socket_address_data.sun_path) + sizeof(".darlingserver.alive")];
	const char* socket_path = __dserver_socket_address_data.sun_path;
	const char* slash = strrchr(socket_path, '/');
	if (slash == NULL)
		return -1;
	snprintf(path, sizeof(path), "%.*s/.darlingserver.alive", (int)(slash - socket_path), socket_path);

	int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return -1;

	struct stat st;
	if (fstat(fd, &st) != 0 || !S_ISFIFO(st.st_mode)) {
		close(fd);
		return -1;
	}

	int placed = socket_bitmap_place(&socket_bitmap, fd);
	if (placed < 0)
		placed = fd;
	else if (placed != fd)
		close(fd);

	// F_DUPFD does not copy the flag
	fcntl(placed, F_SETFD, FD_CLOEXEC);

	if (fcntl(placed, F_SETOWN, getpid()) != 0 || fcntl(placed, F_SETSIG, SIGKILL) != 0
		|| fcntl(placed, F_SETFL, O_NONBLOCK | O_ASYNC) != 0) {
		close(placed);
		socket_bitmap_put(&socket_bitmap, placed);
		return -1;
	}

	// No signal comes for a server that was gone before this: end now then. Reading finds end of file when there is
	// no writer left (poll() would not report POLLHUP, there having been none since the open).
	char none;
	if (read(placed, &none, 1) == 0) {
		fprintf(stderr, "darlingserver is gone\n");
		raise(SIGKILL);
	}

	return placed;
}

int __mldr_create_process_lifetime_pipe(int* fds) {
	// These pipes are not required for Linux 5.3 or newer,
	// we already have pidfd_open. The process keeps its watch on the server in their place.
	if (is_kernel_at_least(5, 3)) {
		fds[0] = -1;
		fds[1] = __mldr_open_server_watch();
		return 0;
	}

	int pre_fds[2] = { -1, -1 };
	fds[0] = fds[1] = -1;
	if (pipe(pre_fds) == -1) {
		goto err_out;
	}

	for (int i = 0; i < 2; ++i) {
		fds[i] = socket_bitmap_place(&socket_bitmap, pre_fds[i]);
		if (fds[i] < 0) {
			goto err_out;
		}

		if (fds[i] != pre_fds[i]) {
			close(pre_fds[i]);
		}
		pre_fds[i] = -1;
	}

	return 0;

err_out:
	for (int i = 0; i < 2; ++i) {
		if (fds[i] >= 0) {
			socket_bitmap_put(&socket_bitmap, fds[i]);
			close(fds[i]);
		}

		if (pre_fds[i] >= 0) {
			close(pre_fds[i]);
		}
	}

	return -1;
}

void __mldr_close_process_lifetime_pipe(int fd) {
	if (fd != -1) {
		close(fd);
		socket_bitmap_put(&socket_bitmap, fd);
	}
}

// Whether nothing is mapped in a range. An error other than a conflict counts as free: the mappings that follow report it.
static bool is_range_free(unsigned long start, unsigned long length) {
	void* probe = compatible_mmap((void*)start, length, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (probe == MAP_FAILED)
		return errno != EEXIST;

	munmap(probe, length);
	return probe == (void*)start;
}

#if defined(__x86_64__)
// Where the shared region of a 64-bit Intel process starts since macOS 11. dyld maps a shared cache (that of a Simulator
// runtime, for one) there at the fixed addresses it was built for, over whatever is in the way.
#define SHARED_REGION_START 0x7ff800000000UL

// Whether the kernel has kept the host's libraries and the vdso out of the shared region. The Linux stack always is in the
// upper part of the region; nothing of it is needed once the program runs, so it does not count.
static bool is_shared_region_free(void) {
	const unsigned long stack_margin = 1024 * 1024;
	unsigned long end = ((unsigned long)__builtin_frame_address(0) - stack_margin) & ~(PAGE_SIZE - 1UL);

	// Without address space randomization the libraries are always right below the stack, where no cache reaches.
	int persona = personality(0xffffffff);
	if (persona != -1 && (persona & ADDR_NO_RANDOMIZE))
		return true;

	return end <= SHARED_REGION_START || is_range_free(SHARED_REGION_START, end - SHARED_REGION_START);
}
#endif

// The Linux stack, the vdso and other early mappings land at a random place
// near the top of the address space, which is where the Darwin commpage and the
// main thread stack below it have to go (on every architecture, the commpage
// address is fixed). Now and then the kernel puts one of them in that range. If
// it is taken, execute ourselves again to get another placement. The same goes
// for host libraries in the shared region of a 64-bit Intel process.
static void ensure_top_range_free(struct load_results* lr, bool is_64_bit, unsigned long stack_size) {
#if DARLING_EMU_GUEST32
	// An emulated 32-bit guest is not a 32-bit host process: the host's stack is far above 4 GiB, and
	// emu_space32_setup() places the commpage (fixed, 0xffff0000) and the stack in the guest's own space, so there is
	// nothing to probe or to retry by executing again (commpage_address() below is the host's own 32-bit one, not the
	// guest's).
	if (mldr_emulated32(lr))
		return;
#endif
#if DARLING_EMU_GUEST_ARM64
	// This fixed ARM64 address is separate from the x86-64 stack range.
	if (lr->emulated_arm64)
		return;
#endif
	unsigned long start = commpage_address(is_64_bit) - stack_size;
	unsigned long length = commpage_length(is_64_bit) + stack_size;

	bool is_free = is_range_free(start, length);
#if defined(__x86_64__)
	if (is_free && is_64_bit)
		is_free = is_shared_region_free();
#endif
	if (is_free)
		return;

	const char* str = getenv(LAYOUT_RETRY_ENV);
	int retries = 0;
	if (str != NULL) {
		char* end = NULL;
		errno = 0;
		long value = strtol(str, &end, 10);
		if (str[0] < '0' || str[0] > '9' || end == str ||
		    *end != '\0' || errno == ERANGE ||
		    value < 0 || value >= LAYOUT_RETRY_MAX)
			return; // invalid or exhausted retry budget
		retries = (int)value;
	}

	// Without address space randomization the Linux stack always sits at the
	// very top of a 32-bit address space, so another try would find the same
	// layout. The Darwin stack and commpage are placed by us regardless, so
	// randomization is only given up for the Linux-side placement.
	int persona = personality(0xffffffff);
	if (persona != -1 && (persona & ADDR_NO_RANDOMIZE))
		personality(persona & ~ADDR_NO_RANDOMIZE);

	char selfpath[1024];
	ssize_t len = readlink("/proc/self/exe", selfpath, sizeof(selfpath) - 1);
	if (len == -1)
		return;
	selfpath[len] = '\0';

	char count[16];
	snprintf(count, sizeof(count), "%d", retries + 1);
	if (pass_nofile_on_reexec() != 0 || setenv(LAYOUT_RETRY_ENV, count, 1) != 0)
		return;

	execv(selfpath, lr->argv);
	unsetenv(LAYOUT_RETRY_ENV);
}

static void setup_space(struct load_results* lr, bool is_64_bit) {
	struct rlimit limit;
	getrlimit(RLIMIT_STACK, &limit);
	// allocate a few pages 16 pages if it's less than the limit; otherwise, allocate the limit
	unsigned long size = PAGE_SIZE * 16;
	if (limit.rlim_cur != RLIM_INFINITY && limit.rlim_cur < size) {
		size = limit.rlim_cur;
	}

#if DARLING_EMU_GUEST_ARM64
	if (lr->emulated_arm64) {
		// The host cannot grow a stack on a Dynarmic memory callback:
		// Linux sees the host SP. Map the guest stack to its limit and
		// let Linux commit its anonymous pages when the guest uses them.
		const unsigned long max_stack = 8UL * 1024 * 1024;
		size = (limit.rlim_cur == RLIM_INFINITY) ? max_stack : limit.rlim_cur;
		size = PAGE_ALIGN(size);
	}
#endif
	ensure_top_range_free(lr, is_64_bit, size);

#if DARLING_EMU_GUEST32
	if (mldr_emulated32(lr)) {
		// guest memory: the commpage and the stack below it are placed by the guest's allocator
		emu_space32_setup(lr, size);
		// the host libraries the guest calls allocate below 4 GiB from now on, so that the guest can hold what they
		// return (emu/emu_lowheap32.h)
		if (mldr_lowheap32_wanted(lr))
			emu_lowheap32_enable();
	} else {
#endif
#if DARLING_EMU_GUEST_ARM64
	if (lr->emulated_arm64) {
		lr->stack_top = emu_arm64_setup_commpage();
	} else
#endif
	{
		commpage_setup_arch(is_64_bit, lr->emulated_x86_64);

	// Using the default stack top would cause the stack to be placed just above the commpage
	// and would collide with it eventually.
	// Instead, we manually allocate a new stack below the commpage.
#if __x86_64__ || __aarch64__
	lr->stack_top = commpage_address_arch(true, lr->emulated_x86_64);
#else
	#error Unsupported architecture
#endif
	}

	// The personality is inherited across fork and exec, so drop whatever the
	// previous process of this tree had; the main executable's header decides
	// again in mldr_apply_exec_policy().
	mldr_apply_exec_policy(lr, false, 0);

	lr->stack_map_size = size;
	if (compatible_mmap((void*)(lr->stack_top - size), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_GROWSDOWN, -1, 0) == MAP_FAILED) {
		fprintf(stderr, "Failed to allocate stack of %lu bytes: %d (%s)\n", size, errno, strerror(errno));
		exit(1);
	}
#if DARLING_EMU_GUEST_ARM64
	if (lr->emulated_arm64)
		emu_arm64_register_memory(lr->stack_top - size, size, PROT_READ | PROT_WRITE);
#endif
#if DARLING_EMU_GUEST32
	}
#endif

	unset_special_env();

	lr->kernfd = __mldr_create_rpc_socket();
	if (lr->kernfd < 0) {
		fprintf(stderr, "Failed to create socket\n");
		exit(1);
	}

	__dserver_main_thread_socket_fd = lr->kernfd;

	int lifetime_pipe[2];

	// this process is created using exec from another Darling process.
	// darlingserver should already have the read pipe, so we don't need
	// to check that in.
	if (lr->lifetime_pipe != -1) {
		// move the existing pipe to a higher fd number, and invalidate
		// the old fd to prevent interfering with fds provided by
		// socket_bitmap_get
		lifetime_pipe[1] = socket_bitmap_place(&socket_bitmap, lr->lifetime_pipe);
		if (lifetime_pipe[1] < 0) {
			// it could not be moved; keep it where it is
			lifetime_pipe[1] = lr->lifetime_pipe;
		} else if (lifetime_pipe[1] != lr->lifetime_pipe) {
			close(lr->lifetime_pipe);
		}

		lifetime_pipe[0] = -1;
		// execve() in the guest cleared the flag to hand the descriptor over
		if (is_kernel_at_least(5, 3))
			fcntl(lifetime_pipe[1], F_SETFD, FD_CLOEXEC);
	} else {
		if (__mldr_create_process_lifetime_pipe(lifetime_pipe) == -1) {
			fprintf(stderr, "Failed to create process lifetime pipe: %d (%s)\n", errno, strerror(errno));
			exit(1);
		}
	}

	lr->lifetime_pipe = lifetime_pipe[1];

	// store the write end of the pipe; the read end is sent to darlingserver.
	__dserver_process_lifetime_pipe_fd = lifetime_pipe[1];

	int dummy_stack_variable;
	if (dserver_rpc_checkin(false, 0, &dummy_stack_variable, lifetime_pipe[0]) < 0) {
		fprintf(stderr, "Failed to checkin with darlingserver\n");
		exit(1);
	}

	// keep our write end while closing the unused read end.
	__mldr_close_process_lifetime_pipe(lifetime_pipe[0]);

	if (!lr->root_path) {
		static char vchroot_buffer[4096];
		uint64_t vchroot_path_length = 0;

		int code = dserver_rpc_vchroot_path(vchroot_buffer, sizeof(vchroot_buffer), &vchroot_path_length);
		if (code < 0) {
			fprintf(stderr, "Failed to retrieve vchroot path from darlingserver: %d\n", code);
			exit(1);
		}

		if (vchroot_path_length >= sizeof(vchroot_buffer)) {
			fprintf(stderr, "Vchroot path is too large for buffer\n");
			exit(1);
		} else if (vchroot_path_length > 0) {
			lr->root_path = vchroot_buffer;
			lr->root_path_length = vchroot_path_length;
		}
	}
};

// The code signing state darlingserver recorded for this process; false when
// it cannot be read.
static bool own_code_signing_state(dserver_cs_state_t* state) {
	return dserver_rpc_cs_get_state(0, state, sizeof(*state)) == 0;
}

static void format_executable_hash(char* str, const uint8_t hash[DSERVER_CS_CDHASH_LEN]) {
	static const char hex[] = "0123456789abcdef";
	_Static_assert(MLDR_EXECUTABLE_HASH_STRING_SIZE == 2 * DSERVER_CS_CDHASH_LEN + 1,
		"executable hash string must hold the full hash");
	for (size_t i = 0; i < DSERVER_CS_CDHASH_LEN; ++i) {
		str[2 * i] = hex[hash[i] >> 4];
		str[2 * i + 1] = hex[hash[i] & 15];
	}
	str[2 * DSERVER_CS_CDHASH_LEN] = '\0';
}

// What is wrong with the registered image's signature, or NULL if nothing is.
static const char* code_signing_problem(void) {
	dserver_cs_state_t state;

	if (!own_code_signing_state(&state))
		return "could not be checked";

	switch (state.status) {
		case dserver_cs_status_valid: return NULL;
		case dserver_cs_status_unsigned: return "is missing";
		case dserver_cs_status_invalid: return "is not valid";
		default: return "could not be checked";
	}
}

// Refuses to start the executable. On macOS, a program whose code signature
// is rejected at launch does not make exec fail with an errno: the new process
// is killed with SIGKILL (crash reports name the CODESIGNING termination
// namespace, see Apple's "Understanding the exception types in a crash
// report"). By the time mldr runs, the Linux exec has happened as well, so
// mldr does the same, before anything of the image is mapped. The message is
// Darling's addition; macOS logs the reason to the system log instead.
static void __attribute__((noreturn)) refuse_executable(const char* problem) {
	fprintf(stderr, "mldr: %s: refusing to run it: its code signature %s\n",
		exec_path ? exec_path : "(unknown)", problem);
	fflush(stderr);
	kill(getpid(), SIGKILL);
	_exit(1);
}

// Hands the executable about to be mapped (the slice at `image_offset`) to
// darlingserver, which reads its code signature and records it as the
// process's signing state, the state csops() reports. This runs on every exec,
// after the check-in and before anything is mapped. What happens next depends
// on the process's code signing policy (`CodeSigningPolicy` in the
// org.darlinghq.security domain, as darlingserver recorded it when the
// process started):
//   - off (the default): nothing; the result is not looked at;
//   - warn: an image that `enforce` would refuse is reported on stderr, and
//     runs;
//   - enforce: an image darlingserver does not report as validly signed is
//     not started (refuse_executable()).
// An unknown policy value is treated as `enforce`. If darlingserver cannot be
// asked for the policy, it is taken to be `off`, as in dyld.
//
// Under `enforce`, the whole file is first copied into a sealed snapshot
// (mldr_snapshot_image()); darlingserver checks the snapshot and the image is
// mapped from it, so the file changing between the check and the mapping
// does not matter. This costs a copy of the file in memory, which is why it is
// done only under `enforce`. Without it, the file is checked and mapped as it
// is.
//
// Whatever the policy, the read-only segments of the images mldr maps are
// sealed (`lr->seal_images`, see seal_segment()) when `SealImages` is on and
// the program uses the hardened runtime (CS_RUNTIME) without the
// get-task-allow entitlement, i.e. when it is not meant to be debugged. dyld
// applies the same rule to the images it loads. Not in 32-bit processes,
// which Linux has no mseal() for.
//
// Returns the descriptor to map the image from, positioned at `image_offset`:
// `fd` itself, or the snapshot, which the caller closes after mapping.
static int code_signing_gate(int fd, uint64_t image_offset, struct load_results* lr) {
	dserver_cs_state_t state;
	uint32_t policy = dserver_code_signing_policy_off;
	uint32_t flags = 0;
	int code;
	bool launch_requirement = false;

	if (own_code_signing_state(&state))
		policy = state.code_signing_policy;
	if (policy > dserver_code_signing_policy_enforce)
		policy = dserver_code_signing_policy_enforce;

	// A failed policy query must not admit an image whose checkout has a requirement.
	if (dserver_rpc_cs_has_launch_requirement(&launch_requirement) < 0)
		refuse_executable("launch requirement could not be read");

	if (launch_requirement || policy == dserver_code_signing_policy_enforce) {
		int snapshot = mldr_snapshot_image(fd);
		if (snapshot < 0) {
			char problem[128];
			snprintf(problem, sizeof(problem), "could not be checked (the file cannot be copied: %s)", strerror(-snapshot));
			refuse_executable(problem);
		}
		if (lseek(snapshot, (off_t)image_offset, SEEK_SET) != (off_t)image_offset)
			refuse_executable("could not be checked (the image is outside the file)");
		fd = snapshot;
	}

	if (launch_requirement) {
		code = dserver_rpc_cs_register_launch_image(fd, image_offset, &flags);
		if (code < 0 || !(flags & CS_VALID))
			refuse_executable("does not satisfy the launch requirement");
	} else {
		code = dserver_rpc_cs_register_image(fd, image_offset, &flags);
	}

	if (policy == dserver_code_signing_policy_enforce) {
		// under enforce, darlingserver reports CS_VALID only for a valid signature
		if (code < 0)
			refuse_executable("could not be checked");
		if (!(flags & CS_VALID)) {
			const char* problem = code_signing_problem();
			refuse_executable(problem ? problem : "is not valid");
		}
	} else if (policy == dserver_code_signing_policy_warn) {
		// without enforce, darlingserver reports CS_VALID for every image, so the status tells
		const char* problem = (code < 0) ? "could not be checked" : code_signing_problem();
		if (problem) {
			fprintf(stderr, "mldr: warning: %s: its code signature %s; "
				"code signing enforcement would refuse to run it\n",
				exec_path ? exec_path : "(unknown)", problem);
		}
	}

	if (code == 0) {
		dserver_executable_hashes_t hashes;
		if (dserver_rpc_cs_get_executable_hashes(&hashes) == 0) {
			format_executable_hash(lr->executable_cdhash, hashes.cdhash);
			format_executable_hash(lr->executable_boothash, hashes.boothash);
		}
	}

	// the configuration is read only for a program the setting could apply to
	if (code == 0 && (flags & (CS_VALID | CS_RUNTIME | CS_GET_TASK_ALLOW)) == (CS_VALID | CS_RUNTIME)) {
		dserver_system_config_t config;
		if (dserver_rpc_get_system_config(&config, sizeof(config)) == 0 && config.seal_images)
			lr->seal_images = true;
	}

	return fd;
}

// Seals a read-only segment that was just mapped (see code_signing_gate()):
// it can no longer be made writable, unmapped or replaced. Only the part that
// is mapped from the file is sealed. A host kernel without mseal() (before
// Linux 6.10) leaves the segment unsealed, without a message (dyld reports
// that once per process); other failures are reported and the program runs.
static void seal_segment(const char* name, uintptr_t address, uint64_t file_size, int prot) {
	int ret = mldr_seal_range((void*)address, (size_t)file_size, prot);
	if (ret < 0 && ret != -ENOSYS) {
		fprintf(stderr, "mldr: warning: cannot seal %.16s of %s: %s\n", name,
			exec_path ? exec_path : "(unknown)", strerror(-ret));
	}
}

static void start_thread(struct load_results* lr) {
	// An emulated guest's main thread runs in the emulator backend (neither returns).
#if DARLING_EMU_GUEST_ARM64
	if (lr->emulated_arm64)
		emu_arm64_start_main_thread(lr);
#endif
#if DARLING_EMU_GUEST_X86_64
	if (lr->emulated_x86_64)
		emu_start_main_thread(lr);
#endif
#if DARLING_EMU_GUEST_I386
	if (lr->emulated_i386)
		emu_start_main_thread32(lr);
#endif
#if DARLING_EMU_GUEST_PPC
	if (lr->emulated_ppc)
		emu_ppc_start_main_thread(lr);
#endif
#ifdef __x86_64__
	__asm__ volatile(
		"mov %1, %%rsp\n"
		"jmpq *%0"
		::
		"m"(lr->entry_point),
		"r"(lr->stack_top)
		:
	);
#elif defined(__aarch64__)
	__asm__ volatile(
		"mov sp, %1\n"
		"br %0"
		::
		"r"(lr->entry_point),
		"r"(lr->stack_top)
		:
	);
#elif defined(__arm__)
	__asm__ volatile(
		"mov sp, %1\n"
		"bx %0"
		::
		"r"(lr->entry_point),
		"r"(lr->stack_top)
		:
	);
#else
#       error Unsupported platform!
#endif
};

static bool is_kernel_at_least(int major, int minor) {
	if (kernel_major == -1) {
		struct utsname uname_info;
		if (uname(&uname_info) == -1) {
			return false;
		}
		kernel_major = 0;
		kernel_minor = 0;
		size_t pos = 0;
		while (uname_info.release[pos] != '\0' && uname_info.release[pos] != '.') {
			kernel_major = kernel_major * 10 + uname_info.release[pos] - '0';
			++pos;
		}
		++pos;
		while (uname_info.release[pos] != '\0' && uname_info.release[pos] != '.') {
			kernel_minor = kernel_minor * 10 + uname_info.release[pos] - '0';
			++pos;
		}
	}

	if (major != kernel_major) {
		return kernel_major > major;
	}

	return kernel_minor >= minor;
}

void* compatible_mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset) {
	// MAP_FIXED_NOREPLACE is not supported on WSL1 (Linux < 4.17).
	bool fixed_noreplace_hack = false;
	if ((flags & MAP_FIXED_NOREPLACE) && !is_kernel_at_least(4, 17)) {
		flags &= ~MAP_FIXED_NOREPLACE;
		fixed_noreplace_hack = true;
	}
	void* result = mmap(addr, length, prot, flags, fd, offset);
	// MAP_GROWSDOWN is not supported on WSL1. See https://github.com/microsoft/WSL/issues/8095.
	if ((result == (void*)MAP_FAILED) && (flags & MAP_GROWSDOWN) && (errno == EOPNOTSUPP)) {
		result = mmap(addr, length, prot, (flags & ~MAP_GROWSDOWN), fd, offset);
	}
	if (fixed_noreplace_hack) {
		if (result != addr && result != (void*)MAP_FAILED) {
			errno = ESRCH;
			munmap(addr, length);
			return MAP_FAILED;
		}
	}
	return result;
}
