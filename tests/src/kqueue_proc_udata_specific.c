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

/*
 * <sys/event.h> documents EV_UDATA_SPECIFIC as "unique kevent per udata
 * value": a registration made with that flag is identified by the ident,
 * the filter and the udata together, so a second EV_ADD for the same ident
 * with a different udata is a second registration, not a change of the
 * first one, and each one is deleted on its own.
 *
 * The contract checked here on EVFILT_PROC (a process watcher must be able
 * to hold several registrations for one pid, each with its own context):
 *
 * - two registrations for the same pid with different udata both report
 *   the exit of the process, each with its own udata;
 * - deleting one of them leaves the other one in place;
 * - deleting a registration with an udata that was never registered fails
 *   with ENOENT.
 *
 * Prints PASS and exits 0.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/event.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		failures++; \
		printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
	} \
} while (0)

static const unsigned reg_flags = EV_ADD | EV_ENABLE | EV_CLEAR | EV_UDATA_SPECIFIC;

static int change(int kq, pid_t pid, unsigned flags, unsigned fflags, void *udata)
{
	struct kevent ch;
	EV_SET(&ch, pid, EVFILT_PROC, flags, fflags, 0, udata);
	if (kevent(kq, &ch, 1, NULL, 0, NULL) < 0)
		return errno;
	return 0;
}

/* A child that stays alive until the returned pipe end is written to. */
static pid_t spawn_child(int *release)
{
	int fds[2];
	pid_t pid;

	if (pipe(fds) < 0)
		return -1;
	pid = fork();
	if (pid == 0) {
		char b;
		close(fds[1]);
		(void)read(fds[0], &b, 1);
		_exit(0);
	}
	close(fds[0]);
	*release = fds[1];
	return pid;
}

/* Collects the exit events of pid until none arrives for a second. */
static int collect_exits(int kq, pid_t pid, void **seen, int max)
{
	int n = 0;
	for (;;) {
		struct kevent out;
		struct timespec ts = {1, 0};
		int r = kevent(kq, NULL, 0, &out, 1, &ts);
		if (r <= 0)
			break;
		if (out.filter == EVFILT_PROC && (pid_t)out.ident == pid &&
		    (out.fflags & NOTE_EXIT) && n < max)
			seen[n++] = out.udata;
	}
	return n;
}

static void test_both_report_exit(int kq)
{
	int a = 1, b = 2, release, st;
	void *seen[4];
	pid_t pid = spawn_child(&release);
	int r;

	CHECK(pid > 0, "fork: %s", strerror(errno));
	if (pid <= 0)
		return;
	r = change(kq, pid, reg_flags, NOTE_EXIT, &a);
	CHECK(r == 0, "first registration: %s", strerror(r));
	r = change(kq, pid, reg_flags, NOTE_EXIT, &b);
	CHECK(r == 0, "second registration with another udata: %s", strerror(r));
	(void)write(release, "x", 1);
	close(release);
	r = collect_exits(kq, pid, seen, 4);
	CHECK(r == 2, "%d exit event(s), expected one per registration", r);
	if (r == 2)
		CHECK((seen[0] == &a && seen[1] == &b) || (seen[0] == &b && seen[1] == &a),
			"the events did not carry the udata of both registrations");
	waitpid(pid, &st, 0);
}

static void test_delete_one(int kq)
{
	int a = 1, b = 2, c = 3, release, st;
	void *seen[4];
	pid_t pid = spawn_child(&release);
	int r;

	CHECK(pid > 0, "fork: %s", strerror(errno));
	if (pid <= 0)
		return;
	r = change(kq, pid, reg_flags, NOTE_EXIT, &a);
	CHECK(r == 0, "first registration: %s", strerror(r));
	r = change(kq, pid, reg_flags, NOTE_EXIT, &b);
	CHECK(r == 0, "second registration: %s", strerror(r));
	r = change(kq, pid, EV_DELETE | EV_UDATA_SPECIFIC, 0, &a);
	CHECK(r == 0, "delete of the first registration: %s", strerror(r));
	r = change(kq, pid, EV_DELETE | EV_UDATA_SPECIFIC, 0, &c);
	CHECK(r == ENOENT, "delete with an unknown udata: error %d (%s), expected ENOENT",
		r, strerror(r));
	(void)write(release, "x", 1);
	close(release);
	r = collect_exits(kq, pid, seen, 4);
	CHECK(r == 1, "%d exit event(s), expected one from the remaining registration", r);
	if (r == 1)
		CHECK(seen[0] == &b, "the event carried the udata of the deleted registration");
	waitpid(pid, &st, 0);
}

int main(void)
{
	int kq = kqueue();

	if (kq < 0) {
		printf("FAIL kqueue: %s\n", strerror(errno));
		return 1;
	}
	test_both_report_exit(kq);
	test_delete_one(kq);
	close(kq);
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
