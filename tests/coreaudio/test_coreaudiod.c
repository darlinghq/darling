// Made by Lê Đình Quốc Hưng @bobbyshop-vui
//
// Talks to coreaudiod like the CoreAudio of a simulator runtime does (src/CoreAudio/coreaudiod/PROTOCOL.md): objects and
// their properties, an aggregate device, and the I/O of a context. It plays silence on the default device.
// Build: guest-cc.sh -o test_coreaudiod tests/coreaudio/test_coreaudiod.c -framework CoreAudio -framework CoreFoundation
#include "hal_test.h"
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <servers/bootstrap.h>
#include <signal.h>
#include <spawn.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

#pragma pack(push, 4)
typedef struct {
	mach_msg_header_t header;
	union {
		unsigned char bytes[512];
		UInt32 words[128];
		struct { NDR_record_t ndr; UInt32 words[32]; } simple;
		struct { UInt32 count; mach_msg_ool_descriptor_t memory; NDR_record_t ndr; UInt32 words[16]; } memory;
		struct { UInt32 count; mach_msg_port_descriptor_t port; NDR_record_t ndr; UInt32 words[16]; } port;
		struct { UInt32 count; mach_msg_port_descriptor_t port; mach_msg_ool_descriptor_t memory; NDR_record_t ndr; UInt32 words[6]; } open;
		struct { UInt32 count; mach_msg_port_descriptor_t ports[2]; NDR_record_t ndr; UInt32 words[2]; } start;
	} u;
} Message;
#pragma pack(pop)

static mach_port_t service, replyPort;

// Sends a request with "size" bytes after the header and receives its reply; Example (#bybylang): fn call(m, id, size) { send(service, m); m = receive(reply_port); m.id == id + 100 }
static kern_return_t Call(Message* m, mach_msg_id_t id, size_t size, bool isComplex)
{
	m->header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE) | (isComplex ? MACH_MSGH_BITS_COMPLEX : 0);
	m->header.msgh_size = (mach_msg_size_t)(sizeof(m->header) + size);
	m->header.msgh_remote_port = service;
	m->header.msgh_local_port = replyPort;
	m->header.msgh_id = id;
	kern_return_t result = mach_msg(&m->header, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, m->header.msgh_size, sizeof(*m), replyPort, 10000, MACH_PORT_NULL);
	if (!result && m->header.msgh_id != id + 100)
		result = -1;
	return result;
}

// Asks a request about a property without memory; Example (#bybylang): fn property(id, object, selector, scope) { call(Message(object, selector, scope, 0), id) }
static kern_return_t Property(Message* m, mach_msg_id_t id, AudioObjectID object, UInt32 selector, UInt32 scope)
{
	m->u.simple.ndr = NDR_record;
	m->u.simple.words[0] = object;
	m->u.simple.words[1] = selector;
	m->u.simple.words[2] = scope;
	m->u.simple.words[3] = 0;
	return Call(m, id, sizeof(NDR_record_t) + 16, false);
}

// Sends memory in a request, with words after it; Example (#bybylang): fn with_memory(id, data, words) { call(Message([Memory(data)], words), id) }
static kern_return_t WithMemory(Message* m, mach_msg_id_t id, const void* data, UInt32 size, const UInt32* words, unsigned count)
{
	m->u.memory.count = 1;
	m->u.memory.memory = (mach_msg_ool_descriptor_t){ .address = (void*)data, .size = size, .copy = MACH_MSG_VIRTUAL_COPY, .type = MACH_MSG_OOL_DESCRIPTOR };
	m->u.memory.ndr = NDR_record;
	memcpy(m->u.memory.words, words, count * sizeof(*words));
	return Call(m, id, sizeof(UInt32) + sizeof(mach_msg_ool_descriptor_t) + sizeof(NDR_record_t) + count * sizeof(*words), true);
}

// The result of a reply without descriptors; Example (#bybylang): fn code(m) { m.words[0] }
static SInt32 Code(const Message* m)
{
	return m->header.msgh_bits & MACH_MSGH_BITS_COMPLEX ? 0 : (SInt32)m->u.simple.words[0];
}

