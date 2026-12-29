// Copyright (C) 2026 Lubos Dolezel
// Component calls of several threads run at the same time: a call may wait for another thread that calls a component itself, as
// AudioOutputUnitStop() waits for a render callback that calls AudioUnitRender(). Build and run it for i386 as well as x86_64.
#include <CoreServices/CoreServices.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/time.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s\n", #cond); failures++; } else printf("PASS: %s\n", #cond); } while (0)

enum { kTestType = 'cppP', kTestSubType = 'cppS', kWaitSelect = 1, kSignalSelect = 2 };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static int waiting, signalled, closing, waitForSignalInClose, closes;

// Waits until *flag is set; the lock is held. Returns whether it was set within five seconds.
static int waitFor(int* flag)
{
	struct timeval now;
	gettimeofday(&now, NULL);
	struct timespec deadline = { now.tv_sec + 5, now.tv_usec * 1000 };
	while (!*flag)
		if (pthread_cond_timedwait(&changed, &lock, &deadline) != 0)
			break;
	return *flag;
}

static ComponentResult entry(ComponentParameters* params, Handle storage)
{
	ComponentResult result = noErr;
	pthread_mutex_lock(&lock);
	switch (params->what) {
	case kComponentOpenSelect:
		break;
	case kComponentCloseSelect:
		closes++;
		if (waitForSignalInClose) {
			closing = 1;
			pthread_cond_broadcast(&changed);
			result = waitFor(&signalled) ? noErr : ioErr;
		}
		break;
	case kWaitSelect:
		waiting = 1;
		pthread_cond_broadcast(&changed);
		result = waitFor(&signalled) ? noErr : ioErr;
		break;
	case kSignalSelect:
		signalled = 1;
		pthread_cond_broadcast(&changed);
		break;
	default:
		result = badComponentSelector;
	}
	pthread_mutex_unlock(&lock);
	return result;
}

// A request without parameters
static ComponentResult request(ComponentInstance ci, SInt16 what)
{
	ComponentParameters p;
	p.flags = 0;
	p.what = what;
	p.paramSize = 0;
	p.params[0] = (long) ci;
	return CallComponentDispatch(&p);
}

struct Signaller { ComponentInstance ci; int* after; ComponentResult result; };

static void* signaller(void* arg)
{
	struct Signaller* s = (struct Signaller*) arg;
	pthread_mutex_lock(&lock);
	waitFor(s->after);
	pthread_mutex_unlock(&lock);
	s->result = request(s->ci, kSignalSelect);
	return NULL;
}

int main(void)
{
	ComponentDescription cd = { kTestType, kTestSubType, 'test', 0, 0 };
	Component c = RegisterComponent(&cd, NewComponentRoutineUPP(entry), 0, NULL, NULL, NULL);
	ComponentInstance one = OpenComponent(c), two = OpenComponent(c);
	CHECK(one != NULL && two != NULL);

	// a call of another connection, and one of the same
	struct { ComponentInstance ci; const char* name; } others[] = { { two, "another connection" }, { one, "the same connection" } };
	for (int i = 0; i < 2; i++) {
		pthread_t thread;
		struct Signaller s = { others[i].ci, &waiting, -1 };
		waiting = signalled = 0;
		printf("a call that waits for a call of %s\n", others[i].name);
		pthread_create(&thread, NULL, signaller, &s);
		CHECK(request(one, kWaitSelect) == noErr);
		pthread_join(thread, NULL);
		CHECK(s.result == noErr);
	}

	// a close request that waits for a call of another connection
	pthread_t thread;
	struct Signaller s = { two, &closing, -1 };
	signalled = 0;
	waitForSignalInClose = 1;
	pthread_create(&thread, NULL, signaller, &s);
	CHECK(CloseComponent(one) == noErr);
	pthread_join(thread, NULL);
	CHECK(s.result == noErr);
	waitForSignalInClose = 0;

	CHECK(CountComponentInstances(c) == 1);
	CHECK(request(one, kSignalSelect) == badComponentInstance);
	CHECK(CloseComponent(one) == (OSErr) badComponentInstance);
	CHECK(CloseComponent(two) == noErr);
	CHECK(closes == 2);
	CHECK(CountComponentInstances(c) == 0);
	CHECK(UnregisterComponent(c) == noErr);
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
