// The classic calls that the 64-bit CarbonCore of macOS exports although the headers of Apple hide them there: Apple's own
// libraries bind to these names, so a CarbonCore without them leaves Apple's definition in use on Darling's state.
// The calls are looked up by name, as such a client does.
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

struct QE { struct QE* qLink; short qType; short qData[1]; };
struct QH { short qFlags; struct QE* qHead; struct QE* qTail; };

static void* sym(const char* name)
{
	void* p = dlsym(RTLD_DEFAULT, name);
	if (!p)
	{
		printf("FAIL missing export %s\n", name);
		g_failures++;
	}
	return p;
}

int main(void)
{
	void (*enq)(void*, void*) = sym("Enqueue");
	short (*deq)(void*, void*) = sym("Dequeue");
	short (*scriptOrder)(short, short) = sym("ScriptOrder");
	short (*fontToScript)(short) = sym("FontToScript");
	long (*getScriptVariable)(short, short) = sym("GetScriptVariable");
	short (*findFolder)(short, unsigned int, unsigned char, short*, long*) = sym("FindFolder");
	if (!enq || !deq || !scriptOrder || !fontToScript || !getScriptVariable || !findFolder)
		return 1;

	struct QH queue;
	memset(&queue, 0, sizeof queue);
	struct QE a = { 0 }, b = { 0 }, c = { 0 };
	enq(&a, &queue);
	enq(&b, &queue);
	CHECK(queue.qHead == &a && queue.qTail == &b && a.qLink == &b);
	CHECK(deq(&c, &queue) == -1);	// qErr: not in the queue
	CHECK(deq(&a, &queue) == 0 && queue.qHead == &b && queue.qTail == &b);
	CHECK(deq(&b, &queue) == 0 && queue.qHead == NULL && queue.qTail == NULL);

	CHECK(scriptOrder(0, 1) == -1 && scriptOrder(1, 0) == 1 && scriptOrder(2, 2) == 0);
	CHECK(fontToScript(0) == 0 && fontToScript(20000) == 0);
	CHECK(getScriptVariable(0, 0) == 0x1000 && getScriptVariable(0, 4) == 255 && getScriptVariable(0, 39) == 0);

	short vol = 0;
	long dir = 0;
	CHECK(findFolder(-32768, 'temp', 1, &vol, &dir) == 0 || findFolder(-32768, 'temp', 1, &vol, &dir) == -43);
	CHECK(findFolder(-32768, 'temp', 1, NULL, &dir) == -50);	// paramErr

	if (g_failures)
		return 1;
	printf("OK\n");
	return 0;
}