// Whether the device list that this client gets has an ID; Example (#bybylang): fn lists(id) { id in property(GET_WORDS, 1, DEVICES) }
static bool Lists(AudioObjectID id)
{
	Message m;
	if (Property(&m, 1010019, 1, 'dev#', kGlobal) || !(m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX))
		return false;
	const AudioObjectID* ids = m.u.memory.memory.address;
	for (UInt32 i = 0; i < m.u.memory.words[0]; i++) {
		if (ids[i] == id)
			return true;
	}
	return false;
}

// Makes an aggregate of one device and returns its ID, 0 if this fails; Example (#bybylang): fn aggregate(uid, private) { with_memory(CREATE, xml({ uid, private, subdevices: [{ uid }] })).words[1] }
static AudioObjectID MakeAggregate(const char* deviceUID, int isPrivate)
{
	char text[2048];
	int size = snprintf(text, sizeof(text), "<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict><key>uid</key><string>darling-test-%d</string>"
		"<key>name</key><string>Darling Test</string><key>master</key><string>%s</string><key>private</key><integer>%d</integer>"
		"<key>subdevices</key><array><dict><key>uid</key><string>%s</string></dict></array></dict></plist>", isPrivate, deviceUID, isPrivate, deviceUID);
	Message m;
	UInt32 length = size;
	if (WithMemory(&m, 1010005, text, size, &length, 1) || Code(&m))
		return 0;
	return m.u.simple.words[1];
}

