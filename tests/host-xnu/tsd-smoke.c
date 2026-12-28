/* SPDX-License-Identifier: GPL-3.0-only */

/* Runs syscall stubs and errno of the host build with the guest TSD base in a host pthread key slot.
 * usage: tsd-smoke FIRSTPASS_DYLIB run|wrong-slot|unset-offset|empty-slot
 * The library is linked with a flat namespace: its calls of its own functions bind to the host's functions of the same
 * names unless it is inserted (DYLD_INSERT_LIBRARIES=FIRSTPASS_DYLIB), which puts it first. This program only reaches
 * it through dlsym(), so that the rest of it stays on the host's libSystem.
 *
 * Each stub of the run is named before its first call, unbuffered: after a kill the last name is the culprit's.
 *
 * Built with -DOWN_OFFSET, the program defines __darling_tsd_slot_offset too, and the library (not inserted then) uses
 * this definition: run only checks that the setter, in assembly, and the readers, in C, agree on it. */

#include <dlfcn.h>
#include <limits.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define UNSET (1UL << 55)

/* what the library has no definition of yet: the program that loads the firstpass library supplies it */
int mach_msg_overwrite_aux_trap_impl(void) { abort(); }

static void not_canceled(int error) { (void)error; }

#ifdef OWN_OFFSET
unsigned long __darling_tsd_slot_offset = UNSET;
#endif

static unsigned long* g_offset;
static int (*g_settsd)(void*);
static int (*g_getpid)(void);
static long (*g_write)(int, const void*, unsigned long);
static int (*g_close)(int);
static int (*g_pipe)(int*);
static long long (*g_lseek)(int, long long, int);
static int (*g_fork)(void);
static int (*g_vfork)(void);
static uint64_t (*g_mach_absolute_time)(void);
static int* (*g_error)(void);

static pthread_key_t key;
static int failures;

static void calling(const char* name) { printf("calling %s\n", name); }

#define CHECK(c) do { if (!(c)) { printf("check failed at line %d: %s\n", __LINE__, #c); failures++; } } while (0)

/* dlsym() also finds what the host's libraries export: take only what the guest image defines */
static void* load(void* guest, const char* path, const char* name)
{
	void* found = dlsym(guest, name);
	Dl_info info;
	char image[PATH_MAX], wanted[PATH_MAX];
	if (!found || !dladdr(found, &info) || !realpath(info.dli_fname, image) || !realpath(path, wanted)
			|| strcmp(image, wanted) != 0) {
		printf("%s is not the guest library's\n", name);
		exit(2);
	}
	return found;
}

/* The library starts from what libSystem hands it */
static void initialize(void* guest, const char* path)
{
	/* the version 1 members of _libkernel_functions */
	static struct {
		unsigned long version;
		void* (*dlsym)(void*, const char*);
		void* (*malloc)(size_t);
		void (*free)(void*);
		void* (*realloc)(void*, size_t);
		void (*pthread_exit_if_canceled)(int);
	} functions = { 1, dlsym, malloc, free, realloc, not_canceled };
	static const char* none[] = { NULL };

	void (*init)(const void*, const char**, const char**, const void*);
	*(void**)&init = load(guest, path, "__libkernel_init");
	init(&functions, none, none, NULL);
}

/* The unset offset used to be ~0UL, which read the eight bytes below the thread pointer as the TSD base: put zeroed
 * memory there, so that such a read goes through unnoticed instead of crashing by luck. */
