// Copyright (C) 2026 Lubos Dolezel
//
// The common macOS pattern for a context shared by two threads: the main
// thread makes the context current at set-up and then only runs its run
// loop (it never locks, unlocks or makes the context current again), while
// a render thread locks the context with CGLLockContext, makes it current,
// draws, flushes and unlocks, and keeps issuing GL calls after unlocking.
// The render thread must get the context on its first attempt, within a
// bounded time, on every frame. Also checked: nested locks, errors for a
// NULL context, and that a context used by a single thread keeps its
// binding after CGLUnlockContext. The main thread may also be busy with GL
// calls for longer than a short grace period before it returns to its run
// loop, or take the context's lock itself while the render thread waits. A
// render thread may also hold an application lock while it asks for the
// context, with a main thread that returned to its run loop earlier and then
// blocks on that lock: the render thread must get the context at once. The
// main thread may also be inside nested CGLLockContext calls and a nested run
// loop, with its context current, when another thread makes the context
// current without locking it: that thread must still get the context (on
// macOS at once, here once the main thread leaves the lock) and never see an
// error. Last, the main thread locks, draws and unlocks the context over and
// over while another thread repeatedly makes it current without locking:
// every attempt of that thread must succeed, whichever way the two interleave.
// And: a render thread holds the context's lock and asks for the binding the
// main thread has, while the main thread calls a CGL function that reads the
// context's drawables (CGLGetPBuffer): neither may wait for the other.
// Needs an offscreen OpenGL context (a host EGL driver).
#include <CoreFoundation/CoreFoundation.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

static CGLContextObj g_context;
static volatile int g_done;

// One frame of a render thread: lock, make current, draw, flush, unlock,
// then more GL work outside the lock.
static void render_frame(int frame)
{
	CHECK(CGLLockContext(g_context) == kCGLNoError);
	CGLError error = CGLSetCurrentContext(g_context);
	if (error != kCGLNoError)
		printf("frame %d: CGLSetCurrentContext failed with %d\n", frame, (int) error);
	CHECK(error == kCGLNoError);
	CHECK(CGLGetCurrentContext() == g_context);
	CHECK(glGetString(GL_VERSION) != NULL);
	CHECK(CGLFlushDrawable(g_context) == kCGLNoError);
	CHECK(CGLUnlockContext(g_context) == kCGLNoError);
	// GL after the unlock must still work on this thread.
	CHECK(CGLGetCurrentContext() == g_context);
	CHECK(glGetString(GL_VERSION) != NULL);
}

static void* render_thread(void* arg)
{
	(void) arg;
	for (int frame = 0; frame < 20; frame++) {
		render_frame(frame);
		usleep(2000);
	}
	g_done = 1;
	CFRunLoopStop(CFRunLoopGetMain());
	return NULL;
}

static pthread_mutex_t g_app_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_stage;

static double now_seconds(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1e6;
}

// Render thread that holds an application lock while it asks for the context.
static void* locking_render_thread(void* arg)
{
	(void) arg;
	// First contact: the context is only locked, which tells the framework
	// that a second thread uses it.
	CHECK(CGLLockContext(g_context) == kCGLNoError);
	CHECK(CGLUnlockContext(g_context) == kCGLNoError);
	g_stage = 1;
	while (g_stage < 2)
		usleep(1000);

	pthread_mutex_lock(&g_app_lock);
	g_stage = 3;
	double start = now_seconds();
	CHECK(CGLLockContext(g_context) == kCGLNoError);
	CGLError error = CGLSetCurrentContext(g_context);
	double waited = now_seconds() - start;
	if (error != kCGLNoError || waited > 3.0)
		printf("locked render thread: error %d after %.2f s\n", (int) error, waited);
	CHECK(error == kCGLNoError);
	CHECK(waited < 3.0);
	CHECK(glGetString(GL_VERSION) != NULL);
	CHECK(CGLFlushDrawable(g_context) == kCGLNoError);
	CHECK(CGLUnlockContext(g_context) == kCGLNoError);
	CGLSetCurrentContext(NULL);
	pthread_mutex_unlock(&g_app_lock);
	g_done = 1;
	return NULL;
}

// A thread that makes the context current without locking it, while the main
// thread has the context current and locked (twice) and runs a nested run
// loop.
static volatile CGLError g_unlocked_error = (CGLError) -1;

