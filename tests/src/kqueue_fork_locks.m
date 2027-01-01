// fork() and posix_spawn() while other threads are inside kevent. The fork takes the locks of the allocator and the
// C library and holds every kqueue still; a thread inside kevent allocates (a new knote), so the kqueues have to be
// held first. In the other order the two wait for each other and the process hangs.
#include <pthread.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/event.h>
#include <sys/wait.h>
#include <unistd.h>

enum { kSpawns = 300, kStuckSeconds = 30 };

static volatile long done;
static volatile int stop_threads;
extern char** environ;

static void* kqueue_user(void* arg)
{
	int kq = kqueue(), p[2];
	struct kevent64_s change, event;
	const struct timespec timeout = {0, 1000000};
	if (kq < 0 || pipe(p))
		exit(2);
	while (!stop_threads) {
		// Each add allocates a knote and each delete frees it, under the kqueue's lock.
		for (int i = 0; i < 2; i++) {
			EV_SET64(&change, p[i], i ? EVFILT_WRITE : EVFILT_READ, EV_ADD, 0, 0, 0, 0, 0);
			kevent64(kq, &change, 1, NULL, 0, 0, NULL);
		}
		for (int i = 0; i < 4; i++)
			kevent64(kq, NULL, 0, &event, 1, 0, &timeout);
		for (int i = 0; i < 2; i++) {
			EV_SET64(&change, p[i], i ? EVFILT_WRITE : EVFILT_READ, EV_DELETE, 0, 0, 0, 0, 0);
			kevent64(kq, &change, 1, NULL, 0, 0, NULL);
		}
	}
	return NULL;
}

static void* allocator_user(void* arg)
{
	char text[64];
	while (!stop_threads) {
		void* block = malloc(64 + (done & 255));
		snprintf(text, sizeof(text), "%p %ld", block, done);
		free(block);
	}
	return NULL;
}

// The hang is between threads that hold the locks of stdio and the allocator, with signals blocked: the watchdog uses
// only write() and _exit().
static void* watchdog(void* arg)
{
	long last = -1;
	for (;;) {
		sleep(kStuckSeconds);
		if (done == last) {
			static const char message[] = "FAIL: no fork or spawn finished: deadlock\n";
			write(1, message, sizeof(message) - 1);
			_exit(1);
		}
		last = done;
	}
	return NULL;
}

int main(int argc, char** argv)
{
	if (argc > 1) // the spawned process
		return 0;
	setvbuf(stdout, NULL, _IOLBF, 0);
	pthread_t threads[6], watch;
	pthread_create(&watch, NULL, watchdog, NULL);
	for (int i = 0; i < 6; i++)
		pthread_create(&threads[i], NULL, i < 4 ? kqueue_user : allocator_user, NULL);
	for (int i = 0; i < 2 * kSpawns; i++) {
		pid_t child;
		int status;
		if (i & 1) {
			child = fork();
			if (child == 0)
				_exit(0);
			if (child < 0) {
				perror("fork");
				return 1;
			}
		} else {
			char* args[] = {argv[0], (char*)"child", NULL};
			if (posix_spawn(&child, argv[0], NULL, NULL, args, environ)) {
				printf("FAIL: posix_spawn\n");
				return 1;
			}
		}
		if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status)) {
			printf("FAIL: child %d, status %x\n", child, status);
			return 1;
		}
		done++;
	}
	stop_threads = 1;
	for (int i = 0; i < 6; i++)
		pthread_join(threads[i], NULL);
	printf("PASS: kqueue_fork_locks\n");
	return 0;
}
