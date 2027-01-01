/*
 This file is part of Darling.

 Made by Lê Đình Quốc Hưng @bobbyshop-vui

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

// The I/O of one context: the client renders into shared memory, and this plays it, or hands recorded sound to it, with the
// I/O procedures of this system's CoreAudio. Rings of samples in between let both sides work with their own buffer size.
#include "coreaudiod.h"
#include <mach/mach_time.h>
#include <mach/semaphore.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum {
	kBlockSize = 0x4000,      // the parts of the shared memory start at multiples of this
	kMaxCycleFrames = 4096,   // the buffers have room for this many, as the client may change the size while it runs
	kRingFrames = 32768,      // a power of two
	kFirstDeviceFrames = 1024,// assumed until the device's first call tells
};

// The first block of the shared memory. The client has its own counters after the time stamps
typedef struct {
	UInt32 reserved1[6];
	UInt32 frames;
	UInt32 reserved2[17];
	AudioTimeStamp now;
	AudioTimeStamp input;
	AudioTimeStamp output;
	UInt32 clientCounters[4];
} SharedHeader;

// Samples on their way between the client's cycles and the device's calls: one thread writes, another one reads
typedef struct {
	float* samples;
	unsigned channels;
	uint64_t written;
	uint64_t read;
} Ring;

typedef struct {
	Ring ring;
	float* shared;
	int isUsed;
} Stream;

// What one device does for an engine
typedef struct {
	Engine* engine;
	AudioObjectID device;
	AudioDeviceIOProcID proc;
	Stream outputs[kMaxStreams];
	Stream inputs[kMaxStreams];
	unsigned outputCount;
	unsigned inputCount;
	bool isRunning;
} Part;

struct Engine {
	Object* context;
	Part parts[kMaxSubDevices];
	unsigned partCount;
	unsigned outputCount;
	unsigned inputCount;

	mach_port_t wake;
	mach_port_t done;
	semaphore_t tick;
	pthread_t thread;
	bool hasThread;
	int stopping;

	vm_address_t memory;
	memory_object_size_t size;
	mach_port_t entry;
	SharedHeader* header;

	double rate;
	double ticksPerFrame;
	UInt32 deviceFrames;
	uint64_t position;
};

// How many frames a ring has for its reader; Example (#bybylang): fn ring_fill(r) { r.written - r.read }
static uint64_t ring_fill(const Ring* ring)
{
	return __atomic_load_n(&ring->written, __ATOMIC_ACQUIRE) - __atomic_load_n(&ring->read, __ATOMIC_ACQUIRE);
}

// Copies frames in or out of a ring, in two pieces where it starts over; Example (#bybylang): fn ring_copy(r, at, buffer, n, write) { for i in 0..n { write ? r[(at + i) % SIZE] = buffer[i] : buffer[i] = r[(at + i) % SIZE] } }
static void ring_copy(const Ring* ring, uint64_t at, float* buffer, UInt32 frames, bool write)
{
	while (frames) {
		UInt32 start = at & (kRingFrames - 1);
		UInt32 count = frames < kRingFrames - start ? frames : kRingFrames - start;
		float* place = ring->samples + (size_t)start * ring->channels;
		size_t size = (size_t)count * ring->channels * sizeof(float);
		memcpy(write ? place : buffer, write ? buffer : place, size);
		buffer += (size_t)count * ring->channels;
		at += count;
		frames -= count;
	}
}

// Adds frames to a ring and drops those that it has no room for; Example (#bybylang): fn ring_write(r, buffer, n) { n = min(n, SIZE - fill(r)); copy(buffer -> r); r.written += n }
static void ring_write(Ring* ring, const float* buffer, UInt32 frames)
{
	uint64_t room = kRingFrames - ring_fill(ring);
	if (frames > room)
		frames = (UInt32)room;
	ring_copy(ring, ring->written, (float*)buffer, frames, true);
	__atomic_store_n(&ring->written, ring->written + frames, __ATOMIC_RELEASE);
}

// Takes frames from a ring, with silence for those that it does not have; Example (#bybylang): fn ring_read(r, buffer, n) { k = min(n, fill(r)); copy(r -> buffer, k); buffer[k..n] = 0; r.read += k }
static void ring_read(Ring* ring, float* buffer, UInt32 frames)
{
	uint64_t fill = ring_fill(ring);
	UInt32 count = frames < fill ? frames : (UInt32)fill;
	ring_copy(ring, ring->read, buffer, count, false);
	memset(buffer + (size_t)count * ring->channels, 0, (size_t)(frames - count) * ring->channels * sizeof(float));
	__atomic_store_n(&ring->read, ring->read + count, __ATOMIC_RELEASE);
}

// The I/O procedure of a device: plays from the rings and records into them; Example (#bybylang): fn device_io(in, out) { for b in out { ring_read(part.outputs[b], b) }; for b in in { ring_write(part.inputs[b], b) }; signal(tick) }
static OSStatus device_io(AudioObjectID device, const AudioTimeStamp* now, const AudioBufferList* input, const AudioTimeStamp* inputTime,
	AudioBufferList* output, const AudioTimeStamp* outputTime, void* context)
{
	Part* part = context;

	for (UInt32 i = 0; output && i < output->mNumberBuffers; i++) {
		AudioBuffer* buffer = &output->mBuffers[i];
		if (i >= part->outputCount || buffer->mNumberChannels != part->outputs[i].ring.channels) {
			memset(buffer->mData, 0, buffer->mDataByteSize);
			continue;
		}
		UInt32 frames = buffer->mDataByteSize / (buffer->mNumberChannels * sizeof(float));
		ring_read(&part->outputs[i].ring, buffer->mData, frames);
		__atomic_store_n(&part->engine->deviceFrames, frames, __ATOMIC_RELAXED);
	}
	for (UInt32 i = 0; input && i < input->mNumberBuffers; i++) {
		const AudioBuffer* buffer = &input->mBuffers[i];
		if (i < part->inputCount && buffer->mNumberChannels == part->inputs[i].ring.channels)
			ring_write(&part->inputs[i].ring, buffer->mData, buffer->mDataByteSize / (buffer->mNumberChannels * sizeof(float)));
	}
	semaphore_signal(part->engine->tick);
	return kAudioHardwareNoError;
}

// The ring that sets the pace: of an output that runs, or else of an input; Example (#bybylang): fn pace(e) { first(s in e.outputs if s.used) ?? first(s in e.inputs if s.used) }
static const Ring* pace_ring(const Engine* engine, bool* isOutput)
{
	for (int input = 0; input < 2; input++) {
		for (unsigned i = 0; i < engine->partCount; i++) {
			const Part* part = &engine->parts[i];
			const Stream* streams = input ? part->inputs : part->outputs;
			for (unsigned k = 0; k < (input ? part->inputCount : part->outputCount); k++) {
				if (__atomic_load_n(&streams[k].isUsed, __ATOMIC_RELAXED)) {
					*isOutput = !input;
					return &streams[k].ring;
				}
			}
		}
	}
	return NULL;
}

// Whether it is time for another cycle: little is left to play, or enough is recorded; Example (#bybylang): fn is_due(e) { e.outputs ? fill < device_frames + frames : fill >= frames }
static bool is_due(const Engine* engine, UInt32 frames)
{
	bool isOutput;
	const Ring* ring = pace_ring(engine, &isOutput);
	if (!ring)
		return false;
	uint64_t fill = ring_fill(ring);
	if (isOutput)
		return fill < __atomic_load_n(&engine->deviceFrames, __ATOMIC_RELAXED) + frames;
	return fill >= frames;
}

// Fills in a time stamp; Example (#bybylang): fn stamp(t, sample, host) { t = TimeStamp(sample, host, 1.0, VALID) }
static void set_stamp(AudioTimeStamp* stamp, double sample, uint64_t host)
{
	memset(stamp, 0, sizeof(*stamp));
	stamp->mSampleTime = sample;
	stamp->mHostTime = host;
	stamp->mRateScalar = 1.0;
	stamp->mFlags = kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid | kAudioTimeStampRateScalarValid;
}

// Calls a function for each stream of a direction; Example (#bybylang): for p in e.parts { for s in p.outputs { ... } }
#define FOR_EACH_STREAM(engine, direction, stream) \
	for (Part* part_ = (engine)->parts; part_ < (engine)->parts + (engine)->partCount; part_++) \
		for (Stream* stream = part_->direction##s; stream < part_->direction##s + part_->direction##Count; stream++)

// Waits for the client's message, however long it takes, until the engine has to stop; Example (#bybylang): fn wait_for_client(e) { while not e.stopping { if receive(e.done, 100ms) { return true } }; false }
static bool wait_for_client(Engine* engine)
{
	while (!__atomic_load_n(&engine->stopping, __ATOMIC_ACQUIRE)) {
		struct {
			mach_msg_header_t header;
			unsigned char rest[256];
		} done;
		mach_msg_return_t result = mach_msg(&done.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(done), engine->done, 100, MACH_PORT_NULL);
		if (result == MACH_MSG_SUCCESS) {
			mach_msg_destroy(&done.header);
			return true;
		}
		if (result != MACH_RCV_TIMED_OUT)
			break;
	}
	return false;
}

// Lets the client's I/O thread handle one buffer; Example (#bybylang): fn run_cycle(e, n, id) { inputs -> shared; stamps; send(e.wake, id); receive(e.done); shared -> outputs }
static bool run_cycle(Engine* engine, UInt32 frames, mach_msg_id_t cycle)
{
	SharedHeader* header = engine->header;
	uint64_t host = mach_absolute_time();
	bool isOutput;
	const Ring* pace = pace_ring(engine, &isOutput);
	if (!pace)
		return false;
	uint64_t fill = ring_fill(pace);
	UInt32 deviceFrames = __atomic_load_n(&engine->deviceFrames, __ATOMIC_RELAXED);

	FOR_EACH_STREAM(engine, input, stream)
		ring_read(&stream->ring, stream->shared, frames);
	FOR_EACH_STREAM(engine, output, stream)
		memset(stream->shared, 0, (size_t)frames * stream->ring.channels * sizeof(float));

	// what is played now was made a while ago, what is made now is played when the ring and the device are through; Example (#bybylang): now = position - fill; out = host + (fill + device_frames) * ticks
	header->frames = frames;
	if (isOutput) {
		double now = (double)engine->position - (double)fill;
		set_stamp(&header->now, now, host);
		set_stamp(&header->input, now - frames, host - (uint64_t)(frames * engine->ticksPerFrame));
		set_stamp(&header->output, (double)engine->position, host + (uint64_t)((fill + deviceFrames) * engine->ticksPerFrame));
	} else {
		set_stamp(&header->now, (double)(engine->position + fill), host);
		set_stamp(&header->input, (double)engine->position, host - (uint64_t)(fill * engine->ticksPerFrame));
		set_stamp(&header->output, (double)(engine->position + fill + frames), host + (uint64_t)(frames * engine->ticksPerFrame));
	}
	engine->position += frames;
	__sync_synchronize();

	mach_msg_header_t wake = { .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .msgh_size = sizeof(wake),
		.msgh_remote_port = engine->wake, .msgh_id = cycle };
	mach_msg_return_t sent = mach_msg(&wake, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(wake), 0, MACH_PORT_NULL, 100, MACH_PORT_NULL);
	if (sent) {
		// a send that timed out hands the copied right back
		if (sent == MACH_SEND_TIMED_OUT)
			mach_msg_destroy(&wake);
		return false;
	}

	if (!wait_for_client(engine))
		return false;
	FOR_EACH_STREAM(engine, output, stream) {
		if (stream->isUsed)
			ring_write(&stream->ring, stream->shared, frames);
	}
	return true;
}

// The thread of an engine; Example (#bybylang): fn engine_thread(e) { while not e.stopping { wait(e.tick); while is_due(e) { run_cycle(e) } } }
static void* engine_thread(void* context)
{
	Engine* engine = context;
	mach_msg_id_t cycle = 1;

	// the first message says that the client's thread is ready; Example (#bybylang): receive(e.done)
	if (!wait_for_client(engine))
		return NULL;
	while (!__atomic_load_n(&engine->stopping, __ATOMIC_ACQUIRE)) {
		UInt32 frames = engine->context->frames;
		while (!__atomic_load_n(&engine->stopping, __ATOMIC_ACQUIRE) && is_due(engine, frames))
			if (!run_cycle(engine, frames, cycle++))
				break; // nothing was taken off the ring: try again at the next tick
		mach_timespec_t timeout = { .tv_sec = 0, .tv_nsec = 100000000 };
		semaphore_timedwait(engine->tick, timeout);
	}
	return NULL;
}

// Rounds up to a whole block; Example (#bybylang): fn blocks(size) { (size + BLOCK - 1) / BLOCK * BLOCK }
static vm_size_t round_block(vm_size_t size)
{
	return (size + kBlockSize - 1) & ~(vm_size_t)(kBlockSize - 1);
}

// Gives up everything that an engine has; Example (#bybylang): fn destroy(e) { join(e.thread); stop(e.parts); free(e.rings, e.ports, e.memory) }
static void engine_destroy(Engine* engine)
{
	__atomic_store_n(&engine->stopping, 1, __ATOMIC_RELEASE);
	if (engine->hasThread) {
		semaphore_signal(engine->tick);
		pthread_join(engine->thread, NULL);
	}
	for (unsigned i = 0; i < engine->partCount; i++) {
		Part* part = &engine->parts[i];
		if (!part->proc)
			continue;
		if (part->isRunning)
			AudioDeviceStop(part->device, part->proc);
		AudioDeviceDestroyIOProcID(part->device, part->proc);
	}
	FOR_EACH_STREAM(engine, output, stream)
		free(stream->ring.samples);
	FOR_EACH_STREAM(engine, input, stream)
		free(stream->ring.samples);
	if (engine->tick)
		semaphore_destroy(mach_task_self(), engine->tick);
	if (engine->wake)
		mach_port_deallocate(mach_task_self(), engine->wake);
	if (engine->done)
		mach_port_mod_refs(mach_task_self(), engine->done, MACH_PORT_RIGHT_RECEIVE, -1);
	if (engine->entry)
		mach_port_deallocate(mach_task_self(), engine->entry);
	if (engine->memory)
		vm_deallocate(mach_task_self(), engine->memory, engine->size);
	free(engine);
}

// Gets the streams of a device and their rings ready; only 32-bit float, which the virtual formats have; Example (#bybylang): fn add_streams(e, p, scope) { for s in streams(p.device, scope) { f = format(s); f.is_float32 and f.rate == e.rate ? p.push(Ring(f.channels)) : fail } }
static OSStatus add_streams(Engine* engine, Part* part, AudioObjectPropertyScope scope)
{
	AudioObjectPropertyAddress list = { kAudioDevicePropertyStreams, scope, 0 };
	AudioObjectPropertyAddress format = { kAudioStreamPropertyVirtualFormat, kAudioObjectPropertyScopeGlobal, 0 };
	bool isOutput = scope == kAudioObjectPropertyScopeOutput;
	AudioObjectID streams[kMaxStreams];
	UInt32 size = sizeof(streams);

	OSStatus status = AudioObjectGetPropertyData(part->device, &list, 0, NULL, &size, streams);
	if (status)
		return status;
	for (UInt32 i = 0; i < size / sizeof(streams[0]); i++) {
		AudioStreamBasicDescription description;
		UInt32 descriptionSize = sizeof(description);
		status = AudioObjectGetPropertyData(streams[i], &format, 0, NULL, &descriptionSize, &description);
		if (status)
			return status;
		if (description.mFormatID != kAudioFormatLinearPCM || !(description.mFormatFlags & kAudioFormatFlagIsFloat)
			|| description.mBitsPerChannel != 32 || !description.mChannelsPerFrame
			|| description.mBytesPerFrame != description.mChannelsPerFrame * sizeof(float))
			return kAudioDeviceUnsupportedFormatError;
		if (!engine->rate)
			engine->rate = description.mSampleRate;
		if (description.mSampleRate != engine->rate)
			return kAudioDeviceUnsupportedFormatError;

		Stream* stream = isOutput ? &part->outputs[part->outputCount] : &part->inputs[part->inputCount];
		stream->ring.channels = description.mChannelsPerFrame;
		stream->ring.samples = calloc((size_t)kRingFrames * description.mChannelsPerFrame, sizeof(float));
		if (!stream->ring.samples)
			return kAudioHardwareUnspecifiedError;
		if (isOutput) {
			part->outputCount++;
			engine->outputCount++;
		} else {
			part->inputCount++;
			engine->inputCount++;
		}
	}
	return kAudioHardwareNoError;
}

// Lays out the shared memory: the header, the table of streams, then one buffer per stream; Example (#bybylang): fn share(e) { [header][out_count, out_sizes.., in_count, in_sizes..][out buffers..][in buffers..] }
static OSStatus share_memory(Engine* engine)
{
	vm_size_t tableSize = round_block((2 + engine->outputCount + engine->inputCount) * sizeof(UInt32));
	vm_size_t size = kBlockSize + tableSize;

	FOR_EACH_STREAM(engine, output, stream)
		size += round_block((vm_size_t)kMaxCycleFrames * stream->ring.channels * sizeof(float));
	FOR_EACH_STREAM(engine, input, stream)
		size += round_block((vm_size_t)kMaxCycleFrames * stream->ring.channels * sizeof(float));
	if (vm_allocate(mach_task_self(), &engine->memory, size, VM_FLAGS_ANYWHERE))
		return kAudioHardwareUnspecifiedError;
	engine->size = size;
	engine->header = (SharedHeader*)engine->memory;

	UInt32* table = (UInt32*)(engine->memory + kBlockSize);
	vm_address_t buffer = engine->memory + kBlockSize + tableSize;
	*table++ = engine->outputCount;
	FOR_EACH_STREAM(engine, output, stream) {
		*table = kMaxCycleFrames * stream->ring.channels * sizeof(float);
		stream->shared = (float*)buffer;
		buffer += round_block(*table++);
	}
	*table++ = engine->inputCount;
	FOR_EACH_STREAM(engine, input, stream) {
		*table = kMaxCycleFrames * stream->ring.channels * sizeof(float);
		stream->shared = (float*)buffer;
		buffer += round_block(*table++);
	}
	if (mach_make_memory_entry_64(mach_task_self(), &engine->size, engine->memory, VM_PROT_READ | VM_PROT_WRITE, &engine->entry, MACH_PORT_NULL))
		return kAudioHardwareUnspecifiedError;
	return kAudioHardwareNoError;
}

// The client's flags for the streams of a scope, one word each; without them all are used; Example (#bybylang): fn usage(o, scope) { o.own[(USAGE, scope)] ?? all(1) }
static const OwnProperty* usage_of(const Object* context, AudioObjectPropertyScope scope)
{
	for (unsigned i = 0; i < context->ownCount; i++) {
		const OwnProperty* own = &context->own[i];
		if (own->address.mSelector == kIOContextStreamUsage && own->address.mScope == scope)
			return own;
	}
	return NULL;
}

// Runs the devices that have a stream in use and stops the others, so that no microphone is open for nothing; Example (#bybylang): fn update_usage(e) { for p in e.parts { any(s.used for s in p.streams) ? start(p) : stop(p) } }
static OSStatus update_usage(Engine* engine)
{
	const OwnProperty* outputUsage = usage_of(engine->context, kAudioObjectPropertyScopeOutput);
	const OwnProperty* inputUsage = usage_of(engine->context, kAudioObjectPropertyScopeInput);
	unsigned output = 0, input = 0;
	UInt32 flag;

	// takes the flag at an index, 1 if the client gave none; Example (#bybylang): fn flag(usage, i) { usage[i] ?? 1 }
#define FLAG(usage, index) ((usage) && ((index) + 1) * sizeof(flag) <= (usage)->size \
	? (memcpy(&flag, (usage)->data + (index) * sizeof(flag), sizeof(flag)), flag != 0) : 1)
	for (unsigned i = 0; i < engine->partCount; i++) {
		Part* part = &engine->parts[i];
		bool isWanted = false;
		for (unsigned k = 0; k < part->outputCount; k++, output++) {
			part->outputs[k].isUsed = FLAG(outputUsage, output);
			isWanted |= part->outputs[k].isUsed;
		}
		for (unsigned k = 0; k < part->inputCount; k++, input++) {
			part->inputs[k].isUsed = FLAG(inputUsage, input);
			isWanted |= part->inputs[k].isUsed;
		}
		if (isWanted && !part->isRunning) {
			OSStatus status = AudioDeviceStart(part->device, part->proc);
			if (status)
				return status;
		} else if (!isWanted && part->isRunning) {
			AudioDeviceStop(part->device, part->proc);
		}
		part->isRunning = isWanted;
	}
#undef FLAG
	return kAudioHardwareNoError;
}

// Tells a running engine that the client uses other streams now; Example (#bybylang): fn engine_usage_changed(o) { o.engine ? update_usage(o.engine) : OK }
OSStatus engine_usage_changed(Object* context)
{
	return context->engine ? update_usage(context->engine) : kAudioHardwareNoError;
}

// Starts the I/O of a context; it takes over the port that wakes the client's I/O thread if this works; Example (#bybylang): fn engine_start(o, wake) { e = Engine(o); for d in devices(o.owner) { e.add(d) }; share(e); start(e.parts); spawn engine_thread(e); (e.done, e.entry, e.size) }
OSStatus engine_start(Object* context, mach_port_t wake, EngineStart* start)
{
	engine_stop(context);
	Engine* engine = calloc(1, sizeof(*engine));
	if (!engine)
		return kAudioHardwareUnspecifiedError;
	engine->context = context;
	engine->deviceFrames = kFirstDeviceFrames;

	// an aggregate plays on all its devices; Example (#bybylang): devices = a ? a.devices : [o.owner]
	Object* aggregate = object_find(context->owner);
	engine->partCount = aggregate ? aggregate->deviceCount : 1;
	OSStatus status = engine->partCount ? kAudioHardwareNoError : kAudioHardwareBadDeviceError;
	for (unsigned i = 0; i < engine->partCount && !status; i++) {
		Part* part = &engine->parts[i];
		part->engine = engine;
		part->device = aggregate ? aggregate->devices[i] : context->owner;
		status = add_streams(engine, part, kAudioObjectPropertyScopeOutput);
		if (!status)
			status = add_streams(engine, part, kAudioObjectPropertyScopeInput);
	}
	if (!status && !engine->outputCount && !engine->inputCount)
		status = kAudioHardwareBadDeviceError;
	if (!status)
		status = share_memory(engine);

	mach_timebase_info_data_t timebase;
	mach_timebase_info(&timebase);
	if (!status)
		engine->ticksPerFrame = 1e9 * timebase.denom / timebase.numer / engine->rate;
	if (!status && (semaphore_create(mach_task_self(), &engine->tick, SYNC_POLICY_FIFO, 0)
			|| mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &engine->done)))
		status = kAudioHardwareUnspecifiedError;

	for (unsigned i = 0; i < engine->partCount && !status; i++) {
		Part* part = &engine->parts[i];
		status = AudioDeviceCreateIOProcID(part->device, device_io, part, &part->proc);
	}
	if (!status)
		status = update_usage(engine);
	if (!status) {
		engine->wake = wake;
		engine->hasThread = !pthread_create(&engine->thread, NULL, engine_thread, engine);
		if (!engine->hasThread) {
			engine->wake = MACH_PORT_NULL;
			status = kAudioHardwareUnspecifiedError;
		}
	}
	if (status) {
		engine_destroy(engine);
		return status;
	}
	context->engine = engine;
	start->done = engine->done;
	start->memory = engine->entry;
	start->size = (UInt32)engine->size;
	return kAudioHardwareNoError;
}

// Stops the I/O of a context; Example (#bybylang): fn engine_stop(o) { destroy(o.engine); o.engine = nil }
void engine_stop(Object* context)
{
	if (context->engine)
		engine_destroy(context->engine);
	context->engine = NULL;
}
