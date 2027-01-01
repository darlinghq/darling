// Host-side test of SHELLSPAWN_CLEARENV (darlinghq/darling#1123). shellspawn.c
// is linked in as it is (with its main renamed); spawnShell() gets the
// commands a launcher sends and runs env(1), whose output shows what the
// command inherited. A cleared environment has what the client sends and SHELL,
// which shellspawn sets from the account, as a login does.
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>
#include "shellspawn.h"
#include "shellspawn-shell.h"

void spawnShell(int fd);

// Only called from shellspawn's main, which the test does not run
void waitForSystemConfig(void)
{
}

static void send_command(int sock, int type, const char* value)
{
	struct shellspawn_cmd cmd = { type, value ? strlen(value) + 1 : 0 };

	if (write(sock, &cmd, sizeof(cmd)) != sizeof(cmd) || write(sock, value, cmd.data_length) != cmd.data_length)
		exit(2);
}

static void send_go(int sock, const int fds[3])
{
	struct shellspawn_cmd cmd = { SHELLSPAWN_GO, 0 };
	char control[CMSG_SPACE(sizeof(int) * 3)] = {0};
	struct iovec iov = { &cmd, sizeof(cmd) };
	struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1, .msg_control = control, .msg_controllen = sizeof(control) };
	struct cmsghdr* header = CMSG_FIRSTHDR(&msg);

	header->cmsg_level = SOL_SOCKET;
	header->cmsg_type = SCM_RIGHTS;
	header->cmsg_len = CMSG_LEN(sizeof(int) * 3);
	memcpy(CMSG_DATA(header), fds, sizeof(int) * 3);
	if (sendmsg(sock, &msg, 0) != sizeof(cmd))
		exit(2);
}

// What env(1) prints when spawned with or without the command, into `out`
static void environment_of_command(int clear, char* out, size_t size)
{
	int sock[2], pipefd[2];
	ssize_t got;
	size_t length = 0;

	if (socketpair(AF_UNIX, SOCK_STREAM, 0, sock) != 0 || pipe(pipefd) != 0)
		exit(2);
	if (fork() == 0)
	{
		close(sock[0]);
		close(pipefd[0]);
		close(pipefd[1]);
		spawnShell(sock[1]);
		_exit(0);
	}
	close(sock[1]);

	if (clear)
		send_command(sock[0], SHELLSPAWN_CLEARENV, NULL);
	send_command(sock[0], SHELLSPAWN_SETENV, "SENT=1");
	send_command(sock[0], SHELLSPAWN_SETEXEC, "/usr/bin/env");
	send_command(sock[0], SHELLSPAWN_ADDARG, "env");
	const int fds[3] = { STDIN_FILENO, pipefd[1], STDERR_FILENO };
	send_go(sock[0], fds);
	close(pipefd[1]);

	while (length + 1 < size && (got = read(pipefd[0], out + length, size - 1 - length)) > 0)
		length += got;
	out[length] = '\0';
	close(pipefd[0]);
	close(sock[0]);
}

int main(void)
{
	static char out[65536];
	int failures = 0;

	alarm(30);
	// The diagnostics print the environment, so the host's stays out of it
	clearenv();
	setenv("INHERITED", "1", 1);

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n%s", __LINE__, #cond, out); failures++; } } while (0)
	environment_of_command(0, out, sizeof(out));
	CHECK(strstr(out, "INHERITED=1\n") != NULL);
	CHECK(strstr(out, "SENT=1\n") != NULL);

	const struct passwd* pw = getpwuid(getuid());
	static char expected[4096];
	snprintf(expected, sizeof(expected), "SENT=1\nSHELL=%s\n", shellspawn_choose_shell(pw != NULL ? pw->pw_shell : NULL));
	environment_of_command(1, out, sizeof(out));
	CHECK(strcmp(out, expected) == 0);

	if (failures)
		return 1;
	printf("shellspawn clear environment: all checks passed\n");
	return 0;
}
