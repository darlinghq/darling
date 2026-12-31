// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The sound of the Apple IIgs through the Sound Manager, and its MIDI interface through CoreMIDI with the test's own virtual endpoints.
// This runs in the guest only.
#include "iigs_host_audio.h"
#include "iigs_test.h"

#include <Carbon/Carbon.h>
#include <CoreMIDI/MIDIServices.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

static double seconds(void)
{
	UnsignedWide time;
	Microseconds(&time);
	return (time.hi * 4294967296.0 + time.lo) / 1e6;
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
	iigs_doc_set(&doc, IIGS_DOC_CONTROL, IIGS_DOC_ONE_SHOT);
	double start = seconds(), took;
	while (iigs_doc_sounds(&doc) && seconds() < start + 10) {
		iigs_output_poll(output);
		usleep(20000);
	}
	took = seconds() - start;
	double expected = 32768.0 / IIGS_DOC_RATE;
	if (took < expected - 0.2 || took > expected + 0.5)
		fprintf(stderr, "%f seconds and not %f\n", took, expected);
	CHECK(took > expected - 0.2 && took < expected + 0.5);
	/* A program that does not poll for a while does not catch up. */
	usleep(300000);
	for (unsigned i = 0; i < 3; ++i)
		iigs_output_poll(output);
	iigs_output_close(output);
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

int main(void)
{
	output();
	midi();
	return 0;
}
