// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The sound of the Apple IIgs through the Sound Manager, and its MIDI interface through CoreMIDI with the test's own virtual endpoints.
// This runs in the guest only. check_host_audio.py records what is heard and judges it; with a file name as its argument, the program
// writes the samples of the speech there for it.
#include "iigs_host_audio.h"
#include "tool_test.h"

#include <Carbon/Carbon.h>
#include <CoreMIDI/MIDIServices.h>
#include <math.h>
#include <pthread.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static double seconds(void)
{
	UnsignedWide time;
	Microseconds(&time);
	return (time.hi * 4294967296.0 + time.lo) / 1e6;
}

/* A line for check_host_audio.py: the call that starts a sound comes now. */
static void starts(const char *what)
{
	struct timeval now;
	gettimeofday(&now, NULL);
	printf("%s at %ld.%06d\n", what, (long)now.tv_sec, (int)now.tv_usec);
	fflush(stdout);
}

/* An oscillator that plays its table once stops when so much time has gone by, also on a system without a sound device. */
static void output(void)
{
	static struct iigs_doc doc;
	struct iigs_sound sound = {.doc = &doc};
	iigs_doc_start(&doc);
	struct iigs_output *output = iigs_output_create(&sound);
	CHECK(output);
	iigs_output_poll(output);
	/* 32,768 bytes, one in each sample: 1.2 seconds */
	memset(doc.ram, 0x90, 0x8000);
	doc.ram[0x100] = 0xa0;
	iigs_doc_set(&doc, IIGS_DOC_LOW, 0);
	iigs_doc_set(&doc, IIGS_DOC_HIGH, 2);
	iigs_doc_set(&doc, IIGS_DOC_VOLUME, 40);
	iigs_doc_set(&doc, IIGS_DOC_POINTER, 0);
	iigs_doc_set(&doc, IIGS_DOC_SIZE, 7 << 3 | 7);
	starts("table");
	iigs_doc_set(&doc, IIGS_DOC_CONTROL, IIGS_DOC_ONE_SHOT);
	double start = seconds(), took;
	while (iigs_doc_sounds(&doc) && seconds() < start + 10) {
		iigs_output_poll(output);
		usleep(20000);
	}
	took = seconds() - start;
	double expected = 32768.0 / IIGS_DOC_RATE;
	/* The first sound of a process waits for the device. */
	if (took < expected - 0.2 || took > expected + 1.5)
		fprintf(stderr, "%f seconds and not %f\n", took, expected);
	CHECK(took > expected - 0.2 && took < expected + 1.5);
	/* A program that does not poll for a while does not catch up. */
	usleep(300000);
	for (unsigned i = 0; i < 3; ++i)
		iigs_output_poll(output);
	iigs_output_close(output);
}

#define CALLER (&c)
static void poll_for(struct iigs_output *output, double time)
{
	for (double start = seconds(); seconds() < start + time; usleep(20000))
		iigs_output_poll(output);
}

/* The note A for a second */
static void note(struct caller *caller, struct iigs_sound *sound, struct iigs_output *output, uint32_t instrument)
{
	#undef CALLER
	#define CALLER caller
	uint32_t generator = OK(0919, NORMAL, 64) & 0xffff;
	starts("note");
	OK(0B19, NORMAL, generator, 69, 127, instrument);
	poll_for(output, 1);
	CHECK(iigs_sound_sounds(sound));
	OK(0C19, NORMAL, generator, 69);
	#undef CALLER
	#define CALLER (&c)
}

/* A program plays a note three times, after a rest of half a second and one that is so long that the channel stops, and then speaks. */
static void tools(const char *path)
{
	enum { INSTRUMENT = 0x034000, TEXT = 0x034100, WAVE = 0x034200 };
	static struct caller c;
	static struct iigs_doc doc;
	static struct iigs_audio audio;
	static struct iigs_sound sound;
	struct machine m = machine();
	uint32_t handle;
	c.memory = m.memory;
	c.dispatch.mm = m.mm;
	c.dispatch.launch.owner = m.id;
	iigs_doc_start(&doc);
	audio.memory = m.memory;
	sound = (struct iigs_sound){.memory = m.memory, .doc = &doc, .audio = &audio};
	CHECK(iigs_audio_register(&audio, &c.dispatch) && iigs_sound_register(&sound, &c.dispatch));
	CHECK(!iigs_mm_allocate(m.mm, 0x8000, m.id, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_ADDRESS, ENTRY, &handle));
	struct iigs_output *output = iigs_output_create(&sound);
	CHECK(output);
	/* The first segment stays until NoteOff; one wave of a page, which is a sine */
	static const uint8_t instrument[] = {127, 0, 0x7f, 127, 0, 0, 0, 0, 0x7f, [24] = 2, 0, 0, 0, 0, 0, 1, 0, 127, 0x40, 0, 0, 0, 0};
	static const char text[] = "\x0b" "3mAHn 1dEY.";
	uint8_t wave[256];
	for (unsigned i = 0; i < sizeof(wave); ++i)
		wave[i] = (uint8_t)lround(128 + 100 * sin(i * 6.283185307179586 / 256));
	CHECK(iigs_guest_write(m.memory, INSTRUMENT, instrument, sizeof(instrument)));
	CHECK(iigs_guest_write(m.memory, TEXT, text, sizeof(text) - 1) && iigs_guest_write(m.memory, WAVE, wave, sizeof(wave)));
	OK(0208, NORMAL, 0x2000);
	OK(0219, NORMAL, 500, 0);
	OK(0908, NORMAL, WAVE, 0x4000, 256);
	/* The tool sets are started some time before the first note, as in most programs. */
	poll_for(output, 0.5);
	note(&c, &sound, output, INSTRUMENT);
	poll_for(output, 0.5);
	CHECK(!iigs_sound_sounds(&sound));
	note(&c, &sound, output, INSTRUMENT);
	poll_for(output, 3);
	note(&c, &sound, output, INSTRUMENT);
	poll_for(output, 0.5);
	/* The call returns when the text is spoken. */
	OK(0232, NORMAL);
	starts("speech");
	STOP(0932, NORMAL, IIGS_DISPATCH_SPEECH, 0x0150, 8, 2, TEXT);
	if (path) {
		struct iigs_sound same = sound;
		FILE *file = fopen(path, "wb");
		CHECK(file);
		for (uint64_t i = 0; i < (uint64_t)same.speech.text.frames * IIGS_DOC_RATE / IIGS_SPEECH_RATE; ++i) {
			int16_t sample = 0;
			iigs_speech_mix(&same, &sample);
			CHECK(fwrite(&sample, sizeof(sample), 1, file) == 1);
		}
		CHECK(!fclose(file));
	}
	double start = seconds(), expected = sound.speech.text.frames / (double)IIGS_SPEECH_RATE;
	while (iigs_cpu_run(&c.cpu, 1000) == IIGS_STOP_TRAP && c.dispatch.result.stop == IIGS_DISPATCH_SPEECH && seconds() < start + 10) {
		iigs_output_poll(output);
		usleep(20000);
	}
	double took = seconds() - start;
	CHECK(c.dispatch.result.stop == IIGS_DISPATCH_NONE && !c.cpu.a && took > expected - 0.2 && took < expected + 0.5);
	usleep(200000); /* what is queued */
	iigs_output_close(output);
	iigs_audio_close(&audio);
	iigs_sound_close(&sound);
	destroy(&m);
}

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t heard[4096];
static unsigned heard_count;