// Destroys an aggregate; Example (#bybylang): fn destroy(id) { send(service, Message(id), DESTROY) }
static void Destroy(AudioObjectID id)
{
	Message m;
	m.header = (mach_msg_header_t){ .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .msgh_size = sizeof(m.header) + sizeof(NDR_record_t) + sizeof(UInt32),
		.msgh_remote_port = service, .msgh_id = 1010006 };
	m.u.simple.ndr = NDR_record;
	m.u.simple.words[0] = id;
	mach_msg(&m.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, m.header.msgh_size, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
}

// Opens the service as a client; Example (#bybylang): fn open() { service = look_up(NAME); call(Message([Port(mine), Memory(name)]), OPEN) }
static SInt32 Open(void)
{
	static const UniChar name[] = { 't', 'e', 's', 't' };
	mach_port_t port;
	Message m;

	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &replyPort);
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
	kern_return_t result = bootstrap_look_up(bootstrap_port, "com.apple.audio.audiohald", &service);
	if (result)
		return result;
	m.u.open.count = 2;
	m.u.open.port = (mach_msg_port_descriptor_t){ .name = port, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	m.u.open.memory = (mach_msg_ool_descriptor_t){ .address = (void*)name, .size = sizeof(name), .copy = MACH_MSG_VIRTUAL_COPY, .type = MACH_MSG_OOL_DESCRIPTOR };
	m.u.open.ndr = NDR_record;
	memcpy(m.u.open.words, (UInt32[]){ 9, 0, 4, 0, 0, 4 }, sizeof(m.u.open.words));
	result = Call(&m, 1010071, sizeof(m.u.open), true);
	return result ? result : Code(&m);
}

// Plays silence for some cycles like a client's I/O thread; Example (#bybylang): fn test_io(context) { (done, memory) = start(context, wake); send(done); for i in 0..n { receive(wake); buffer = 0; send(done) }; stop(context) }
static void TestIO(AudioObjectID context, UInt32 channels)
{
	enum { kCycles = 100 };
	mach_port_t wake;
	Message m;

	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &wake);
	m.u.port.count = 1;
	m.u.port.port = (mach_msg_port_descriptor_t){ .name = wake, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	m.u.port.ndr = NDR_record;
	m.u.port.words[0] = context;
	kern_return_t result = Call(&m, 1010063, sizeof(UInt32) + sizeof(mach_msg_port_descriptor_t) + sizeof(NDR_record_t) + sizeof(UInt32), true);
	bool isStarted = !result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX) && m.u.start.count == 2;
	CHECK(isStarted, "result %x code %d", result, (int)Code(&m));
	if (!isStarted)
		return;
	mach_port_t done = m.u.start.ports[0].name;
	UInt32 size = m.u.start.words[0];
	vm_address_t memory = 0;
	result = vm_map(mach_task_self(), &memory, size, 0, VM_FLAGS_ANYWHERE, m.u.start.ports[1].name, 0, false, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE);
	CHECK(!result, "vm_map %x", result);
	if (result)
		return;

	// the table: outputs with their sizes, then inputs; Example (#bybylang): table = memory[0x4000..]
	const UInt32* table = (const UInt32*)(memory + 0x4000);
	CHECK(table[0] == 1, "%u outputs", table[0]);
	CHECK(table[1] >= 512 * channels * sizeof(float), "%u bytes", table[1]);
	CHECK(table[2] == 0, "%u inputs", table[2]);

	double expected = 0;
	unsigned wrong = 0, received = 0;
	uint64_t begin = 0;
	for (int i = -1; i < kCycles; i++) {
		// the first message says that this thread is ready; Example (#bybylang): send(done)
		mach_msg_header_t answer = { .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .msgh_size = sizeof(answer), .msgh_remote_port = done };
		if (i >= 0) {
			struct { mach_msg_header_t header; mach_msg_max_trailer_t trailer; } woken;
			if (mach_msg(&woken.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(woken), wake, 2000, MACH_PORT_NULL))
				break;
			received++;
			UInt32 frames = ((const UInt32*)memory)[6];
			const AudioTimeStamp* now = (const void*)(memory + 0x60);
			const AudioTimeStamp* output = (const void*)(memory + 0xe0);
			wrong += frames != 512 || output->mSampleTime != expected || output->mHostTime <= now->mHostTime || (output->mFlags & 7) != 7;
			expected += frames;
			memset((void*)(memory + 0x8000), 0, (size_t)frames * channels * sizeof(float));
			if (!i)
				begin = mach_absolute_time();
		}
		mach_msg(&answer, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(answer), 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
	}
	mach_timebase_info_data_t timebase;
	mach_timebase_info(&timebase);
	double seconds = (double)(mach_absolute_time() - begin) * timebase.numer / timebase.denom / 1e9;
	CHECK(received == kCycles, "%u cycles", received);
	CHECK(wrong == 0, "%u cycles with a wrong size or time", wrong);

	// 100 cycles of 512 frames are 1.07 s at 48 kHz, of which some are made ahead; Example (#bybylang): 0.9 < seconds < 1.3
	CHECK(seconds > 0.9 && seconds < 1.5, "%f s", seconds);

	m.u.simple.ndr = NDR_record;
	m.u.simple.words[0] = context;
	result = Call(&m, 1010012, sizeof(NDR_record_t) + sizeof(UInt32), false);
	CHECK(!result && !Code(&m), "stop: result %x code %d", result, (int)Code(&m));
	vm_deallocate(mach_task_self(), memory, size);
}

int main(int argc, char** argv)
{
	setbuf(stdout, NULL);
	SInt32 code = Open();

	// as another client: says whether it sees a device, destroys one, or makes a public aggregate and waits to be killed; Example (#bybylang): match argv[1] { "sees" => exit(lists(id) ? 0 : 1), "destroy" => destroy(id), "make" => print(aggregate(uid, 0)); sleep() }
	if (argc == 3 && !strcmp(argv[1], "sees"))
		return !code && Lists(atoi(argv[2])) ? 0 : 1;
	if (argc == 3 && !strcmp(argv[1], "destroy")) {
		Destroy(atoi(argv[2]));
		// the reply to this comes after the request before it was handled; Example (#bybylang): lists(1)
		Lists(1);
		return 0;
	}
	if (argc == 3 && !strcmp(argv[1], "make")) {
		UInt32 id = code ? 0 : MakeAggregate(argv[2], 0);
		write(3, &id, sizeof(id));
		for (;;)
			pause();
	}

	CHECK(code == 0, "open: %d", (int)code);
	if (code)
		return 1;
	Message m;
	kern_return_t result = Property(&m, 1010002, 1, 0, 0);
	CHECK(!result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX) && m.u.port.words[0] == kAudioSystemObjectClassID, "system object");
	result = Property(&m, 1010002, 0x7fffffff, 0, 0);
	CHECK(!result && Code(&m) == kAudioHardwareBadObjectError, "an object that does not exist: %d", (int)Code(&m));
	result = Property(&m, 1010013, 1, 'dev#', kGlobal);
	CHECK(!result && !Code(&m) && m.u.simple.words[1] == 1, "has devices");
	result = Property(&m, 1010013, 1, 'zzzz', kGlobal);
	CHECK(!result && !Code(&m) && m.u.simple.words[1] == 0, "has no such property");
	result = Property(&m, 1010016, 1, 'zzzz', kGlobal);
	CHECK(!result && Code(&m) == kAudioHardwareUnknownPropertyError, "get of no such property: %d", (int)Code(&m));
	result = Property(&m, 1010999, 1, 'dev#', kGlobal);
	CHECK(!result && Code(&m) == MIG_BAD_ID, "unknown request: %d", (int)Code(&m));
	result = Call(&m, 1010013, 4, false);
	CHECK(!result && Code(&m) == MIG_BAD_ARGUMENTS, "short request: %d", (int)Code(&m));
	result = Property(&m, 1010015, 1, 'dev#', kGlobal);
	CHECK(!result && Code(&m) == MIG_BAD_ARGUMENTS, "request without its memory: %d", (int)Code(&m));

	UInt32 device = 0;
	result = Property(&m, 1010016, 1, 'dOut', kGlobal);
	CHECK(!GetU32(1, kAudioHardwarePropertyDefaultOutputDevice, kGlobal, &device) && !result && !Code(&m) && m.u.simple.words[1] == device, "default output");
	if (!device) {
		printf("SKIP: there is no output device\n");
		return failures != 0;
	}
	CHECK(Lists(device), "the default output is a device");
	char uid[512];
	snprintf(uid, sizeof(uid), "%s", GetText(device, kAudioDevicePropertyDeviceUID, kGlobal, 0));
	result = Property(&m, 1010021, device, 'uid ', kGlobal);
	bool isText = !result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX);
	CFStringRef text = isText ? CFStringCreateWithCharacters(NULL, m.u.memory.memory.address, m.u.memory.words[0]) : CFSTR("");
	char other[512] = "";
	CFStringGetCString(text, other, sizeof(other), kCFStringEncodingUTF8);
	CHECK(!strcmp(uid, other), "'%s' is not '%s'", uid, other);

	// requests for a property of another type, or with a pointer of this process, do no harm; Example (#bybylang): property(GET_STRING, device, TRANSPORT).code == ILLEGAL
	result = Property(&m, 1010021, device, kAudioDevicePropertyTransportType, kGlobal);
	CHECK(!result && Code(&m) == kAudioHardwareIllegalOperationError, "string of a number: %x %d", result, (int)Code(&m));
	result = Property(&m, 1010027, device, kAudioDevicePropertyNominalSampleRate, kGlobal);
	CHECK(!result && Code(&m) == kAudioHardwareIllegalOperationError, "property list of a Float64: %x %d", result, (int)Code(&m));
	result = Property(&m, 1010019, device, kAudioDevicePropertyDeviceUID, kGlobal);
	CHECK(!result && Code(&m) == kAudioHardwareIllegalOperationError, "numbers of a string: %x %d", result, (int)Code(&m));
	uintptr_t pointer = 0x1234;
	UInt32 translate[5] = { 1, kAudioHardwarePropertyTranslateUIDToDevice, kGlobal, 0, sizeof(pointer) };
	result = WithMemory(&m, 1010015, &pointer, sizeof(pointer), translate, 5);
	CHECK(!result && Code(&m) == kAudioHardwareIllegalOperationError, "a pointer as the qualifier: %x %d", result, (int)Code(&m));

	// a value that is shorter than the property's is refused, and the service lives on
	UInt32 none[5] = { device, kAudioDevicePropertyBufferSize, kGlobal, 0, 0 };
	result = WithMemory(&m, 1010046, NULL, 0, none, 5);
	CHECK(!result && Code(&m) == kAudioHardwareBadPropertySizeError, "an empty buffer size: %x %d", result, (int)Code(&m));
	CHECK(Lists(device), "the service is gone");

	// an aggregate is a device that only its maker sees if it is private
	AudioObjectID aggregate = MakeAggregate(uid, 1);
	CHECK(aggregate != 0, "no aggregate");
	CHECK(Lists(aggregate), "the maker does not see it");
	char number[16];
	snprintf(number, sizeof(number), "%u", aggregate);
	pid_t child;
	int status = -1;
	posix_spawn(&child, argv[0], NULL, NULL, (char*[]){ argv[0], "sees", number, NULL }, environ);
	waitpid(child, &status, 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 1, "another client sees it: %x", status);
	result = Property(&m, 1010016, aggregate, kAudioObjectPropertyClass, kGlobal);
	CHECK(!result && !Code(&m) && m.u.simple.words[1] == 'aagg', "class %x", m.u.simple.words[1]);
	UInt32 class = 'asub';
	UInt32 owned[5] = { aggregate, 'ownd', kGlobal, 0, 1 };
	result = WithMemory(&m, 1010020, &class, sizeof(class), owned, 5);
	CHECK(!result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX) && m.u.memory.words[0] == 1, "sub-devices");

	// the available rates: pairs of Float64; Example (#bybylang): rates = property(GET_DOUBLES, device, RATES)
	result = Property(&m, 1010026, device, kAudioDevicePropertyAvailableNominalSampleRates, kGlobal);
	bool hasRates = !result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX) && m.u.memory.words[0] >= 2;
	CHECK(hasRates && m.u.memory.words[0] * sizeof(Float64) == m.u.memory.memory.size, "rates: %x %d", result, (int)Code(&m));
	const AudioValueRange* rates = hasRates ? m.u.memory.memory.address : NULL;
	CHECK(rates && rates->mMinimum > 0 && rates->mMinimum <= rates->mMaximum, "%f to %f", rates ? rates->mMinimum : 0, rates ? rates->mMaximum : 0);

	// a device can be destroyed, which has no reply, but not by another client; Example (#bybylang): send(service, Message(id), DESTROY)
	AudioObjectID second = MakeAggregate(uid, 2);
	CHECK(second && Lists(second), "no second aggregate");
	snprintf(number, sizeof(number), "%u", second);
	posix_spawn(&child, argv[0], NULL, NULL, (char*[]){ argv[0], "destroy", number, NULL }, environ);
	waitpid(child, &status, 0);
	CHECK(Lists(second), "another client has destroyed it");
	Destroy(second);
	CHECK(!Lists(second), "it is still there");

	// an aggregate that everybody sees goes with its maker; Example (#bybylang): kill(child); not lists(id)
	int ends[2];
	pipe(ends);
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, ends[1], 3);
	posix_spawn(&child, argv[0], &actions, NULL, (char*[]){ argv[0], "make", uid, NULL }, environ);
	UInt32 shared = 0;
	read(ends[0], &shared, sizeof(shared));
	CHECK(shared && Lists(shared), "the other client's device %u", shared);
	kill(child, SIGKILL);
	waitpid(child, &status, 0);
	bool isGone = false;
	for (int i = 0; i < 50 && !isGone; i++) {
		usleep(100000);
		isGone = !Lists(shared);
	}
	CHECK(isGone, "the device is still there");

	// the I/O of the aggregate; Example (#bybylang): context = create_context(property(GET_PLIST, aggregate, "ioct")); test_io(context)
	result = Property(&m, 1010027, aggregate, 'ioct', kGlobal);
	CHECK(!result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX), "description: %x %d", result, (int)Code(&m));
	AudioObjectID context = 0;
	if (!result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX)) {
		UInt32 size = m.u.memory.words[0];
		const void* description = m.u.memory.memory.address;
		if (!WithMemory(&m, 1010003, description, size, &size, 1) && !Code(&m))
			context = m.u.simple.words[1];
	}
	CHECK(context != 0, "no context");
	UInt32 streams[5] = { context, 'grid', kOutput, 0, 0 };
	result = WithMemory(&m, 1010015, NULL, 0, streams, 5);
	bool hasStreams = !result && (m.header.msgh_bits & MACH_MSGH_BITS_COMPLEX) && m.u.memory.words[0] >= 56;
	CHECK(hasStreams, "streams of the context");
	if (hasStreams) {
		const AudioStreamBasicDescription* format = (const void*)((const char*)m.u.memory.memory.address + 16);
		CHECK(format->mFormatID == kAudioFormatLinearPCM && format->mBitsPerChannel == 32, "format");
		TestIO(context, format->mChannelsPerFrame);
	}
	printf("%s: %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
