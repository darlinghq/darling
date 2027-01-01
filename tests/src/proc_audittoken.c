/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// proc_signal_with_audittoken(), proc_terminate_with_audittoken() and
// proc_pidpath_audittoken(): the token names one process by its pid and pid
// version. The return values were observed on macOS 26.7.3 (x86_64).

#include <errno.h>
#include <libproc.h>
#include <mach/mach.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); \
		failures++; \
	} \
} while (0)

static int token_of(pid_t pid, audit_token_t* token)
{
	mach_port_t task;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;

	if (task_name_for_pid(mach_task_self(), pid, &task) != KERN_SUCCESS)
		return -1;
	return task_info(task, TASK_AUDIT_TOKEN, (task_info_t) token, &count) == KERN_SUCCESS ? 0 : -1;
}

// a child that waits for a signal, and its audit token
static pid_t child(audit_token_t* token)
{
	int fds[2];
	char c;

	if (pipe(fds) != 0)
		return -1;
	pid_t pid = fork();
	if (pid == 0) {
		alarm(30);
		write(fds[1], "r", 1);
		for (;;)
			pause();
	}
	read(fds[0], &c, 1);
	close(fds[0]);
	close(fds[1]);
	CHECK(token_of(pid, token) == 0);
	CHECK(token->val[5] == (unsigned int) pid);
	return pid;
}

static int ended_by(pid_t pid)
{
	int status = 0;

	if (waitpid(pid, &status, 0) != pid || !WIFSIGNALED(status))
		return 0;
	return WTERMSIG(status);
}

static void wait_until_exited(pid_t pid)
{
	siginfo_t info;

	CHECK(waitid(P_PID, pid, &info, WEXITED | WNOWAIT) == 0);
}

int main(void)
{
	audit_token_t self, token, stale, none;
	char path[PROC_PIDPATHINFO_MAXSIZE];
	int sig;

	signal(SIGWINCH, SIG_IGN);
	CHECK(token_of(getpid(), &self) == 0);
	CHECK(proc_signal_with_audittoken(&self, SIGWINCH) == 0);

	pid_t pid = child(&token);
	// no signal 0, unlike kill()
	CHECK(proc_signal_with_audittoken(&token, 0) == EINVAL);
	CHECK(errno == EINVAL);
	CHECK(proc_signal_with_audittoken(&token, -1) == EINVAL);
	CHECK(proc_signal_with_audittoken(&token, NSIG) == EINVAL);

	stale = token;
	stale.val[7] += 1000;
	CHECK(proc_signal_with_audittoken(&stale, SIGKILL) == ESRCH);
	CHECK(errno == ESRCH);
	stale.val[7] = 0;
	CHECK(proc_signal_with_audittoken(&stale, SIGKILL) == ESRCH);
	none = token;
	none.val[5] = 99998;
	CHECK(proc_signal_with_audittoken(&none, SIGTERM) == ESRCH);
	none.val[5] = 0;
	CHECK(proc_signal_with_audittoken(&none, SIGWINCH) == ESRCH);

	CHECK(proc_pidpath_audittoken(&token, path, sizeof(path)) > 0);
	stale = token;
	stale.val[7] += 1000;
	CHECK(proc_pidpath_audittoken(&stale, path, sizeof(path)) == 0);
	CHECK(errno == ESRCH);

	// the stale token signalled nothing
	CHECK(kill(pid, 0) == 0);
	CHECK(proc_signal_with_audittoken(&token, SIGUSR1) == 0);
	CHECK(ended_by(pid) == SIGUSR1);
	CHECK(proc_signal_with_audittoken(&token, SIGTERM) == ESRCH);

	pid = child(&token);
	stale = token;
	stale.val[7] += 1000;
	sig = -7;
	CHECK(proc_terminate_with_audittoken(&stale, &sig) == ESRCH);
	CHECK(sig == -7);
	CHECK(proc_terminate_with_audittoken(&token, &sig) == 0);
	CHECK(sig == SIGTERM);
	wait_until_exited(pid);
	// a zombie is no longer there
	CHECK(proc_signal_with_audittoken(&token, SIGWINCH) == ESRCH);
	sig = -7;
	CHECK(proc_terminate_with_audittoken(&token, &sig) == ESRCH);
	CHECK(ended_by(pid) == SIGTERM);

	CHECK(proc_terminate_with_audittoken(&self, &sig) == EPERM);
	CHECK(sig == -7);

	printf(failures ? "FAIL: %d checks\n" : "PASS\n", failures);
	return failures != 0;
}
