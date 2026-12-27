// Copyright (C) 2026 Lubos Dolezel
//
// The guest side of tests/mldr-server-death-host.sh, which kills the darlingserver of a private prefix: every process
// of that prefix has to end, also one whose new thread is waiting for the server's answer to its check-in.
//
//   mldr_server_death checkin <file>   wait for <file> to appear, then create one thread
//   mldr_server_death loop             create and join threads until killed; so does a forked child that first
//                                      closes every descriptor it can, as daemons do
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void* thread(void* arg) {
	return arg;
}

int main(int argc, char** argv) {
	alarm(120);
	const int loop = argc > 1 && strcmp(argv[1], "loop") == 0;
	if (loop) {
		// the parent reports itself only when the child is done closing
		int closed[2];
		if (pipe(closed) != 0)
			return 1;
		if (fork() == 0) {
			alarm(120);
			// all of them: a process's own descriptors need not be below its current limit
			for (int fd = 3; fd < (1 << 20); fd++) {
				if (fd != closed[1])
					close(fd);
			}
			close(closed[1]);
		} else {
			char none;
			close(closed[1]);
			read(closed[0], &none, 1);
			printf("pid %d\n", getpid());
			fflush(stdout);
		}
	} else {
		printf("pid %d\n", getpid());
		fflush(stdout);
		while (argc < 3 || access(argv[2], F_OK) != 0)
			usleep(10000);
	}
	do {
		pthread_t threads[4];
		int created = 0;
		while (created < (loop ? 4 : 1) && pthread_create(&threads[created], NULL, thread, NULL) == 0)
			created++;
		for (int i = 0; i < created; i++)
			pthread_join(threads[i], NULL);
	} while (loop);
	// reached only if the thread got its answer
	printf("FAIL: the thread ran\n");
	return 1;
}
