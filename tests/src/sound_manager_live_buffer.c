/* The samples of a sound header stay in the program's memory and are read when they are played (Inside Macintosh: Sound has the
   program keep them locked while the sound plays): a program may write into a buffer ahead of the place that is being played,
   and may queue one buffer again and again. A sound whose callBackCmd has run is over for the program, which may reuse the
   memory at once. Memory that is given back while a sound is queued must not end the process; compressed sounds are decoded
   when they are queued, so they are heard even then.

   No sound device is read: the helper library (sound_manager_live_buffer_device.c) keeps the output unit from starting and hands
   the render callback to the test, which takes the samples itself. */
#include <Carbon/Carbon.h>
#include <AudioToolbox/AudioToolbox.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern AURenderCallbackStruct test_render;

#define RATE 0x56EE8BA3u /* 22254.5454 Hz */
#define N 4096

static int failures;
#define CHECK(c) do { if (!(c)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static float out[2 * N];

static void render(UInt32 frames)
{
	AudioBufferList list = { 1, { { 2, frames * 2 * sizeof(float), out } } };
	AudioUnitRenderActionFlags flags = 0;
	AudioTimeStamp ts = { 0 };

	test_render.inputProc(test_render.inputProcRefCon, &flags, &ts, 0, frames, &list);
}

static int all(const float* p, int frames, int value)
{
	int i;

	for (i = 0; i < 2 * frames; i++)
		if (p[i] != (value - 128) / 128.0f)
			return 0;
	return 1;
}

static void header(SoundHeader* h, void* samples, unsigned length)
{
	memset(h, 0, sizeof(*h));
	h->samplePtr = samples;
	h->length = length;
	h->sampleRate = RATE;
	h->encode = stdSH;
	h->baseFrequency = 60;
}

static void play(SndChannelPtr ch, const void* h)
{
	SndCommand c = { bufferCmd, 0, (long) h };

	CHECK(SndDoCommand(ch, &c, true) == noErr);
}

static unsigned char ring[2 * 1024], chain[512];
static SoundHeader chain_header;
static volatile int chain_next;

static void chain_callback(SndChannelPtr ch, SndCommand* cmd)
{
	SndCommand back = { callBackCmd, 0, 0 };

	if (chain_next > 8)
		return;
	memset(chain, 128 + chain_next++, sizeof(chain));
	play(ch, &chain_header);
	SndDoCommand(ch, &back, true);
}

/* A compressed sound whose header and packets are given back while it is queued is heard as it was: it is decoded when queued */
static void compressed_then_gone(OSType format, short compressionID, unsigned packetBytes, unsigned packetFrames)
{
	enum { packets = 64 };
	static float reference[2 * 2048];
	const UInt32 frames = packets * packetFrames < 1024 ? packets * packetFrames : 1024;
	SndChannelPtr ch = NULL;
	int pass, loud = 0;
	UInt32 i;

	CHECK(SndNewChannel(&ch, sampledSynth, initMono, NULL) == noErr);
	for (pass = 0; pass < 2; pass++)
	{
		vm_address_t memory = 0;
		CmpSoundHeader* h;
		unsigned char* data;

		CHECK(vm_allocate(mach_task_self(), &memory, 2 * vm_page_size, VM_FLAGS_ANYWHERE) == KERN_SUCCESS);
		h = (CmpSoundHeader*) memory;
		data = (unsigned char*) memory + vm_page_size;
		for (i = 0; i < packets * packetBytes; i++)
			data[i] = (i % packetBytes) < 2 && format == 'ima4' ? 0 : (unsigned char) (0x35 + 7 * i);
		h->samplePtr = (Ptr) data;
		h->numChannels = 1;
		h->sampleRate = RATE;
		h->encode = cmpSH;
		h->baseFrequency = 60;
		h->numFrames = packets;
		h->format = format;
		h->compressionID = compressionID;
		h->sampleSize = 16;
		play(ch, h);
		if (pass == 1)
			CHECK(vm_deallocate(mach_task_self(), memory, 2 * vm_page_size) == KERN_SUCCESS);
		render(frames);
		if (pass == 0)
		{
			memcpy(reference, out, frames * 2 * sizeof(float));
			CHECK(vm_deallocate(mach_task_self(), memory, 2 * vm_page_size) == KERN_SUCCESS);
			SndCommand quiet = { quietCmd, 0, 0 };
			CHECK(SndDoImmediate(ch, &quiet) == noErr);
		}
	}
	for (i = 0; i < 2 * frames; i++)
		loud += reference[i] != 0;
	CHECK(loud > 0);
	CHECK(memcmp(reference, out, frames * 2 * sizeof(float)) == 0);
	CHECK(SndDisposeChannel(ch, true) == noErr);
}

