// Copyright (C) 2026 Lubos Dolezel
//
// Classic ptrace() tracing (PT_ATTACH, PT_TRACE_ME): a signal stops the traced process until PT_CONTINUE, which
// chooses the signal it goes on with. Expectations are what macOS 10.14.4 and 26.7.3 do, except where noted.
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <unistd.h>

struct shared { volatile long beats; volatile int usr1, chld, got, go, ready; };
static struct shared* sh;
static pid_t child;
static volatile int timed_out, tracer_chld;
static int rfd[2];

static void on_alarm(int s) { timed_out = 1; }
static void on_usr1(int s) { sh->usr1++; }
static void on_chld(int s) { tracer_chld++; }

static void set(int sig, void (*fn)(int))
{
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = fn;
	sigaction(sig, &sa, NULL);
}

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define STOPPED(sig) (((sig) << 8) | 0x7f)
#define KILLED(sig) (sig)
#define EXITED(code) ((code) << 8)
#define NOTHING (-1)

// The status waitpid() gives for `who`, or NOTHING, or -errno (-EINTR when nothing came for 3 seconds)
static int wt(pid_t who, int options)
{
	int status = 0;
	alarm(3);
	pid_t r = waitpid(who, &status, options);
	int e = errno;
	alarm(0);
	if (r == who)
		return status;
	return r == 0 ? NOTHING : -e;
}

#define WAIT(who, options, expected) do { int w_ = wt(who, options); if (w_ != (expected)) { \
	printf("FAIL line %d: wait gave 0x%x, expected 0x%x\n", __LINE__, w_, (expected)); g_failures++; } } while (0)

static int pt(int req, pid_t p, int data)
{
	errno = 0;
	return ptrace(req, p, (caddr_t)1, data) ? errno : 0;
}

static int runs(void)
{
	long b = sh->beats;
	for (int i = 0; i < 100; i++) { if (sh->beats > b + 1) return 1; usleep(1000); }
	return 0;
}

static void* beat(void* a)
{
	for (int i = 0; i < 20000; i++) { sh->beats++; usleep(500); }
	_exit(0);
}

// takes the signal of its own each time sh->go moves on, at the same time as the other one
static void* take(void* a)
{
	int sig = (int)(long)a;
	for (int seen = 0;;) {
		__sync_add_and_fetch(&sh->ready, 1);
		while (sh->go == seen) usleep(100);
		seen = sh->go;
		pthread_kill(pthread_self(), sig);
	}
}

/* mode: 0 loops, 1 four threads, 2 blocked in read(), 3 two threads that take signals */
static void body(int mode)
{
	pthread_t t;
	alarm(30);
	signal(SIGALRM, SIG_DFL);
	set(SIGUSR1, on_usr1);
	write(rfd[1], "r", 1);
	if (mode == 2) {
		int p[2]; char c;
		pipe(p);
		if (fork() == 0) { sleep(2); write(p[1], "x", 1); _exit(0); }
		long n = read(p[0], &c, 1);
		sh->got = n == 1 ? 1 : -errno;
		beat(NULL);
	}
	if (mode == 3) {
		pthread_create(&t, NULL, take, (void*)(long)SIGUSR1);
		pthread_create(&t, NULL, take, (void*)(long)SIGUSR2);
	}
	if (mode == 1)
		for (int i = 0; i < 3; i++) pthread_create(&t, NULL, beat, NULL);
	beat(NULL);
}

static void start(int mode)
{
	char c;
	memset(sh, 0, sizeof *sh);
	pipe(rfd);
	child = fork();
	if (child == 0) body(mode);
	read(rfd[0], &c, 1);
	close(rfd[0]); close(rfd[1]);
	usleep(50000);
}

static void end(void)
{
	int s;
	alarm(0);
	kill(child, SIGKILL);
	pt(PT_KILL, child, 0);
	for (int i = 0; i < 100 && waitpid(child, &s, WNOHANG) == 0; i++) usleep(10000);
}