static void map_below_thread_pointer(void)
{
	uintptr_t address;
#if defined(__arm64__)
	uintptr_t host;
	__asm__("mrs %0, TPIDRRO_EL0" : "=r" (host));
	address = *(uintptr_t*)((host & ~(uintptr_t)7) - 1);
#else
	__asm__("movq %%gs:(%1), %0" : "=r" (address) : "r" (-1UL));
#endif
	/* Intel has no user address there, so the read would fault by itself and nothing can or need be mapped */
	if (address >= (uintptr_t)1 << 47) {
		printf("the thread pointer's address %#lx is not a user address: nothing to map\n", (unsigned long)address);
		return;
	}
	uintptr_t page = address & ~(uintptr_t)(getpagesize() - 1);
	void* mapped = mmap((void*)page, 2 * getpagesize(), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	printf("memory below the thread pointer's address %#lx: %s\n", (unsigned long)address,
			mapped == (void*)page ? "mapped" : "not mappable");
	if (mapped != (void*)page) {
		fflush(stdout);
		_exit(2); /* the crash that is expected next would prove nothing */
	}
}

static void* run(void* arg)
{
	static __thread void* tsd[256];
	int guest_errno = 0;
	tsd[1] = &guest_errno; /* __TSD_ERRNO */

	pthread_t self = pthread_self();
	calling("_thread_set_tsd_base");
	CHECK(g_settsd(tsd) == 0);
	/* stored in the slot, and the thread register is still the host's */
	CHECK(pthread_self() == self && pthread_getspecific(key) == tsd);
	calling("__error");
	CHECK(g_error() == &guest_errno);
	calling("__getpid");
	CHECK(g_getpid() == getpid());
	calling("__write_nocancel");
	CHECK(g_write(-1, "x", 1) == -1 && guest_errno == 9);
	guest_errno = 0;
	calling("__close_nocancel");
	CHECK(g_close(-1) == -1 && guest_errno == 9);
	guest_errno = 0;
	calling("__lseek");
	CHECK(g_lseek(-1, 0, 0) == -1 && guest_errno == 9);
	/* an offset that does not fit in 32 bits */
	FILE* stream = tmpfile();
	int file = stream ? fileno(stream) : -1;
	long long far = (1LL << 32) + 5;
	CHECK(g_lseek(file, far, SEEK_SET) == far && lseek(file, 0, SEEK_CUR) == far);
	fclose(stream);

	int fd[2] = { -1, -1 };
	char c = 0;
	calling("__pipe");
	CHECK(g_pipe(fd) == 0 && fd[0] > 2 && fd[1] > 2 && fd[0] != fd[1]
			&& g_write(fd[1], "z", 1) == 1 && read(fd[0], &c, 1) == 1 && c == 'z');
	close(fd[0]);
	close(fd[1]);

	/* this program's own calls go to the host's libSystem */
	for (int i = 0; i < 2; i++) {
		if (i == 0)
			calling("mach_absolute_time");
		uint64_t before = mach_absolute_time();
		uint64_t guest = g_mach_absolute_time();
		uint64_t after = mach_absolute_time();
		CHECK(before <= guest && guest <= after);
		usleep(1000);
	}
	return arg;
}

int main(int argc, char** argv)
{
	if (argc != 3)
		return 2;
	alarm(120); /* a defect must not hang the test */
	setvbuf(stdout, NULL, _IONBF, 0);
	void* guest = dlopen(argv[1], RTLD_LAZY | RTLD_LOCAL);
	if (!guest) {
		printf("%s\n", dlerror());
		return 2;
	}
	calling("__libkernel_init");
	initialize(guest, argv[1]);
#define LOAD(var, name) *(void**)&var = load(guest, argv[1], name)
#ifdef OWN_OFFSET
	g_offset = &__darling_tsd_slot_offset;
#else
	LOAD(g_offset, "__darling_tsd_slot_offset");
#endif
	LOAD(g_settsd, "_thread_set_tsd_base");
	LOAD(g_getpid, "__getpid");
	LOAD(g_write, "__write_nocancel");
	LOAD(g_close, "__close_nocancel");
	LOAD(g_pipe, "__pipe");
	LOAD(g_lseek, "__lseek");
	LOAD(g_fork, "__fork");
	LOAD(g_vfork, "__vfork");
	LOAD(g_mach_absolute_time, "mach_absolute_time");
	LOAD(g_error, "__error");

	pthread_key_create(&key, NULL);
	const char* mode = argv[2];

	if (strcmp(mode, "run") != 0) {
		/* each of these has to crash in the guest's failing write() */
		static void* tsd[256];
		if (!strcmp(mode, "wrong-slot")) {
			pthread_key_t other;
			pthread_key_create(&other, NULL);
			pthread_setspecific(other, (void*)1);
			*g_offset = key * sizeof(void*);
			g_settsd(tsd);
			*g_offset = other * sizeof(void*);
		} else if (!strcmp(mode, "empty-slot")) {
			*g_offset = key * sizeof(void*);
		} else if (!strcmp(mode, "unset-offset")) {
			map_below_thread_pointer();
		} else {
			return 2;
		}
		printf("armed\n");
		fflush(stdout);
		g_write(-1, "x", 1);
		printf("survived\n");
		return 1;
	}

	CHECK(*g_offset == UNSET);
	calling("_thread_set_tsd_base");
	CHECK(g_settsd(NULL) == -1);
	*g_offset = key * sizeof(void*);

#ifdef OWN_OFFSET
	/* not inserted, so failing calls would report to the host's errno: only the slot and its readers are checked */
	static void* own[256];
	int own_errno = 0;
	own[1] = &own_errno;
	CHECK(g_settsd(own) == 0);
	CHECK(pthread_getspecific(key) == own);
	CHECK(g_error() == &own_errno);
	return failures != 0;
#endif

	run(NULL);
	pthread_t thread;
	CHECK(pthread_create(&thread, NULL, run, NULL) == 0);
	pthread_join(thread, NULL);

	/* what a child's getpid() answers, which the library caches */
	int* seen = mmap(NULL, sizeof(int), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
	CHECK(seen != MAP_FAILED);
	CHECK(g_getpid() == getpid());

	for (int i = 0; i < 200; i++) {
		int status = 0;
		if (i < 2)
			calling((i & 1) ? "__vfork" : "__fork");
		/* built with -O0: nothing of this frame is kept in registers across vfork() */
		int pid = (i & 1) ? g_vfork() : g_fork();
		if (pid == 0) {
			*seen = g_getpid();
			_exit(7);
		}
		CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 7);
		CHECK(*seen == pid);
		if (failures)
			break;
	}
	return failures != 0;
}