int main(void)
{
	SndChannelPtr ch = NULL;
	SoundHeader h;
	vm_address_t gone = 0;
	int i, seen[10] = { 0 }, last = 0, mixed = 0;

	if (SndNewChannel(&ch, sampledSynth, initMono, NULL) != noErr)
	{
		printf("no sound output\n");
		return 77;
	}

	/* one buffer queued twice and written while it plays */
	header(&h, ring, sizeof(ring));
	memset(ring, 10, sizeof(ring));
	play(ch, &h);
	play(ch, &h);
	CHECK(test_render.inputProc != NULL);
	if (!test_render.inputProc)
		return 1;
	render(1024);
	CHECK(all(out, 1024, 10));
	memset(ring + 1024, 20, 1024);
	render(1024);
	CHECK(all(out, 1024, 20));
	memset(ring, 30, 1024);
	render(1024);
	CHECK(all(out, 1024, 30));
	render(1024);
	CHECK(all(out, 1024, 20));
	CHECK(SndDisposeChannel(ch, true) == noErr);

	/* memory that is given back while the sound is queued: silence, not a fault */
	ch = NULL;
	CHECK(SndNewChannel(&ch, sampledSynth, initMono, NULL) == noErr);
	CHECK(vm_allocate(mach_task_self(), &gone, 8 * vm_page_size, VM_FLAGS_ANYWHERE) == KERN_SUCCESS);
	memset((void*) gone, 200, 8 * vm_page_size);
	header(&h, (void*) gone, 8 * vm_page_size);
	play(ch, &h);
	render(512);
	CHECK(all(out, 512, 200));
	CHECK(vm_deallocate(mach_task_self(), gone, 8 * vm_page_size) == KERN_SUCCESS);
	render(512);
	CHECK(all(out, 512, 128));
	CHECK(SndDisposeChannel(ch, true) == noErr);

	/* a callback that refills the same buffer and queues it again: every buffer is heard with what it held when it was queued */
	ch = NULL;
	CHECK(SndNewChannel(&ch, sampledSynth, initMono, NewSndCallBackUPP(chain_callback)) == noErr);
	header(&chain_header, chain, sizeof(chain));
	chain_next = 2;
	memset(chain, 129, sizeof(chain));
	play(ch, &chain_header);
	{
		SndCommand back = { callBackCmd, 0, 0 };

		CHECK(SndDoCommand(ch, &back, true) == noErr);
	}
	for (i = 0; i < 40; i++)
	{
		int k;

		render(1024);
		for (k = 0; k < 1024; k++)
		{
			const int v = (int) (out[2 * k] * 128.0f);

			if (v == 0)
				continue;
			if (v < 1 || v > 8 || v < last)
				mixed++;
			else
				seen[v]++;
			last = v;
		}
		usleep(20000);
	}
	CHECK(mixed == 0);
	for (i = 1; i <= 8; i++)
	{
		if (seen[i] != (int) sizeof(chain))
			printf("buffer %d: %d frames\n", i, seen[i]);
		CHECK(seen[i] == (int) sizeof(chain));
	}
	CHECK(SndDisposeChannel(ch, true) == noErr);

	compressed_then_gone('ima4', fixedCompression, 34, 64);
	compressed_then_gone('MAC3', threeToOne, 2, 6);

	printf("sound_manager_live_buffer: %d failures\n", failures);
	return failures != 0;
}
