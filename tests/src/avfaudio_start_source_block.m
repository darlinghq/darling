// CFLAGS: -framework Foundation -framework AVFAudio
// -startAndReturnError: returns although a source node's render block calls back into the engine
// (reads isRunning). Needs an audio output: exits 77 (SKIP) when the engine cannot start.
#import <AVFAudio/AVFAudio.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static atomic_int g_renders;

static void on_alarm(int sig)
{
	static const char msg[] = "FAIL: the engine hung\n";
	write(STDOUT_FILENO, msg, sizeof(msg) - 1);
	_exit(1);
}

int main(void)
{
	@autoreleasepool {
		AVAudioEngine* engine = [[AVAudioEngine alloc] init];
		AVAudioSourceNode* source = [[AVAudioSourceNode alloc] initWithRenderBlock:
			^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frameCount,
				AudioBufferList* outputData) {
				(void) engine.isRunning;
				atomic_fetch_add(&g_renders, 1);
				for (UInt32 i = 0; i < outputData->mNumberBuffers; i++)
					memset(outputData->mBuffers[i].mData, 0, outputData->mBuffers[i].mDataByteSize);
				*isSilence = YES;
				return noErr;
			}];
		[engine attachNode:source];
		[engine connect:source to:engine.mainMixerNode format:nil];

		signal(SIGALRM, on_alarm);
		alarm(10);

		NSError* error = nil;
		if (![engine startAndReturnError:&error])
		{
			printf("SKIP: the engine cannot start, is there an audio output? %s\n", [[error description] UTF8String]);
			return 77;
		}
		while (!atomic_load(&g_renders))
			usleep(10000);
		[engine stop];
		alarm(0);

		[source release];
		[engine release];
	}
	printf("ALL PASSED\n");
	return 0;
}
