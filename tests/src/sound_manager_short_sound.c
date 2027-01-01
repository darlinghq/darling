/* A program that plays a short sound and disposes of the channel as soon as the channel is idle, as games do, must not lose the sound:
   the Sound Manager is idle when the sound has been handed to the device, which is before it has been heard.

   Prints the results of the calls; whether the sound is heard is measured on a capture of the output (a private PulseAudio with a
   null sink): four tones of 92 ms, about 2 s apart, must be in it. */
#include <Carbon/Carbon.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
	const unsigned rate = 11127, frames = rate * 92 / 1000;
	unsigned i;
	int n;
	SoundHeader* h = calloc(1, sizeof(SoundHeader) + frames);

	h->length = frames;
	h->sampleRate = rate << 16;
	h->encode = stdSH;
	h->baseFrequency = 60;
	for (i = 0; i < frames; i++)
		h->sampleArea[i] = 128 + (int) (100 * sin(2 * M_PI * 440 * i / rate));
	/* two channels that are disposed of as soon as they are idle, then one channel that plays twice and stays open */
	for (n = 0; n < 3; n++)
	{
		SndChannelPtr ch = NULL;
		SndCommand c = { bufferCmd, 0, (long) h };
		SCStatus st;
		int k;

		printf("SndNewChannel %d\n", SndNewChannel(&ch, sampledSynth, initMono, NULL));
		for (k = 0; k < (n < 2 ? 1 : 2); k++)
		{
			printf("SndDoCommand %d\n", SndDoCommand(ch, &c, false));
			do
			{
				usleep(5000);
				SndChannelStatus(ch, sizeof(st), &st);
			} while (st.scChannelBusy);
			if (n == 2)
				sleep(2);
		}
		printf("SndDisposeChannel %d\n", SndDisposeChannel(ch, true));
		fflush(stdout);
		sleep(2);
	}
	free(h);
	return 0;
}
