#include <dlfcn.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef void (*fail_loud_fn)(void);

static int check_fail_loud(void *handle, const char *sym, const char *expected_msg)
{
	fail_loud_fn fn = (fail_loud_fn)dlsym(handle, sym);
	if (!fn) {
		fprintf(stderr, "FAIL: missing symbol %s\n", sym);
		return 1;
	}

	int fds[2];
	if (pipe(fds) != 0) {
		perror("pipe");
		return 1;
	}

	fflush(stdout);
	fflush(stderr);
	pid_t child = fork();
	if (child < 0) {
		perror("fork");
		close(fds[0]);
		close(fds[1]);
		return 1;
	}
	if (child == 0) {
		if (fds[0] != STDERR_FILENO)
			close(fds[0]);
		if (dup2(fds[1], STDERR_FILENO) < 0)
			_exit(126);
		if (fds[1] != STDERR_FILENO)
			close(fds[1]);
		fn();
		_exit(0);
	}

	close(fds[1]);
	char buf[4096];
	char discard[256];
	size_t used = 0;
	for (;;) {
		ssize_t n;
		if (used < sizeof(buf) - 1)
			n = read(fds[0], buf + used, sizeof(buf) - 1 - used);
		else
			n = read(fds[0], discard, sizeof(discard));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (n == 0)
			break;
		if (used < sizeof(buf) - 1)
			used += (size_t)n;
	}
	buf[used] = '\0';
	close(fds[0]);

	int status = 0;
	while (waitpid(child, &status, 0) < 0) {
		if (errno != EINTR) {
			perror("waitpid");
			return 1;
		}
	}

	if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
		fprintf(stderr, "FAIL: %s did not SIGABRT (status=%d)\n", sym, status);
		return 1;
	}
	if (strstr(buf, expected_msg) == NULL) {
		fprintf(stderr, "FAIL: %s stderr missing '%s' (got '%s')\n", sym, expected_msg, buf);
		return 1;
	}
	return 0;
}

int main(void)
{
	const char *path = "/System/Library/Frameworks/AudioToolbox.framework/Versions/A/AudioToolbox";
	void *h = dlopen(path, RTLD_NOW | RTLD_FIRST);
	if (!h) {
		fprintf(stderr, "FAIL: dlopen %s: %s\n", path, dlerror());
		return 1;
	}

	int failures = 0;
	const char *fns[] = {
		"CACentralStateDumpUnregisterSubsystem",
		"ExtendedAudioBufferList_Create",
		"ExtendedAudioBufferList_Destroy",
		"ExtendedAudioBufferList_Prepare",
	};
	for (size_t i = 0; i < sizeof(fns) / sizeof(fns[0]); i++) {
		char expected[160];
		snprintf(expected, sizeof(expected), "AudioToolbox: %s is not implemented", fns[i]);
		failures += check_fail_loud(h, fns[i], expected);
	}

	if (failures != 0)
		return 1;
	printf("PASS: audiotoolbox_private_fail_loud\n");
	return 0;
}