static void hear(const MIDIPacketList *list, void *context, void *connection)
{
	(void)context;
	(void)connection;
	pthread_mutex_lock(&lock);
	const MIDIPacket *packet = &list->packet[0];
	for (UInt32 i = 0; i < list->numPackets; ++i, packet = MIDIPacketNext(packet)) {
		if (packet->length <= sizeof(heard) - heard_count) {
			memcpy(heard + heard_count, packet->data, packet->length);
			heard_count += packet->length;
		}
	}
	pthread_mutex_unlock(&lock);
}

static void midi(void)
{
	struct iigs_midi_port port;
	MIDIClientRef client;
	MIDIEndpointRef source, destination;
	unsigned directions = 0;
	uint16_t error = 1;
	uint8_t bytes[1000], back[1000];
	for (unsigned i = 0; i < sizeof(bytes); ++i)
		bytes[i] = i % 3 ? i % 100 : 0x90;
	CHECK(iigs_midi_port_create(&port));
	CHECK(!port.send(port.context, bytes, 3) && !port.receive(port.context, back, 10, &error) && !error);
	CHECK(!MIDIClientCreate(CFSTR("Test"), NULL, NULL, &client));
	CHECK(!MIDISourceCreate(client, CFSTR("Source"), &source) && !MIDIDestinationCreate(client, CFSTR("Destination"), hear, NULL, &destination));
	if (MIDIGetSource(0) != source || MIDIGetDestination(0) != destination) {
		/* The port takes the first ones, which are those of a real device here. */
		fprintf(stderr, "skipped: this system has MIDI devices\n");
	} else {
		CHECK(!port.open(port.context, 0, true, &directions) && directions == (IIGS_MIDI_IN | IIGS_MIDI_OUT));
		CHECK(port.send(port.context, bytes, sizeof(bytes)));
		for (unsigned i = 0; i < 100; ++i, usleep(20000)) {
			pthread_mutex_lock(&lock);
			bool all = heard_count == sizeof(bytes);
			pthread_mutex_unlock(&lock);
			if (all)
				break;
		}
		pthread_mutex_lock(&lock);
		CHECK(heard_count == sizeof(bytes) && !memcmp(heard, bytes, sizeof(bytes)));
		pthread_mutex_unlock(&lock);
		MIDIPacketList list;
		MIDIPacket *packet = MIDIPacketListInit(&list);
		packet = MIDIPacketListAdd(&list, sizeof(list), packet, 0, 200, bytes);
		CHECK(packet && !MIDIReceived(source, &list));
		unsigned count = 0;
		for (unsigned i = 0; i < 100 && count < 200; ++i, usleep(20000))
			count += port.receive(port.context, back + count, count < 150 ? 70 : 100, &error);
		CHECK(count == 200 && !error && !memcmp(back, bytes, 200));
		/* More than there is room for: the program is told once. */
		for (unsigned i = 0; i < 100; ++i)
			CHECK(!MIDIReceived(source, &list));
		usleep(500000);
		for (count = 0, error = 0; !error && count < 1; ++count)
			(void)port.receive(port.context, back, 1, &error);
		CHECK(error == 0x2083);
		CHECK(port.receive(port.context, back, 1, &error) == 1 && !error);
		port.close(port.context);
		CHECK(!port.receive(port.context, back, 1, &error) && !port.send(port.context, bytes, 3));
		CHECK(!port.open(port.context, 0, true, &directions) && !port.receive(port.context, back, 1, &error));
	}
	iigs_midi_port_destroy(&port);
	MIDIClientDispose(client);
}

int main(int argc, char **argv)
{
	output();
	tools(argc > 1 ? argv[1] : NULL);
	midi();
	return 0;
}
