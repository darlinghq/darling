// CFLAGS: -framework Foundation -framework AVFAudio
// A source node's render block calls -stop, and the engine is started again from the main thread
// while that call of the block is still running. In the first round the call then returns, and the
// first worker thread must not call the block again. In the second round the engine is stopped and
// released while the call still runs. Needs an audio output: exits 77 (SKIP) when the engine cannot
// start.
#import <AVFAudio/AVFAudio.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static atomic_int g_renders;
static atomic_bool g_stopped;
static atomic_bool g_release;
static atomic_bool g_returning;
static atomic_bool g_calledAgain;
static pthread_t g_firstThread;
static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	static const char msg[] = "FAIL: the engine hung\n";
	write(STDOUT_FILENO, msg, sizeof(msg) - 1);
	_exit(1);
}

// Returns 77 when the engine cannot start at all.
static int run(BOOL releaseWhileBlocked)
{
	atomic_store(&g_renders, 0);
	atomic_store(&g_stopped, false);
	atomic_store(&g_release, false);
	atomic_store(&g_returning, false);
	atomic_store(&g_calledAgain, false);

	// __block: the render block must not keep the engine alive.
	__block AVAudioEngine* engine = [[AVAudioEngine alloc] init];
	AVAudioSourceNode* source = [[AVAudioSourceNode alloc] initWithRenderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frameCount,
			AudioBufferList* outputData) {
			if (atomic_fetch_add(&g_renders, 1) == 0)
			{
				g_firstThread = pthread_self();
				[engine stop];
				atomic_store(&g_stopped, true);
				while (!atomic_load(&g_release))
					usleep(10000);
				atomic_store(&g_returning, true);
			}
			else if (atomic_load(&g_stopped) && pthread_equal(pthread_self(), g_firstThread))
				atomic_store(&g_calledAgain, true);
			for (UInt32 i = 0; i < outputData->mNumberBuffers; i++)
				memset(outputData->mBuffers[i].mData, 0, outputData->mBuffers[i].mDataByteSize);
			*isSilence = YES;
			return noErr;
		}];
	[engine attachNode:source];
	[engine connect:source to:engine.mainMixerNode format:nil];

	alarm(10);

	NSError* error = nil;
	if (![engine startAndReturnError:&error])
	{
		printf("SKIP: the engine cannot start, is there an audio output? %s\n", [[error description] UTF8String]);
		return 77;
	}
	while (!atomic_load(&g_stopped))
		usleep(10000);
	CHECK(!engine.isRunning);

	CHECK([engine startAndReturnError:&error]);
	if (engine.isRunning)
	{
		while (atomic_load(&g_renders) < 2)
			usleep(10000);
	}
	if (releaseWhileBlocked)
	{
		[engine stop];
		[engine release];
	}
	atomic_store(&g_release, true);

	while (!atomic_load(&g_returning))
		usleep(10000);
	// The first worker ends after its block returns; a fault there must show before going on.
	usleep(200000);
	CHECK(!atomic_load(&g_calledAgain));
	if (!releaseWhileBlocked)
	{
		[engine stop];
		[engine release];
	}
	alarm(0);

	[source release];
	return 0;
}

int main(void)
{
	@autoreleasepool {
		signal(SIGALRM, on_alarm);
		if (run(NO) == 77)
			return 77;
		// The first round showed that there is an output, so a skip here is a failure.
		CHECK(run(YES) == 0);
	}
	if (g_failures)
		printf("FAILED %d\n", g_failures);
	else
		printf("ALL PASSED\n");
	return g_failures != 0;
}
