/*
 * A thread that draws into a window with a context of its own, without CGLLockContext, as many programs did: what
 * the main thread does with the same context, here setting the viewport after the window was resized, has to reach
 * it although the other thread has it current. A drawing thread that stays away from any place where it could
 * hand the context over for seconds must not hold up the main thread for long, and still gets the viewport
 * afterwards. One that waits for the main thread while it has the context current must not deadlock.
 */
#include <AGL/agl.h>
#include <Carbon/Carbon.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>
#include <unistd.h>

#ifdef __LP64__
#define COMPOSITING kWindowCompositingAttribute
#else
#define COMPOSITING 0
#endif

enum { FRAMES, FLUSHES, BUSY, WAITS_FOR_MAIN, TRADES };
static volatile int stop, mode, seenWidth, seenHeight, asked, answered;
static AGLContext context;
static CFRunLoopSourceRef mainSource;

static double now(void)
{
	struct timeval t;
	gettimeofday(&t, NULL);
	return t.tv_sec + t.tv_usec / 1e6;
}

static void answer(void* info)
{
	answered = asked;
}

static void* draw(void* argument)
{
	while (!stop) {
		aglSetCurrentContext(context);
		GLint viewport[4] = { 0 };
		glGetIntegerv(GL_VIEWPORT, viewport);
		seenWidth = viewport[2];
		seenHeight = viewport[3];
		glClear(GL_COLOR_BUFFER_BIT);
		if (mode == BUSY)
			usleep(2500000);
		else if (mode == WAITS_FOR_MAIN) {
			int mine = ++asked;
			CFRunLoopSourceSignal(mainSource);
			CFRunLoopWakeUp(CFRunLoopGetMain());
			while (answered != mine && !stop)
				usleep(1000);
		}
		if (mode == FLUSHES)
			glFlush();
		else
			aglSwapBuffers(context);
		if (mode != TRADES)
			usleep(16000);
	}
	aglSetCurrentContext(NULL);
	return NULL;
}

static void pump(double seconds)
{
	double end = now() + seconds;
	do {
		EventRef event;
		if (ReceiveNextEvent(0, NULL, 0.02, true, &event) == noErr) {
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, false);
	} while (now() < end);
}

static int run(int doubleBuffered, int how)
{
	static const char* names[] = { "swaps", "glFlush only", "busy thread", "thread that waits for the main thread" };
	GLint doubled[] = { AGL_RGBA, AGL_DOUBLEBUFFER, AGL_NONE };
	GLint single[] = { AGL_RGBA, AGL_NONE };
	Rect bounds = { 100, 100, 220, 260 };
	WindowRef window = NULL;
	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute | COMPOSITING, &bounds, &window) != noErr)
		return 1;
	ShowWindow(window);
	pump(0.3);
	AGLPixelFormat format = aglChoosePixelFormat(NULL, 0, doubleBuffered ? doubled : single);
	context = aglCreateContext(format, NULL);
	if (!aglSetWindowRef(context, window))
		return 1;

	pthread_t thread;
	stop = 0;
	mode = how;
	double longest = 0;
	pthread_create(&thread, NULL, draw, NULL);
	int failures = 0;
	const int sizes[3][2] = { { 320, 240 }, { 200, 150 }, { 300, 180 } };
	for (int i = 0; i < 3; i++) {
		pump(0.3);
		SizeWindow(window, sizes[i][0], sizes[i][1], true);
		double start = now();
		// what a program does when its window was resized
		aglSetCurrentContext(context);
		aglUpdateContext(context);
		glViewport(0, 0, sizes[i][0], sizes[i][1]);
		double took = now() - start;
		if (took > longest)
			longest = took;
		pump(how == BUSY ? 6 : 1);
		printf("%s buffered, %s, window %d x %d: the drawing thread's viewport is %d x %d\n",
			doubleBuffered ? "double" : "single", names[how], sizes[i][0], sizes[i][1], seenWidth, seenHeight);
		failures += seenWidth != sizes[i][0] || seenHeight != sizes[i][1];
	}
	printf("longest the main thread took: %.3f s\n", longest);
	failures += longest > 1.6;
	stop = 1;
	pump(how == BUSY ? 3 : 0.3);
	pthread_join(thread, NULL);
	aglSetCurrentContext(NULL);
	aglDestroyContext(context);
	aglDestroyPixelFormat(format);
	DisposeWindow(window);
	return failures;
}

// The context changes hands as often as the two threads can manage: a thread that gets it while the other one is
// still giving it up must get a context that works.
static int trade(int doubleBuffered, int times)
{
	GLint doubled[] = { AGL_RGBA, AGL_DOUBLEBUFFER, AGL_NONE };
	GLint single[] = { AGL_RGBA, AGL_NONE };
	Rect bounds = { 100, 100, 220, 260 };
	WindowRef window = NULL;
	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute | COMPOSITING, &bounds, &window) != noErr)
		return 1;
	ShowWindow(window);
	pump(0.3);
	AGLPixelFormat format = aglChoosePixelFormat(NULL, 0, doubleBuffered ? doubled : single);
	context = aglCreateContext(format, NULL);
	if (!aglSetWindowRef(context, window))
		return 1;
	pthread_t thread;
	stop = 0;
	mode = TRADES;
	pthread_create(&thread, NULL, draw, NULL);
	int failures = 0;
	for (int i = 0; i < times; i++) {
		aglSetCurrentContext(context);
		GLint viewport[4] = { 0 };
		glGetIntegerv(GL_VIEWPORT, viewport);
		failures += viewport[2] == 0;
		aglSetCurrentContext(NULL);
		if (i % 50 == 0)
			pump(0);
	}
	stop = 1;
	pump(0.3);
	pthread_join(thread, NULL);
	aglDestroyContext(context);
	aglDestroyPixelFormat(format);
	DisposeWindow(window);
	printf("%s buffered, the context traded %d times: %d failures\n", doubleBuffered ? "double" : "single", times,
		failures);
	return failures != 0;
}

int main(void)
{
	setbuf(stdout, NULL);
	CFRunLoopSourceContext sourceContext = { 0 };
	sourceContext.perform = answer;
	mainSource = CFRunLoopSourceCreate(NULL, 0, &sourceContext);
	CFRunLoopAddSource(CFRunLoopGetCurrent(), mainSource, kCFRunLoopCommonModes);
	int failures = trade(0, 3000) + trade(1, 3000);
	failures += run(1, FRAMES) + run(0, FRAMES) + run(0, FLUSHES) + run(1, BUSY) + run(1, WAITS_FOR_MAIN);
	printf("%d failures\n", failures);
	return failures != 0;
}