#define attach() do { CHECK(pt(PT_ATTACH, child, 0) == 0); WAIT(child, 0, STOPPED(SIGSTOP)); } while (0)
// attach and let it run again
#define attach_running() do { attach(); CHECK(pt(PT_CONTINUE, child, 0) == 0); usleep(50000); } while (0)

static void from_third(int sig)
{
	pid_t target = child, k = fork();
	if (k == 0) { alarm(10); _exit(kill(target, sig) != 0); }
	int s;
	while (waitpid(k, &s, 0) < 0 && errno == EINTR)
		;
	usleep(100000);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	sh = mmap(NULL, sizeof *sh, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
	set(SIGALRM, on_alarm);

	// attach: the target is held, and only a held one can be continued or detached
	start(0); attach();
	CHECK(!runs());
	WAIT(child, WNOHANG, NOTHING);
	WAIT(child, WUNTRACED | WNOHANG, NOTHING);
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	CHECK(runs());
	CHECK(pt(PT_CONTINUE, child, 0) == EBUSY);
	CHECK(pt(PT_DETACH, child, 0) == EBUSY);
	end();

	// a signal stops the target before its handler; SIGCHLD tells the tracer
	start(0); attach_running();
	set(SIGCHLD, on_chld); tracer_chld = 0;
	kill(child, SIGUSR1);
	usleep(200000);
	CHECK(tracer_chld > 0);
	CHECK(sh->usr1 == 0);
	set(SIGCHLD, SIG_DFL);
	WAIT(child, 0, STOPPED(SIGUSR1));
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	CHECK(runs() && sh->usr1 == 0);
	// delivered by PT_CONTINUE, without another stop
	kill(child, SIGUSR1);
	WAIT(child, WUNTRACED, STOPPED(SIGUSR1));
	CHECK(pt(PT_CONTINUE, child, SIGUSR1) == 0);
	CHECK(runs() && sh->usr1 == 1);
	WAIT(child, WNOHANG, NOTHING);
	// another signal instead
	kill(child, SIGINT);
	WAIT(child, 0, STOPPED(SIGINT));
	CHECK(pt(PT_CONTINUE, child, SIGUSR1) == 0);
	CHECK(runs() && sh->usr1 == 2);
	kill(child, SIGUSR1);
	WAIT(child, 0, STOPPED(SIGUSR1));
	CHECK(pt(PT_CONTINUE, child, 1000) == EINVAL);
	CHECK(!runs());
	CHECK(pt(PT_CONTINUE, child, SIGKILL) == 0);
	WAIT(child, 0, KILLED(SIGKILL));

	// signals that are ignored by default stop it too, and so does SIGSTOP
	start(0); attach_running();
	kill(child, SIGWINCH);
	WAIT(child, 0, STOPPED(SIGWINCH));
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	kill(child, SIGSTOP);
	WAIT(child, 0, STOPPED(SIGSTOP));
	CHECK(!runs());
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	CHECK(runs());
	end();

	// a SIGCONT of another process does not end the stop and is no PT_CONTINUE: it is the next signal
	start(0); attach_running();
	kill(child, SIGUSR1);
	WAIT(child, 0, STOPPED(SIGUSR1));
	from_third(SIGCONT);
	CHECK(!runs() && sh->usr1 == 0);
	WAIT(child, WNOHANG | WUNTRACED, NOTHING);
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	CHECK(!runs());
	WAIT(child, WNOHANG, STOPPED(SIGCONT));
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	CHECK(runs() && sh->usr1 == 0);
	end();

	// killed while held. For SIGKILL macOS is irregular (the wait of a parent stays blocked), so Linux's answer
	start(0); attach();
	CHECK(pt(PT_KILL, child, 0) == 0);
	WAIT(child, 0, KILLED(SIGKILL));
	start(0); attach();
	CHECK(kill(child, SIGKILL) == 0);
	WAIT(child, 0, KILLED(SIGKILL));

	// PT_DETACH goes on as PT_CONTINUE does (macOS 10.14.4; 26.7.3 differs for a signal left pending)
	start(0); attach(); kill(child, SIGUSR1); usleep(100000);
	CHECK(pt(PT_DETACH, child, 0) == 0);
	CHECK(runs() && sh->usr1 == 1);
	end();
	start(0); attach();
	CHECK(pt(PT_DETACH, child, SIGUSR1) == 0);
	CHECK(runs() && sh->usr1 == 1);
	end();
	start(0); attach_running(); kill(child, SIGUSR1);
	WAIT(child, 0, STOPPED(SIGUSR1));
	CHECK(pt(PT_DETACH, child, 0) == 0);
	CHECK(runs() && sh->usr1 == 0);
	kill(child, SIGUSR1); usleep(100000);
	CHECK(sh->usr1 == 1);
	WAIT(child, WNOHANG, NOTHING);
	end();

	// all threads are held
	start(1); attach();
	CHECK(!runs());
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	CHECK(runs());
	usleep(50000);
	kill(child, SIGUSR1);
	WAIT(child, 0, STOPPED(SIGUSR1));
	CHECK(!runs());
	CHECK(pt(PT_CONTINUE, child, SIGUSR1) == 0);
	// another thread beats before the one with the signal has run its handler
	for (int i = 0; i < 100 && sh->usr1 == 0; i++) usleep(10000);
	CHECK(runs() && sh->usr1 == 1);
	end();

	// stopped in a blocking call: it returns (macOS: with EINTR, Linux may restart it)
	start(2); attach_running(); sleep(3);
	CHECK(sh->got == 1 || sh->got == -EINTR);
	end();
	start(2); attach_running(); usleep(100000); kill(child, SIGUSR1);
	WAIT(child, 0, STOPPED(SIGUSR1));
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	sleep(3);
	CHECK((sh->got == 1 || sh->got == -EINTR) && sh->usr1 == 0);
	end();

	// a tracer that does not wait, and continues as soon as it may
	start(0); attach_running();
	for (int i = 0; i < 300; i++) {
		int e;
		kill(child, SIGUSR1);
		for (int n = 0; (e = pt(PT_CONTINUE, child, 0)) == EBUSY && n < 30000; n++) usleep(100);
		if (e != 0 || !runs()) {
			CHECK(!"continue without waiting");
			break;
		}
	}
	end();

	// two threads take a signal at once: each makes its own stop
	start(3); attach_running();
	for (int i = 0; i < 100; i++) {
		while (sh->ready < 2 * (i + 1)) usleep(100);
		sh->go++;
		int a = wt(child, 0), ea = pt(PT_CONTINUE, child, 0);
		int b = wt(child, 0), eb = pt(PT_CONTINUE, child, 0);
		if (ea || eb || !((a == STOPPED(SIGUSR1) && b == STOPPED(SIGUSR2)) || (a == STOPPED(SIGUSR2) && b == STOPPED(SIGUSR1)))) {
			printf("FAIL two threads, round %d: 0x%x %d 0x%x %d\n", i, a, ea, b, eb);
			CHECK(!"two threads");
			break;
		}
	}
	end();

	// repeatedly, and killed as soon as the stop is reported
	start(0); attach_running();
	for (int i = 0; i < 100; i++) {
		kill(child, SIGUSR1);
		if (wt(child, 0) != STOPPED(SIGUSR1) || pt(PT_CONTINUE, child, 0) || !runs()) {
			CHECK(!"stop and continue repeatedly");
			break;
		}
	}
	end();
	for (int i = 0; i < 10; i++) {
		start(0); attach();
		CHECK(pt(PT_KILL, child, 0) == 0);
		WAIT(child, 0, KILLED(SIGKILL));
	}

	// PT_TRACE_ME
	memset(sh, 0, sizeof *sh);
	child = fork();
	if (child == 0) {
		alarm(10);
		set(SIGUSR1, on_usr1);
		ptrace(PT_TRACE_ME, 0, 0, 0);
		raise(SIGUSR1);
		raise(SIGUSR1);
		_exit(sh->usr1 + 10);
	}
	WAIT(child, 0, STOPPED(SIGUSR1));
	WAIT(child, WNOHANG, NOTHING);
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	WAIT(child, 0, STOPPED(SIGUSR1));
	CHECK(pt(PT_CONTINUE, child, SIGUSR1) == 0);
	WAIT(child, 0, EXITED(11));
	// the parent waits already
	child = fork();
	if (child == 0) { alarm(10); sleep(1); ptrace(PT_TRACE_ME, 0, 0, 0); raise(SIGTERM); _exit(3); }
	WAIT(child, 0, STOPPED(SIGTERM));
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	WAIT(child, 0, EXITED(3));
	// and polls
	child = fork();
	if (child == 0) { alarm(10); ptrace(PT_TRACE_ME, 0, 0, 0); raise(SIGTERM); _exit(3); }
	usleep(300000);
	WAIT(child, WNOHANG, STOPPED(SIGTERM));
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	WAIT(child, 0, EXITED(3));
	// execve() stops a traced process
	child = fork();
	if (child == 0) { alarm(10); ptrace(PT_TRACE_ME, 0, 0, 0); execl("/usr/bin/true", "true", (char*)0); _exit(9); }
	WAIT(child, 0, STOPPED(SIGTRAP));
	CHECK(pt(PT_CONTINUE, child, 0) == 0);
	WAIT(child, 0, EXITED(0));

	// a stop of a child that is not traced is left for a wait that asks for it
	start(0);
	kill(child, SIGSTOP);
	usleep(100000);
	WAIT(child, WNOHANG, NOTHING);
	WAIT(child, WUNTRACED, STOPPED(SIGSTOP));
	end();

	// the tracer ends: the process it attached to is killed
	for (int how = 0; how < 2; how++) {
		start(0);
		pid_t target = child;
		pid_t tracer = fork();
		if (tracer == 0) {
			alarm(10);
			int e = pt(PT_ATTACH, target, 0);
			sleep(1);
			if (how)
				e |= pt(PT_CONTINUE, target, 0);
			_exit(e);
		}
		int s = -1;
		while (waitpid(tracer, &s, 0) < 0 && errno == EINTR)
			;
		CHECK(s == 0);
		WAIT(child, 0, KILLED(SIGKILL));
	}

	// the tracer is not the parent: the parent hears nothing of the stops
	{
		int up[2], down[2];
		pid_t other = 0;
		char c;
		memset(sh, 0, sizeof *sh);
		pipe(up); pipe(down);
		pid_t mid = fork();
		if (mid == 0) {
			alarm(30);
			start(0);
			write(up[1], &child, sizeof child);
			read(down[0], &c, 1);
			// ECHILD on macOS, which hands the process over to the tracer
			int r = wt(child, WUNTRACED | WNOHANG);
			write(up[1], r == NOTHING || r == -ECHILD ? "y" : "n", 1);
			sleep(20);
			_exit(0);
		}
		read(up[0], &other, sizeof other);
		child = other;
		attach_running();
		kill(child, SIGUSR1);
		WAIT(child, 0, STOPPED(SIGUSR1));
		write(down[1], "g", 1);
		c = 0;
		read(up[0], &c, 1);
		CHECK(c == 'y');
		CHECK(pt(PT_CONTINUE, child, SIGUSR1) == 0);
		CHECK(runs() && sh->usr1 == 1);
		WAIT(child, WNOHANG, NOTHING);
		kill(child, SIGUSR1);
		WAIT(child, 0, STOPPED(SIGUSR1));
		CHECK(pt(PT_KILL, child, 0) == 0);
		kill(mid, SIGKILL);
		int s;
		while (waitpid(mid, &s, 0) < 0 && errno == EINTR)
			;
	}

	printf(g_failures ? "FAILED: %d\n" : "PASS ptrace_classic\n", g_failures);
	return g_failures != 0;
}
