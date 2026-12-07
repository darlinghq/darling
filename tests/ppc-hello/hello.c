// Copyright (C) 2026 Lubos Dolezel
// A C program for 32-bit PowerPC, built for Mac OS X 10.5, that runs through the ppc dyld and libSystem: it prints with
// printf and checks a few things of the C library along the way. `thread` checks threads instead, `process` processes.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <sys/time.h>
#include <pthread.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <spawn.h>
#include <sys/wait.h>

static int fails;

static void check(int ok, const char* what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		fails++;
	}
}

static int compare_ints(const void* a, const void* b)
{
	return *(const int*)a - *(const int*)b;
}

// `thread`: threads of libpthread, each with its own TSD (SPR 259): its own pthread_self, Mach thread port, errno and
// thread-specific values; a mutex and a condition variable between them; and join with the start routine's result.
#define WORKERS 4
#define ROUNDS 1000

static pthread_key_t g_key;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;
static int g_turn;
static int g_counter;

struct worker {
	int index;
	pthread_t self;
	mach_port_t port;
	int initial_specific_null;
	int own_specific;
	int own_errno;
};

static void* worker_main(void* arg)
{
	struct worker* w = arg;
	w->self = pthread_self();
	w->port = pthread_mach_thread_np(pthread_self());
	w->initial_specific_null = pthread_getspecific(g_key) == NULL;
	pthread_setspecific(g_key, w);

	// errno is the thread's own
	errno = 0;
	int fd = open("/nonexistent/ppc-hello-thread", O_RDONLY);
	w->own_errno = fd == -1 && errno == ENOENT;

	for (int i = 0; i < ROUNDS; i++) {
		pthread_mutex_lock(&g_lock);
		g_counter++;
		pthread_mutex_unlock(&g_lock);
	}

	// the handoff: worker 0 waits for turn 1 from the main thread, and answers with turn 2
	if (w->index == 0) {
		pthread_mutex_lock(&g_lock);
		while (g_turn != 1)
			pthread_cond_wait(&g_cond, &g_lock);
		g_turn = 2;
		pthread_cond_broadcast(&g_cond);
		pthread_mutex_unlock(&g_lock);
	}

	w->own_specific = pthread_getspecific(g_key) == w;
	return (void*)(long)(w->index * 10 + 7);
}

