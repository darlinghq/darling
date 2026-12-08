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

// A PowerPC program that sets and reads back the disposition of every signal of Mac OS X, with signal() and sigaction(),
// as programs do when they install a handler for each signal in turn. The job control signals (SIGCHLD, SIGTTIN, SIGTTOU)
// are included: setting them must succeed like the others, and the handler set must be the one reported afterwards.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void handler(int sig) { (void) sig; }
static void other_handler(int sig) { (void) sig; }

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	for (int sig = 1; sig < NSIG; sig++) {
		if (sig == SIGKILL || sig == SIGSTOP || sig == SIGEMT) // SIGEMT does not exist on the host and is only accepted
			continue;
		void (*old)(int) = signal(sig, handler);
		CHECK(old != SIG_ERR, "signal(%d) failed: errno %d", sig, errno);
		if (old == SIG_ERR)
			continue;
		struct sigaction current;
		memset(&current, 0, sizeof(current));
		CHECK(sigaction(sig, NULL, &current) == 0, "sigaction(%d, query) failed: errno %d", sig, errno);
		CHECK(current.sa_handler == handler, "signal %d: handler reads back as %p", sig, (void*) current.sa_handler);

		struct sigaction act, previous;
		memset(&act, 0, sizeof(act));
		act.sa_handler = other_handler;
		sigemptyset(&act.sa_mask);
		CHECK(sigaction(sig, &act, &previous) == 0, "sigaction(%d, set) failed: errno %d", sig, errno);
		CHECK(previous.sa_handler == handler, "signal %d: previous handler reads back as %p", sig, (void*) previous.sa_handler);

		CHECK(signal(sig, SIG_IGN) == other_handler, "signal %d: second signal() did not return the handler set", sig);
		CHECK(signal(sig, SIG_DFL) == SIG_IGN, "signal %d: SIG_IGN not reported back", sig);
	}
	CHECK(signal(SIGKILL, handler) == SIG_ERR && errno == EINVAL, "signal(SIGKILL) should fail with EINVAL");
	CHECK(signal(SIGSTOP, handler) == SIG_ERR && errno == EINVAL, "signal(SIGSTOP) should fail with EINVAL");
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
