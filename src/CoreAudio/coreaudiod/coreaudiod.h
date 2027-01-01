/*
 This file is part of Darling.

 Copyright (C) 2027 Lê Đình Quốc Hưng (@bobbyshop-vui)

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// coreaudiod: the audio service that the CoreAudio of a simulator runtime talks to. See PROTOCOL.md.
#ifndef COREAUDIOD_H
#define COREAUDIOD_H

#include <CoreFoundation/CoreFoundation.h>
#include <CoreAudio/CoreAudio.h>
#include <mach/mach.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

// Public constants of AudioHardware.h that Darling's header does not have yet
enum {
	kAggregateDeviceClass = 'aagg',
	kSubDeviceClass = 'asub',
	kAggregateFullSubDeviceList = 'grup',
	kAggregateActiveSubDeviceList = 'agrp',
	kAggregateComposition = 'acom',
	kAggregateMainSubDevice = 'amst',
};

// Names of this protocol: the class of an I/O context, its list of streams for a scope, and which of them are used
enum {
	kIOContextClass = 'ioct',
	kIOContextDescription = 'ioct',
	kIOContextStreams = 'grid',
	kIOContextStreamUsage = 'guse',
};

enum { kMaxSubDevices = 8, kMaxStreams = 16, kMaxOwnProperties = 8, kMaxReplyData = 65536 };

typedef enum { kObjectAggregate = 1, kObjectSubDevice, kObjectIOContext } ObjectKind;

// A value that a client has set on an aggregate device or an I/O context itself
typedef struct {
	AudioObjectPropertyAddress address;
	UInt32 size;
	unsigned char data[512];
} OwnProperty;

typedef struct Engine Engine;

// From xnu's sys/work_interval.h
typedef struct work_interval* work_interval_t;
int work_interval_create(work_interval_t* interval, uint32_t flags);
int work_interval_copy_port(work_interval_t interval, mach_port_t* port);
int work_interval_destroy(work_interval_t interval);

// An object that exists only in this service; all others are objects of this system's CoreAudio
typedef struct Object {
	struct Object* next;
	AudioObjectID id;
	ObjectKind kind;
	AudioObjectID owner;
	pid_t client;
	CFDictionaryRef description;

	// aggregates have several devices, a sub-device has the one it stands for
	AudioObjectID devices[kMaxSubDevices];
	unsigned deviceCount;
	OwnProperty own[kMaxOwnProperties];
	unsigned ownCount;

	// I/O contexts
	UInt32 frames;
	Engine* engine;
	work_interval_t interval;
} Object;

// One element of the list of streams of an I/O context
typedef struct {
	AudioObjectID stream;
	UInt32 reserved[3];
	AudioStreamBasicDescription format;
} ContextStream;

// How the value of a property can go in a message
typedef enum {
	kValuePlain,   // the bytes mean the same in every process
	kValueString,  // a CFString
	kValueList,    // a CFArray or a CFDictionary
	kValuePointer, // the value or its qualifier has a pointer, which means nothing in another process
} ValueKind;

// objects.c
ValueKind property_value_kind(AudioObjectPropertySelector selector);
Object* object_find(AudioObjectID id);
Object* object_add(ObjectKind kind, AudioObjectID owner, pid_t client, CFDictionaryRef description);
void object_remove(Object* object);
void objects_remove_of_client(pid_t client);
Object* aggregate_create(CFDictionaryRef description, pid_t client);
bool property_exists(pid_t client, AudioObjectID id, const AudioObjectPropertyAddress* address);
OSStatus property_settable(pid_t client, AudioObjectID id, const AudioObjectPropertyAddress* address, bool* settable);
OSStatus property_get(pid_t client, AudioObjectID id, const AudioObjectPropertyAddress* address, UInt32 qualifierSize,
	const void* qualifier, UInt32* size, void* data);
OSStatus property_set(pid_t client, AudioObjectID id, const AudioObjectPropertyAddress* address, UInt32 qualifierSize,
	const void* qualifier, UInt32 size, const void* data);

// engine.c
typedef struct {
	mach_port_t done;   // the client's messages at the end of each cycle go here
	mach_port_t memory; // the memory entry of the shared buffers
	UInt32 size;
} EngineStart;

OSStatus engine_start(Object* context, mach_port_t wake, EngineStart* start);
void engine_stop(Object* context);
OSStatus engine_usage_changed(Object* context);

// main.c
void debug(const char* format, ...) __attribute__((format(printf, 1, 2)));

#endif