static int thread_test(void)
{
	printf("threads from ppc\n");
	check(pthread_key_create(&g_key, NULL) == 0, "pthread_key_create");
	int main_value;
	pthread_setspecific(g_key, &main_value);
	const mach_port_t main_port = pthread_mach_thread_np(pthread_self());

	struct worker workers[WORKERS];
	pthread_t threads[WORKERS];
	memset(workers, 0, sizeof(workers));
	for (int i = 0; i < WORKERS; i++) {
		workers[i].index = i;
		check(pthread_create(&threads[i], NULL, worker_main, &workers[i]) == 0, "pthread_create");
	}

	pthread_mutex_lock(&g_lock);
	g_turn = 1;
	pthread_cond_broadcast(&g_cond);
	while (g_turn != 2)
		pthread_cond_wait(&g_cond, &g_lock);
	pthread_mutex_unlock(&g_lock);

	errno = EINTR;
	for (int i = 0; i < WORKERS; i++) {
		void* result = NULL;
		check(pthread_join(threads[i], &result) == 0, "pthread_join");
		check(result == (void*)(long)(i * 10 + 7), "the start routine's result");
		check(pthread_equal(workers[i].self, threads[i]), "pthread_self of the thread");
		check(!pthread_equal(workers[i].self, pthread_self()), "a pthread_self of its own");
		check(workers[i].port != MACH_PORT_NULL && workers[i].port != main_port, "a Mach thread port of its own");
		check(workers[i].initial_specific_null, "thread-specific values start empty");
		check(workers[i].own_specific, "a thread-specific value of its own");
		check(workers[i].own_errno, "errno in the thread");
	}
	check(errno == EINTR, "the main thread's errno, untouched by the threads");
	check(pthread_getspecific(g_key) == &main_value, "the main thread's thread-specific value");
	check(g_counter == WORKERS * ROUNDS, "the mutex");
	check(pthread_mach_thread_np(pthread_self()) == main_port, "the main thread's port");

	printf("%s, %d failures\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}

// `process`: fork and wait, posix_spawn and execve (with their argument and environment vectors), the exit status
// that wait reports, and the bootstrap port. `exit <n>` is the program that is started: it exits with n when its
// environment has PPC_HELLO_CHILD=yes.
static int exit_status(pid_t pid)
{
	int status = 0;
	if (waitpid(pid, &status, 0) != pid)
		return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -2;
}

static int process_test(const char* self)
{
	printf("processes from ppc\n");
	char* child_env[] = { "PPC_HELLO_CHILD=yes", NULL };

	pid_t pid = fork();
	if (pid == 0)
		_exit(3);
	check(pid > 0 && exit_status(pid) == 3, "fork, then waitpid's exit status");

	char* spawn_args[] = { (char*) self, "exit", "7", NULL };
	pid = 0;
	check(posix_spawn(&pid, self, NULL, NULL, spawn_args, child_env) == 0 && pid > 0, "posix_spawn");
	check(exit_status(pid) == 7, "the arguments and environment of posix_spawn");

	pid = fork();
	if (pid == 0) {
		char* exec_args[] = { (char*) self, "exit", "5", NULL };
		execve(self, exec_args, child_env);
		_exit(100 + errno);
	}
	check(pid > 0 && exit_status(pid) == 5, "the arguments and environment of execve");

	mach_port_t port = MACH_PORT_NULL;
	name_t service = "com.apple.system.notification_center";
	check(bootstrap_port != MACH_PORT_NULL, "bootstrap_port");
	check(bootstrap_look_up(bootstrap_port, service, &port) == KERN_SUCCESS &&
		port != MACH_PORT_NULL, "bootstrap_look_up");

	printf("%s, %d failures\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}

int main(int argc, char** argv, char** envp)
{
	if (argc > 2 && strcmp(argv[1], "exit") == 0) {
		const char* child = getenv("PPC_HELLO_CHILD");
		return child != NULL && strcmp(child, "yes") == 0 ? atoi(argv[2]) : 99;
	}
	if (argc > 1 && strcmp(argv[1], "process") == 0)
		return process_test(argv[0]);

	// `fault`: a load from an address that is not mapped, which ends the program with SIGSEGV
	if (argc > 1 && strcmp(argv[1], "fault") == 0) {
		volatile int* nowhere = (volatile int*)16;
		return *nowhere;
	}
	if (argc > 1 && strcmp(argv[1], "thread") == 0)
		return thread_test();

	printf("hello from ppc, through dyld and libSystem\n");

	check(argc >= 1 && argv[0] != NULL && argv[argc] == NULL, "argv");
	check(envp != NULL, "envp");

	// the heap
	char* p = malloc(64);
	check(p != NULL, "malloc");
	strcpy(p, "big-endian");
	check(strlen(p) == 10 && strcmp(p, "big-endian") == 0, "string functions");
	p = realloc(p, 4096);
	check(p != NULL && strcmp(p, "big-endian") == 0, "realloc");
	free(p);

	// formatting, including a 64-bit integer and a double
	char buf[128];
	snprintf(buf, sizeof(buf), "%d %lld %.3f %s", -42, 1234567890123LL, 3.25, "x");
	check(strcmp(buf, "-42 1234567890123 3.250 x") == 0, "snprintf");
	check(strtol("-0x7f", NULL, 16) == -127, "strtol");
	check(atof("2.5") == 2.5, "atof");

	int v[] = { 5, 3, 9, 1 };
	qsort(v, 4, sizeof(int), compare_ints);
	check(v[0] == 1 && v[3] == 9, "qsort");

	// system calls through libsystem_kernel
	check(getpid() > 0, "getpid");
	struct timeval tv;
	check(gettimeofday(&tv, NULL) == 0 && tv.tv_sec > 1000000000, "gettimeofday");
	check(time(NULL) > 1000000000, "time");
	int fd = open("/nonexistent/ppc-hello", O_RDONLY);
	check(fd == -1 && errno == ENOENT, "errno of open");

	// the environment
	check(setenv("PPC_HELLO", "1", 1) == 0 && getenv("PPC_HELLO") != NULL && strcmp(getenv("PPC_HELLO"), "1") == 0,
		"setenv and getenv");

	printf("%s, %d failures\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}