static void* unlocked_setcurrent_thread(void* arg)
{
	(void) arg;
	// First contact: tells the framework that a second thread uses the
	// context.
	CHECK(CGLLockContext(g_context) == kCGLNoError);
	CHECK(CGLUnlockContext(g_context) == kCGLNoError);
	g_stage = 1;
	while (g_stage < 2)
		usleep(1000);
	// Let the main thread get into its nested locks first.
	usleep(100000);
	CGLError error = CGLSetCurrentContext(g_context);
	if (error == kCGLNoError) {
		CHECK(glGetString(GL_VERSION) != NULL);
		CGLSetCurrentContext(NULL);
	}
	g_unlocked_error = error;
	g_done = 1;
	return NULL;
}

// A thread that makes the context current again and again without locking it,
// while the main thread keeps locking and unlocking it.
static void* churn_thread(void* arg)
{
	(void) arg;
	for (int i = 0; i < 400; i++) {
		CGLError error = CGLSetCurrentContext(g_context);
		if (error != kCGLNoError) {
			printf("churn %d: CGLSetCurrentContext failed with %d\n", i, (int) error);
			g_unlocked_error = error;
			break;
		}
		CHECK(glGetString(GL_VERSION) != NULL);
		CGLSetCurrentContext(NULL);
		usleep(i % 3 ? 100 : 1000);
	}
	g_done = 1;
	return NULL;
}

// Render thread that asks for the context's binding, which the main thread
// has, while it holds the context's lock.
static volatile double g_lock_holder_wait = -1;

