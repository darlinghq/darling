// An audio unit made during the program can still be disposed of from an atexit() handler that was registered before the
// first audio call, as a program's termination routine does with its sound output.
#include <AudioUnit/AudioUnit.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static AudioComponentInstance unit;

static void dispose(void)
{
	OSStatus err = AudioComponentInstanceDispose(unit);
	if (err != noErr)
	{
		printf("FAIL: AudioComponentInstanceDispose during exit: %d\n", (int)err);
		fflush(stdout);
		_exit(1);
	}
	puts("PASS: the audio unit was disposed of during exit");
	fflush(stdout);
}

int main(void)
{
	AudioComponentDescription desc = {kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0};
	atexit(dispose);
	AudioComponent component = AudioComponentFindNext(NULL, &desc);
	if (!component || AudioComponentInstanceNew(component, &unit) != noErr)
	{
		puts("FAIL: there is no default output unit");
		fflush(stdout);
		_exit(1);
	}
	// disposing of a unit during the program makes the library set up all that disposing of one takes
	AudioComponentInstance other;
	if (AudioComponentInstanceNew(component, &other) != noErr || AudioComponentInstanceDispose(other) != noErr)
	{
		puts("FAIL: a second unit cannot be made and disposed of");
		fflush(stdout);
		_exit(1);
	}
	return 0;
}
