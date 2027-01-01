// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_host_audio.h"

#include <CoreMIDI/MIDIServices.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { INPUT_SIZE = 16384, PACKET = 256, NO_DEVICE = 0x2080, OVERRUN = 0x2083, NO_CONNECTION };

/* Most programs have no use for MIDI, so CoreMIDI is loaded when one opens the interface. */
#define ROUTINES(X) X(MIDIClientCreate) X(MIDIClientDispose) X(MIDIGetSource) X(MIDIGetDestination) X(MIDIInputPortCreate) \
	X(MIDIOutputPortCreate) X(MIDIPortConnectSource) X(MIDIPortDispose) X(MIDISend) X(MIDIPacketListInit) X(MIDIPacketListAdd)

struct port {
	void *library;
	MIDIClientRef client;
	MIDIPortRef input, output;
	MIDIEndpointRef destination;
	pthread_mutex_t lock; /* for the rest, which CoreMIDI's thread writes */
	bool overrun;
	unsigned head, used;
	uint8_t bytes[INPUT_SIZE];
#define MEMBER(name) __typeof__(&name) name;
	ROUTINES(MEMBER)
#undef MEMBER
};

static bool load(struct port *port)
{
	if (port->client)
		return true;
	if (!port->library)
		port->library = dlopen("/System/Library/Frameworks/CoreMIDI.framework/CoreMIDI", RTLD_LOCAL | RTLD_LAZY);
	if (!port->library)
		return false;
#define LOAD(name) \
	if (!(port->name = (__typeof__(&name))dlsym(port->library, #name))) \
		return false;
	ROUTINES(LOAD)
#undef LOAD
	return !port->MIDIClientCreate(CFSTR("Apple IIgs"), NULL, NULL, &port->client);
}

static void close_port(void *context)
{
	struct port *port = context;
	if (port->input)
		port->MIDIPortDispose(port->input);
	if (port->output)
		port->MIDIPortDispose(port->output);
	port->input = port->output = 0;
	port->destination = 0;
	pthread_mutex_lock(&port->lock);
	port->head = port->used = 0;
	port->overrun = false;
	pthread_mutex_unlock(&port->lock);
}

/* On CoreMIDI's thread */
static void take(const MIDIPacketList *list, void *context, void *connection)
{
	struct port *port = context;
	(void)connection;
	pthread_mutex_lock(&port->lock);
	const MIDIPacket *packet = &list->packet[0];
	for (UInt32 i = 0; i < list->numPackets; ++i, packet = MIDIPacketNext(packet)) {
		if (packet->length > INPUT_SIZE - port->used) {
			port->overrun = true;
			break;
		}
		for (unsigned j = 0; j < packet->length; ++j)
			port->bytes[(port->head + port->used++) % INPUT_SIZE] = packet->data[j];
	}
	pthread_mutex_unlock(&port->lock);
}

static uint16_t open_port(void *context, unsigned slot, bool external, unsigned *directions)
{
	struct port *port = context;
	(void)slot;
	(void)external;
	close_port(port);
	if (!load(port))
		return NO_DEVICE;
	/* GUESS: the interface of the program is the first source and the first destination that the host has. A IIgs program can only choose a
	 * slot. */
	MIDIEndpointRef source = port->MIDIGetSource(0);
	port->destination = port->MIDIGetDestination(0);
	if (!source && !port->destination)
		return NO_DEVICE;
	if ((source && (port->MIDIInputPortCreate(port->client, CFSTR("Input"), take, port, &port->input) ||
			port->MIDIPortConnectSource(port->input, source, NULL))) ||
		(port->destination && port->MIDIOutputPortCreate(port->client, CFSTR("Output"), &port->output))) {
		close_port(port);
		return NO_CONNECTION;
	}
	*directions = (source ? IIGS_MIDI_IN : 0u) | (port->destination ? IIGS_MIDI_OUT : 0u);
	return 0;
}

static unsigned receive(void *context, uint8_t *bytes, unsigned capacity, uint16_t *error)
{
	struct port *port = context;
	unsigned count = 0;
	pthread_mutex_lock(&port->lock);
	for (; count < capacity && port->used; ++count, --port->used) {
		bytes[count] = port->bytes[port->head];
		port->head = (port->head + 1) % INPUT_SIZE;
	}
	*error = port->overrun ? OVERRUN : 0;
	port->overrun = false;
	pthread_mutex_unlock(&port->lock);
	return count;
}

static bool send(void *context, const uint8_t *bytes, unsigned count)
{
	struct port *port = context;
	if (!port->output)
		return false;
	for (unsigned part; count; bytes += part, count -= part) {
		MIDIPacketList list;
		part = count < PACKET ? count : PACKET;
		MIDIPacket *packet = port->MIDIPacketListInit(&list);
		packet = port->MIDIPacketListAdd(&list, sizeof(list), packet, 0, part, bytes);
		if (!packet || port->MIDISend(port->output, port->destination, &list))
			return false;
	}
	return true;
}

bool iigs_midi_port_create(struct iigs_midi_port *result)
{
	struct port *port = calloc(1, sizeof(*port));
	if (!port)
		return false;
	if (pthread_mutex_init(&port->lock, NULL)) {
		free(port);
		return false;
	}
	*result = (struct iigs_midi_port){.context = port, .open = open_port, .close = close_port, .send = send, .receive = receive};
	return true;
}

void iigs_midi_port_destroy(struct iigs_midi_port *result)
{
	struct port *port = result->context;
	if (port) {
		close_port(port);
		if (port->client)
			port->MIDIClientDispose(port->client);
		if (port->library)
			dlclose(port->library);
		pthread_mutex_destroy(&port->lock);
		free(port);
	}
	*result = (struct iigs_midi_port){0};
}
