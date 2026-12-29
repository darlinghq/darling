/*
 * A CGLSetCurrentContext that fails leaves the thread's current context as it was, and working: here the context that
 * is asked for is held by a thread that does not give it up.
 */
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

static volatile int holding, done;

static void* hold(void* context)
{
	CGLSetCurrentContext((CGLContextObj) context);
	glClear(GL_COLOR_BUFFER_BIT);
	holding = 1;
	while (!done)
		usleep(1000);
	CGLSetCurrentContext(NULL);
	return NULL;
}

static int draws(CGLContextObj mine, float red, float green, const char* when)
{
	GLubyte pixel[4] = { 0 };
	glClearColor(red, green, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
	int ok = CGLGetCurrentContext() == mine && pixel[0] == (GLubyte) (red * 255) && pixel[1] == (GLubyte) (green * 255);
	printf("%s %s: pixel %d %d, current context %s\n", ok ? "ok  " : "FAIL", when, pixel[0], pixel[1],
		CGLGetCurrentContext() == mine ? "kept" : "changed");
	return !ok;
}

static CGLContextObj mine, other;

/* Not the main thread, which is given such a context as its current one after a while. */
static void* try_other(void* result)
{
	int failures = 0;
	CGLSetCurrentContext(mine);
	failures += draws(mine, 1, 0, "before");
	CGLError error = CGLSetCurrentContext(other);
	printf("%s the context another thread holds is refused: %d\n", error != kCGLNoError ? "ok  " : "FAIL", error);
	failures += error == kCGLNoError;
	failures += draws(mine, 0, 1, "after the refusal");
	failures += draws(mine, 1, 1, "and again");
	CGLSetCurrentContext(NULL);
	*(int*) result = failures;
	return NULL;
}

int main(void)
{
	setbuf(stdout, NULL);
	CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, (CGLPixelFormatAttribute) 24, (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj format = NULL;
	GLint count = 0;
	if (CGLChoosePixelFormat(attributes, &format, &count) != kCGLNoError || format == NULL
		|| CGLCreateContext(format, NULL, &mine) != kCGLNoError || CGLCreateContext(format, NULL, &other) != kCGLNoError)
		return 1;
	pthread_t holder, second;
	pthread_create(&holder, NULL, hold, other);
	while (!holding)
		usleep(1000);
	int failures = 0;
	pthread_create(&second, NULL, try_other, &failures);
	pthread_join(second, NULL);
	done = 1;
	pthread_join(holder, NULL);
	CGLDestroyContext(mine);
	CGLDestroyContext(other);
	CGLDestroyPixelFormat(format);
	printf("%d failures\n", failures);
	return failures != 0;
}