static void* lock_holding_render_thread(void* arg)
{
	(void) arg;
	CHECK(CGLLockContext(g_context) == kCGLNoError);
	CHECK(CGLSetCurrentContext(g_context) == kCGLNoError);
	g_stage = 3;
	double start = now_seconds();
	CHECK(glGetString(GL_VERSION) != NULL);
	g_lock_holder_wait = now_seconds() - start;
	CHECK(CGLUnlockContext(g_context) == kCGLNoError);
	CGLSetCurrentContext(NULL);
	g_done = 1;
	return NULL;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	signal(SIGALRM, on_alarm);
	alarm(60);

	CGLPixelFormatAttribute attrs[] = { 0 };
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CHECK(CGLChoosePixelFormat(attrs, &format, &screens) == kCGLNoError);
	CHECK(CGLLockContext(NULL) == kCGLBadContext);
	CHECK(CGLUnlockContext(NULL) == kCGLBadContext);

	// Main thread: set-up, then (1) only the run loop, (2) a long stretch of
	// GL work before the run loop, (3) a CGLLockContext while the render
	// thread already holds the lock and waits for the main thread.
	for (int mode = 0; mode < 7; mode++) {
		g_done = 0;
		CHECK(CGLCreateContext(format, NULL, &g_context) == kCGLNoError);
		if (!g_context) {
			printf("FAIL: no context\n");
			return 1;
		}
		CHECK(CGLSetCurrentContext(g_context) == kCGLNoError);
		CHECK(glGetString(GL_VERSION) != NULL);

		pthread_t thread;
		if (mode == 3) {
			g_stage = 0;
			pthread_create(&thread, NULL, locking_render_thread, NULL);
			while (g_stage < 1)
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
			// Back in the run loop at least once after the second thread
			// showed up, then block on the application lock the render
			// thread takes next.
			for (int i = 0; i < 4; i++)
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
			g_stage = 2;
			while (g_stage < 3)
				usleep(1000);
			pthread_mutex_lock(&g_app_lock);
			pthread_mutex_unlock(&g_app_lock);
			pthread_join(thread, NULL);
			// The main thread has the context current and draws with it
			// after making it current again, and after locking it.
			CHECK(CGLGetCurrentContext() == g_context);
			CHECK(CGLSetCurrentContext(g_context) == kCGLNoError);
			CHECK(glGetString(GL_VERSION) != NULL);
			CHECK(CGLSetCurrentContext(NULL) == kCGLNoError);
			CHECK(CGLSetCurrentContext(g_context) == kCGLNoError);
			CHECK(CGLLockContext(g_context) == kCGLNoError);
			CHECK(glGetString(GL_VERSION) != NULL);
			CHECK(CGLFlushDrawable(g_context) == kCGLNoError);
			CHECK(CGLUnlockContext(g_context) == kCGLNoError);
			CGLSetCurrentContext(NULL);
			CGLDestroyContext(g_context);
			continue;
		}
		if (mode == 4) {
			g_stage = 0;
			pthread_create(&thread, NULL, unlocked_setcurrent_thread, NULL);
			while (g_stage < 1)
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
			for (int i = 0; i < 4; i++)
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
			CHECK(CGLLockContext(g_context) == kCGLNoError);
			CHECK(CGLSetCurrentContext(g_context) == kCGLNoError);
			g_stage = 2;
			usleep(300000);
			CHECK(CGLLockContext(g_context) == kCGLNoError);
			// A nested run loop inside the locks.
			for (int i = 0; i < 4; i++)
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
			CHECK(glGetString(GL_VERSION) != NULL);
			CHECK(CGLUnlockContext(g_context) == kCGLNoError);
			CHECK(CGLUnlockContext(g_context) == kCGLNoError);
			while (!g_done)
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
			pthread_join(thread, NULL);
			if (g_unlocked_error != kCGLNoError)
				printf("unlocked CGLSetCurrentContext failed with %d\n", (int) g_unlocked_error);
			CHECK(g_unlocked_error == kCGLNoError);
			// The main thread uses the context again.
			CHECK(CGLSetCurrentContext(g_context) == kCGLNoError);
			CHECK(CGLLockContext(g_context) == kCGLNoError);
			CHECK(glGetString(GL_VERSION) != NULL);
			CHECK(CGLUnlockContext(g_context) == kCGLNoError);
			CGLSetCurrentContext(NULL);
			CGLDestroyContext(g_context);
			continue;
		}
		if (mode == 6) {
			g_stage = 0;
			// The main thread has drawn with the context, so it holds the
			// binding, when the render thread starts.
			pthread_create(&thread, NULL, lock_holding_render_thread, NULL);
			while (g_stage < 3)
				usleep(1000);
			// The render thread holds the lock and asks for the binding.
			usleep(100000);
			double start = now_seconds();
			CGLPBufferObj pbuffer = (CGLPBufferObj) 1;
			CHECK(CGLGetPBuffer(g_context, &pbuffer, NULL, NULL, NULL) == kCGLNoError);
			double waited = now_seconds() - start;
			if (waited > 3.0)
				printf("CGLGetPBuffer on the main thread took %.2f s\n", waited);
			CHECK(waited < 3.0);
			CHECK(pbuffer == NULL);
			while (!g_done)
				CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
			pthread_join(thread, NULL);
			if (g_lock_holder_wait > 3.0)
				printf("the render thread waited %.2f s for the binding\n", g_lock_holder_wait);
			CHECK(g_lock_holder_wait >= 0 && g_lock_holder_wait < 3.0);
			// The main thread draws with the context again.
			CHECK(CGLSetCurrentContext(g_context) == kCGLNoError);
			CHECK(glGetString(GL_VERSION) != NULL);
			CGLSetCurrentContext(NULL);
			CGLDestroyContext(g_context);
			continue;
		}
		if (mode == 5) {
			g_unlocked_error = kCGLNoError;
			pthread_create(&thread, NULL, churn_thread, NULL);
			while (!g_done) {
				CHECK(CGLLockContext(g_context) == kCGLNoError);
				CHECK(CGLGetCurrentContext() == g_context);
				CHECK(CGLUnlockContext(g_context) == kCGLNoError);
				usleep(50);
			}
			pthread_join(thread, NULL);
			CHECK(g_unlocked_error == kCGLNoError);
			CGLSetCurrentContext(NULL);
			CGLDestroyContext(g_context);
			continue;
		}
		pthread_create(&thread, NULL, render_thread, NULL);
		if (mode == 1) {
			// Longer than any short grace period: busy with GL calls, not
			// back in the run loop yet.
			for (int i = 0; i < 60; i++) {
				CHECK(glGetString(GL_VERSION) != NULL);
				usleep(10000);
			}
		} else if (mode == 2) {
			usleep(100000);
			CHECK(CGLLockContext(g_context) == kCGLNoError);
			CHECK(CGLUnlockContext(g_context) == kCGLNoError);
		}
		while (!g_done)
			CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
		pthread_join(thread, NULL);

		// Nested locks on one thread.
		CHECK(CGLLockContext(g_context) == kCGLNoError);
		CHECK(CGLLockContext(g_context) == kCGLNoError);
		CHECK(CGLUnlockContext(g_context) == kCGLNoError);
		CHECK(CGLUnlockContext(g_context) == kCGLNoError);
		CGLSetCurrentContext(NULL);
		CGLDestroyContext(g_context);
	}

	// A context used by a single thread keeps its binding after unlocking.
	CGLContextObj single = NULL;
	CHECK(CGLCreateContext(format, NULL, &single) == kCGLNoError);
	CHECK(CGLLockContext(single) == kCGLNoError);
	CHECK(CGLSetCurrentContext(single) == kCGLNoError);
	CHECK(CGLUnlockContext(single) == kCGLNoError);
	CHECK(CGLGetCurrentContext() == single);
	CHECK(glGetString(GL_VERSION) != NULL);
	CGLSetCurrentContext(NULL);
	CGLDestroyContext(single);

	CGLDestroyPixelFormat(format);
	if (g_failures) {
		printf("FAILED: %d\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
