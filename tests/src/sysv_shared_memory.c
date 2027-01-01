// Copyright (C) 2026 Lubos Dolezel
//
// System V shared memory: shmget(2), shmat(2), shmdt(2), shmctl(2). A segment is seen by a child
// process, its status is reported, and the documented errors come back.
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

static void check(int ok, const char *what)
{
	if (!ok) {
		failures++;
		printf("FAIL %s (errno %d)\n", what, errno);
	}
}

int main(void)
{
	key_t key = 0x44530000 | (getpid() & 0xffff);
	struct shmid_ds ds;
	int status;

	int id = shmget(key, 8192, IPC_CREAT | IPC_EXCL | 0600);
	if (id < 0) {
		printf("FAIL shmget (errno %d)\nFAILED\n", errno);
		return 1;
	}
	check(shmget(key, 8192, 0) == id, "the key finds the segment");
	// IPC_NOWAIT has no meaning for shmget and must not change what is found
	check(shmget(key, 8192, IPC_NOWAIT) == id, "IPC_NOWAIT is ignored");
	errno = 0;
	check(shmget(key, 8192, IPC_CREAT | IPC_EXCL | 0600) == -1 && errno == EEXIST, "EEXIST");
	errno = 0;
	check(shmget(key + 1, 8192, 0) == -1 && errno == ENOENT, "ENOENT");

	char *p = shmat(id, NULL, 0);
	check(p != (void *) -1, "shmat");
	if (p == (void *) -1)
		goto remove;
	check(p[0] == 0 && p[8191] == 0, "a new segment is zero filled");
	strcpy(p, "parent");

	pid_t child = fork();
	if (child == 0) {
		char *q = shmat(id, NULL, 0);
		if (q == (void *) -1 || strcmp(q, "parent") != 0)
			_exit(1);
		strcpy(q, "child");
		_exit(shmdt(q) != 0);
	}
	check(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0, "the child");
	check(strcmp(p, "child") == 0, "the parent sees what the child wrote");

	memset(&ds, 0xaa, sizeof(ds));
	check(shmctl(id, IPC_STAT, &ds) == 0, "IPC_STAT");
	check(ds.shm_segsz == 8192, "shm_segsz");
	check(ds.shm_nattch == 1, "shm_nattch");
	check(ds.shm_cpid == getpid(), "shm_cpid");
	check(ds.shm_lpid == child, "shm_lpid");
	check((ds.shm_perm.mode & 0777) == 0600, "mode");
	check(ds.shm_perm.uid == geteuid() && ds.shm_perm.cuid == geteuid(), "uid");
	check(ds.shm_atime != 0 && ds.shm_dtime != 0 && ds.shm_ctime != 0, "times");

	ds.shm_perm.mode = 0640;
	check(shmctl(id, IPC_SET, &ds) == 0, "IPC_SET");
	memset(&ds, 0, sizeof(ds));
	check(shmctl(id, IPC_STAT, &ds) == 0 && (ds.shm_perm.mode & 0777) == 0640, "IPC_SET changed the mode");
	errno = 0;
	check(shmctl(id, IPC_STAT, (struct shmid_ds *) 16) == -1 && errno == EFAULT, "EFAULT");

	char *r = shmat(id, NULL, SHM_RDONLY);
	check(r != (void *) -1 && r != p && strcmp(r, "child") == 0, "a second, read-only attach");
	if (r != (void *) -1)
		check(shmdt(r) == 0, "shmdt of the second attach");
	check(shmdt(p) == 0, "shmdt");
	errno = 0;
	check(shmdt(p) == -1 && errno == EINVAL, "shmdt twice is EINVAL");

remove:
	check(shmctl(id, IPC_RMID, NULL) == 0, "IPC_RMID");
	errno = 0;
	check(shmat(id, NULL, 0) == (void *) -1 && errno == EINVAL, "shmat of a removed segment is EINVAL");

	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
