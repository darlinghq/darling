// Copyright (C) 2026 Darling developers
//
// The encoding of values in accessibility messages (HIServices/src/AXCodec.h, Darling's own). Every kind of value comes
// back equal, both slices write the same bytes, and bytes from a damaged or hostile process are refused without reading
// outside of them, without a crash and in bounded time. The input ends at a page that cannot be read.
// The functions are private to HIServices, so the test has its own copy of them.
// Runs on x86_64 and i386. "accessibility_codec <seconds> [seed]" tries random input for that long instead of 2 seconds.
// Prints OK, or one line per failure with a non-zero exit status.

#include "../../src/frameworks/ApplicationServices/HIServices/src/AXUIElement.c"
#include "../../src/frameworks/ApplicationServices/HIServices/src/AXCodec.c"
#include <stdio.h>
#include <sys/mman.h>

static int failures;
#define CHECK(condition, ...) \
	do { if (!(condition)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { kPid = 1234, kPidVersion = 77 };

static UInt8 *inputEnd; // the first byte that cannot be read

// The bytes as a value, NULL if they are refused or something is left over
static CFTypeRef decode(const UInt8 *bytes, size_t length)
{
	UInt8 *start = inputEnd - length;
	memmove(start, bytes, length);
	AXReader reader = { start, inputEnd, kPid, kPidVersion };
	CFTypeRef value = axReadValue(&reader);
	if (value != NULL && reader.next != reader.end) {
		CFRelease(value);
		return NULL;
	}
	return value;
}

static AXError encode(CFTypeRef value, AXWriter *writer)
{
	*writer = (AXWriter) { .pid = kPid, .pidVersion = kPidVersion };
	return axWriteValue(writer, value);
}

static Boolean refused(const void *bytes, size_t length)
{
	CFTypeRef value = decode(bytes, length);
	if (value != NULL)
		CFRelease(value);
	return value == NULL;
}

#define REFUSED(bytes) CHECK(refused(bytes, sizeof(bytes) - 1), "%s is accepted", #bytes)

// Comes back equal; every shorter message is refused
static void roundTrip(const char *name, CFTypeRef value)
{
	AXWriter writer;
	AXError error = encode(value, &writer);
	CHECK(error == kAXErrorSuccess, "%s: error %d", name, (int) error);
	if (error == kAXErrorSuccess) {
		CFTypeRef copy = decode(writer.bytes, writer.length);
		CHECK(copy != NULL && CFEqual(copy, value) && CFGetTypeID(copy) == CFGetTypeID(value), "%s does not come back",
			name);
		if (copy != NULL)
			CFRelease(copy);
		for (size_t length = 0; length < writer.length; length++)
			CHECK(refused(writer.bytes, length), "%s: the first %zu of %zu bytes are accepted", name, length,
				writer.length);
	}
	free(writer.bytes);
}

static void refusedByWriter(const char *name, CFTypeRef value, AXError expected)
{
	AXWriter writer;
	AXError error = encode(value, &writer);
	CHECK(error == expected, "%s: error %d instead of %d", name, (int) error, (int) expected);
	free(writer.bytes);
}

static CFTypeRef number(CFNumberType type, const void *value)
{
	return CFNumberCreate(NULL, type, value);
}

static CFMutableDictionaryRef newDictionary(void)
{
	return CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

// Arrays in each other, this many
static CFTypeRef nested(int levels)
{
	CFTypeRef value = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	while (--levels > 0) {
		CFTypeRef outer = CFArrayCreate(NULL, &value, 1, &kCFTypeArrayCallBacks);
		CFRelease(value);
		value = outer;
	}
	return value;
}

// An array with one value of each kind
static CFMutableArrayRef createSamples(void)
{
	CFMutableArrayRef samples = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
#define ADD(expression) do { CFTypeRef added = (expression); CFArrayAppendValue(samples, added); CFRelease(added); } while (0)
	const int64_t integers[] = { 0, -1, INT64_MAX, INT64_MIN };
	const double doubles[] = { 0.5, -1e300 };
	const UniChar units[] = { 'a', 0, 0xd800, 0x20ac }; // half of a surrogate pair too
	const CGPoint point = { 1.5, -2 };
	const CGSize size = { 3, 4.25 };
	const CGRect rect = { { 5, 6 }, { 7, 8 } };
	const CFRange range = { 9, 10 };
	const AXError error = kAXErrorNoValue;

	CFArrayAppendValue(samples, kCFNull);
	CFArrayAppendValue(samples, kCFBooleanTrue);
	CFArrayAppendValue(samples, kCFBooleanFalse);
	for (int i = 0; i < 4; i++)
		ADD(number(kCFNumberSInt64Type, &integers[i]));
	for (int i = 0; i < 2; i++)
		ADD(number(kCFNumberDoubleType, &doubles[i]));
	ADD(CFDateCreate(NULL, 700000000.25));
	CFArrayAppendValue(samples, CFSTR(""));
	ADD(CFStringCreateWithCharacters(NULL, units, 4));
	CFMutableStringRef text = CFStringCreateMutable(NULL, 0);
	for (int i = 0; i < 300; i++)
		CFStringAppend(text, CFSTR("xy"));
	ADD(text);
	ADD(CFDataCreate(NULL, NULL, 0));
	ADD(CFDataCreate(NULL, (const UInt8 *) "\0\1\2", 3));
	ADD(CFURLCreateWithString(NULL, CFSTR("https://example.com/a%20b?c#d"), NULL));
	ADD(AXValueCreate(kAXValueTypeCGPoint, &point));
	ADD(AXValueCreate(kAXValueTypeCGSize, &size));
	ADD(AXValueCreate(kAXValueTypeCGRect, &rect));
	ADD(AXValueCreate(kAXValueTypeCFRange, &range));
	ADD(AXValueCreate(kAXValueTypeAXError, &error));
	ADD(axElementCreate(kPid, 0, 0));
	ADD(axElementCreate(kPid, kPidVersion, 0x123456789abcdef0));
	AXTextMarkerRef start = AXTextMarkerCreate(NULL, (const UInt8 *) "abcd", 4), end = AXTextMarkerCreate(NULL, (const UInt8 *) "", 1);
	ADD(AXTextMarkerRangeCreate(NULL, start, end));
	ADD(start);
	ADD(end);
	ADD(newDictionary());

	CFMutableDictionaryRef dictionary = newDictionary();
	CFDictionarySetValue(dictionary, CFSTR("AXFont"), CFSTR("Helvetica"));
	CFDictionarySetValue(dictionary, CFSTR(""), kCFNull);
	CFMutableAttributedStringRef string = CFAttributedStringCreateMutable(NULL, 0);
	CFAttributedStringReplaceString(string, CFRangeMake(0, 0), CFSTR("plain and not plain"));
	CFAttributedStringSetAttributes(string, CFRangeMake(10, 3), dictionary, true);
	CFDictionarySetValue(dictionary, CFSTR("string"), string);
	ADD(string);
	ADD(CFAttributedStringCreateMutable(NULL, 0));
	ADD(dictionary);
	ADD(CFArrayCreateCopy(NULL, samples));
#undef ADD
	return samples;
}

static void testValues(CFArrayRef samples)
{
	for (CFIndex i = 0; i < CFArrayGetCount(samples); i++) {
		char name[60];
		snprintf(name, sizeof name, "sample %d", (int) i);
		roundTrip(name, CFArrayGetValueAtIndex(samples, i));
	}

	// A relative URL arrives as the absolute one
	CFURLRef base = CFURLCreateWithString(NULL, CFSTR("https://example.com/a/b"), NULL);
	CFURLRef relative = CFURLCreateWithString(NULL, CFSTR("c"), base), absolute = CFURLCopyAbsoluteURL(relative);
	AXWriter writer;
	encode(relative, &writer);
	CFTypeRef copy = decode(writer.bytes, writer.length);
	CHECK(copy != NULL && CFEqual(copy, absolute), "a relative URL does not arrive as an absolute one");
	if (copy != NULL)
		CFRelease(copy);
	free(writer.bytes);
	CFRelease(base);
	CFRelease(relative);
	CFRelease(absolute);
}

// The same bytes in every slice
static void testBytes(void)
{
	static const UInt8 expected[] = {
		'a', 5, 0, 0, 0,
		'i', 0xfe, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
		's', 2, 0, 0, 0, 'a', 0, 0xac, 0x20,
		'v', 4, 1, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0,
		'v', 1, 0, 0, 0, 0, 0, 0, 0xf8, 0x3f, 0, 0, 0, 0, 0, 0, 0, 0xc0,
		'e', 7, 0, 0, 0, 0, 0, 0, 0,
	};
	const int minusTwo = -2;
	const UniChar units[] = { 'a', 0x20ac };
	const CFRange range = { 1, 2 };
	const CGPoint point = { 1.5, -2 };
	CFTypeRef values[] = { number(kCFNumberIntType, &minusTwo), CFStringCreateWithCharacters(NULL, units, 2),
		AXValueCreate(kAXValueTypeCFRange, &range), AXValueCreate(kAXValueTypeCGPoint, &point),
		axElementCreate(kPid, kPidVersion, 7) };
	CFArrayRef array = CFArrayCreate(NULL, values, 5, &kCFTypeArrayCallBacks);
	AXWriter writer;

	encode(array, &writer);
	CHECK(writer.length == sizeof expected && memcmp(writer.bytes, expected, sizeof expected) == 0, "other bytes");
	free(writer.bytes);
	CFTypeRef copy = decode(expected, sizeof expected);
	CHECK(copy != NULL && CFEqual(copy, array), "the bytes are not read as the array");
	if (copy != NULL)
		CFRelease(copy);
	CFRelease(array);
	for (int i = 0; i < 5; i++)
		CFRelease(values[i]);
}

static CFMutableDictionaryRef newNumbered(int count)
{
	CFMutableDictionaryRef dictionary = newDictionary();
	for (int i = 0; i < count; i++) {
		CFStringRef key = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d"), i);
		CFDictionarySetValue(dictionary, key, kCFNull);
		CFRelease(key);
	}
	return dictionary;
}

static void testUnsendable(void)
{
	static const char large[] = "<plist version=\"1.0\"><integer>18446744073709551615</integer></plist>";
	CFTypeRef value;

	value = CFSetCreate(NULL, NULL, 0, &kCFTypeSetCallBacks);
	refusedByWriter("a set", value, kAXErrorIllegalArgument);
	CFArrayRef array = CFArrayCreate(NULL, &value, 1, &kCFTypeArrayCallBacks);
	refusedByWriter("a set in an array", array, kAXErrorIllegalArgument);
	CFRelease(array);

	// Only this attribute of the string is left out
	CFMutableDictionaryRef attributes = newDictionary();
	CFDictionarySetValue(attributes, CFSTR("a"), CFSTR("b"));
	CFAttributedStringRef without = CFAttributedStringCreate(NULL, CFSTR("text"), attributes);
	CFDictionarySetValue(attributes, CFSTR("set"), value);
	CFAttributedStringRef with = CFAttributedStringCreate(NULL, CFSTR("text"), attributes);
	AXWriter writer;
	CHECK(encode(with, &writer) == kAXErrorSuccess, "an attribute that cannot be sent is an error");
	CFTypeRef copy = decode(writer.bytes, writer.length);
	CHECK(copy != NULL && CFEqual(copy, without), "the other attributes do not arrive");
	if (copy != NULL)
		CFRelease(copy);
	free(writer.bytes);
	CFRelease(with);
	CFRelease(without);
	CFRelease(attributes);
	CFRelease(value);

	CFDataRef data = CFDataCreate(NULL, (const UInt8 *) large, sizeof large - 1);
	value = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL);
	refusedByWriter("2^64 - 1", value, kAXErrorIllegalArgument);
	CFRelease(value);
	CFRelease(data);

	CFMutableDictionaryRef dictionary = newDictionary();
	CFDictionarySetValue(dictionary, kCFNull, kCFNull);
	refusedByWriter("a dictionary with a key that is not a string", dictionary, kAXErrorIllegalArgument);
	CFRelease(dictionary);

	value = axElementCreate(kPid + 1, 0, 0);
	refusedByWriter("an element of another process", value, kAXErrorInvalidUIElement);
	CFRelease(value);
	value = axElementCreate(kPid, kPidVersion + 1, 5);
	refusedByWriter("an element of an earlier process with the ID", value, kAXErrorInvalidUIElement);
	CFRelease(value);
	value = AXUIElementCreateSystemWide();
	refusedByWriter("the system-wide element", value, kAXErrorInvalidUIElement);
	CFRelease(value);

	value = nested(kAXCodecMaxDepth);
	roundTrip("the deepest value", value);
	CFRelease(value);
	value = nested(kAXCodecMaxDepth + 1);
	refusedByWriter("a value that is too deep", value, kAXErrorIllegalArgument);
	CFRelease(value);
	value = newNumbered(kAXCodecMaxEntries);
	CHECK(encode(value, &writer) == kAXErrorSuccess, "the largest dictionary is not written");
	copy = decode(writer.bytes, writer.length);
	CHECK(copy != NULL && CFEqual(copy, value), "the largest dictionary does not come back");
	if (copy != NULL)
		CFRelease(copy);
	free(writer.bytes);
	CFRelease(value);
	value = newNumbered(kAXCodecMaxEntries + 1);
	refusedByWriter("a dictionary that is too large", value, kAXErrorIllegalArgument);
	with = CFAttributedStringCreate(NULL, CFSTR("text"), value);
	refusedByWriter("a run with too many attributes", with, kAXErrorIllegalArgument);
	CFRelease(with);
	CFRelease(value);

	CFMutableDataRef zeros = CFDataCreateMutable(NULL, 0);
	CFDataSetLength(zeros, kAXCodecMaxLength - 5);
	CHECK(encode(zeros, &writer) == kAXErrorSuccess && writer.length == kAXCodecMaxLength,
		"the longest message is not written");
	copy = decode(writer.bytes, writer.length);
	CHECK(copy != NULL && CFEqual(copy, zeros), "the longest message does not come back");
	if (copy != NULL)
		CFRelease(copy);
	free(writer.bytes);
	CFDataSetLength(zeros, kAXCodecMaxLength - 4);
	refusedByWriter("a message that is too long", zeros, kAXErrorFailure);
	CFRelease(zeros);
}

static void testDamaged(void)
{
	UInt8 bytes[200];

	REFUSED("");
	REFUSED("x");
	REFUSED("\0");
	REFUSED("nn"); // something is left over
	// Lengths and counts that are not there, up to those that overflow
	REFUSED("s\2\0\0\0a\0b");
	REFUSED("s\xff\xff\xff\xff" "a\0");
	REFUSED("s\1\0\0\x80" "a\0"); // twice this is 2 in 32 bits
	REFUSED("b\xff\xff\xff\xff" "a");
	REFUSED("a\xff\xff\xff\xffn");
	REFUSED("m\xff\xff\xff\xff\0\0\0\0n");
	REFUSED("A\1\0\0\0a\0\xff\xff\xff\xff\1\0\0\0\0\0\0\0");
	REFUSED("k\xff\xff\xff\xff" "a");
	REFUSED("r\0\0\0\0\xff\xff\xff\xff");
	// The same key twice
	REFUSED("m\2\0\0\0\1\0\0\0a\0n\1\0\0\0a\0n");
	// Runs: none for a text, too short, too long, empty
	CHECK(!refused("A\1\0\0\0a\0\1\0\0\0\1\0\0\0\0\0\0\0", 19), "a run is refused");
	REFUSED("A\1\0\0\0a\0\0\0\0\0");
	REFUSED("A\2\0\0\0a\0b\0\1\0\0\0\1\0\0\0\0\0\0\0");
	REFUSED("A\1\0\0\0a\0\1\0\0\0\2\0\0\0\0\0\0\0");
	REFUSED("A\1\0\0\0a\0\2\0\0\0\1\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0");
	REFUSED("A\0\0\0\0\1\0\0\0\0\0\0\0\0\0\0\0");
	// AXValue: types that do not exist, and one of another size
	REFUSED("v\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0");
	REFUSED("v\6\0\0\0\0");
	REFUSED("v\5\0\0\0\0\0\0\0\0");
	// A range that CFRange can hold only in the 64-bit slices
	CHECK(refused("v\4\0\0\0\0\1\0\0\0\0\0\0\0\0\0\0\0", 18) == (sizeof(CFIndex) == 4), "a large range");

	// Strings that are no URLs: a space, half of a surrogate pair
	REFUSED("u\1\0\0\0 \0");
	REFUSED("u\1\0\0\0\0\xd8");
	// A point of 1e300, which CGFloat can hold only in the 64-bit slices, and NaN
	CGPoint point = { 0, 0 };
	CFTypeRef value = decode((const UInt8 *) "v\1\x9c\x75\0\x88\x3c\xe4\x37\x7e\0\0\0\0\0\0\xf8\x7f", 18);
	CHECK(value != NULL && AXValueGetValue(value, kAXValueTypeCGPoint, &point) && point.x == (CGFloat) 1e300 &&
		point.y != point.y, "a point of 1e300 and NaN is {%g, %g}", (double) point.x, (double) point.y);
	if (value != NULL)
		CFRelease(value);

	size_t length = 0;
	for (int i = 0; i <= kAXCodecMaxDepth; i++) {
		memcpy(bytes + length, i < kAXCodecMaxDepth ? "a\1\0\0\0" : "a\0\0\0\0", 5);
		length += 5;
	}
	CHECK(refused(bytes, length), "a value that is too deep is accepted");
	CHECK(!refused(bytes + 5, length - 5), "the deepest value is refused");
}

static void append32(UInt8 **next, UInt32 value)
{
	for (int i = 0; i < 4; i++)
		*(*next)++ = value >> 8 * i;
}

// Messages of the greatest length that are made to be slow to read
static void testSlow(void)
{
	UInt8 *message = malloc(kAXCodecMaxLength), *next, *end = message + kAXCodecMaxLength;
	CFAbsoluteTime start;
	UInt32 entries = 0, dictionaries = (kAXCodecMaxLength - 5) / (5 + kAXCodecMaxEntries * 13);

	// Dictionaries whose keys all have the same hash in CoreFoundation
	next = message;
	*next++ = 'a';
	append32(&next, dictionaries);
	for (UInt32 i = 0; i < dictionaries; i++) {
		*next++ = 'm';
		append32(&next, kAXCodecMaxEntries);
		for (int k = 0; k < kAXCodecMaxEntries; k++, entries++) {
			const int a = entries % 200, b = entries / 200 % 200, c = entries / 40000;
			const UniChar units[] = { 100 + a, 52000 - 257 * a + b, 52000 - 257 * b + c, 52000 - 257 * c };
			append32(&next, 4);
			for (int u = 0; u < 4; u++) {
				*next++ = (UInt8) units[u];
				*next++ = units[u] >> 8;
			}
			*next++ = 'n';
		}
	}
	start = CFAbsoluteTimeGetCurrent();
	CHECK(!refused(message, next - message), "dictionaries are refused");
	double collisions = CFAbsoluteTimeGetCurrent() - start;

	// An attributed string with as many runs as fit
	const UInt32 runs = (kAXCodecMaxLength - 9) / 25;
	next = message;
	*next++ = 'A';
	append32(&next, runs);
	memset(next, 1, runs * 2);
	next += runs * 2;
	append32(&next, runs);
	for (UInt32 i = 0; i < runs; i++) {
		append32(&next, 1);
		append32(&next, 1);
		append32(&next, 1);
		*next++ = i;
		*next++ = i >> 8;
		memcpy(next, "a\0\0\0\0", 5);
		next += 5;
	}
	start = CFAbsoluteTimeGetCurrent();
	CHECK(!refused(message, next - message), "an attributed string is refused");
	double attributed = CFAbsoluteTimeGetCurrent() - start;

	// Empty dictionaries, the smallest message for the most memory
	const UInt32 count = (kAXCodecMaxLength - 5) / 5;
	next = message;
	*next++ = 'a';
	append32(&next, count);
	for (UInt32 i = 0; i < count; i++) {
		memcpy(next, "m\0\0\0\0", 5);
		next += 5;
	}
	start = CFAbsoluteTimeGetCurrent();
	CHECK(!refused(message, next - message), "empty dictionaries are refused");
	double empty = CFAbsoluteTimeGetCurrent() - start;

	next = message;
	*next++ = 'u';
	append32(&next, (kAXCodecMaxLength - 5) / 2);
	for (; end - next >= 2; next += 2)
		memcpy(next, "%\0", 2);
	start = CFAbsoluteTimeGetCurrent();
	refused(message, next - message);
	double url = CFAbsoluteTimeGetCurrent() - start;
	free(message);

	printf("slowest messages: equal hashes %.2f s, %u runs %.2f s, empty dictionaries %.2f s, URL %.2f s\n", collisions,
		(unsigned) runs, attributed, empty, url);
	CHECK(collisions < 5 && attributed < 5 && empty < 5 && url < 5, "a message takes too long to read");
}

static uint64_t randomState;

static UInt32 randomNumber(UInt32 limit)
{
	randomState ^= randomState << 13;
	randomState ^= randomState >> 7;
	randomState ^= randomState << 17;
	return (UInt32) (randomState >> 16) % limit;
}

static void testRandom(CFArrayRef samples, double seconds)
{
	static const char tags[] = "ntfidDsbamuAvekr";
	enum { kLimit = 20000 };
	static UInt8 bytes[kLimit];
	AXWriter good;
	unsigned tried = 0, accepted = 0;
	const CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + seconds;

	encode(samples, &good);
	CHECK(good.length < kLimit / 2, "the samples are too long");
	while (failures == 0 && (tried % 256 != 0 || CFAbsoluteTimeGetCurrent() < end)) {
		size_t length;
		if (tried % 4 == 0) {
			// Tags and small numbers
			length = randomNumber(200);
			for (size_t i = 0; i < length; i++)
				bytes[i] = randomNumber(3) == 0 ? tags[randomNumber(16)] : randomNumber(4) == 0 ? randomNumber(256) : 0;
		} else {
			// A good message, or one value of it, with a few changes
			size_t from = tried % 4 == 1 ? 0 : randomNumber((UInt32) good.length);
			length = good.length - from;
			memcpy(bytes, good.bytes + from, length);
			for (int changes = randomNumber(4); changes > 0 && length > 0; changes--) {
				const UInt32 at = randomNumber((UInt32) length);
				const UInt32 part = randomNumber((UInt32) (length - at < 64 ? length - at : 64) + 1);
				switch (randomNumber(5)) {
					case 0: bytes[at] ^= 1 << randomNumber(8); break;
					case 1: bytes[at] = tags[randomNumber(16)]; break;
					case 2: memset(bytes + at, randomNumber(2) ? 0xff : 0, part < 4 ? part : 4); break;
					case 3: length = at + 1; break;
					case 4: // a part twice
						memmove(bytes + at + part, bytes + at, length - at);
						length += part;
						break;
				}
			}
		}
		tried++;
		// Not to the end of the message: one value
		memmove(inputEnd - length, bytes, length);
		AXReader reader = { inputEnd - length, inputEnd, kPid, kPidVersion };
		CFTypeRef value = axReadValue(&reader);
		if (value == NULL)
			continue;
		accepted++;
		// What was read can be written. The length can differ: CFURL escapes characters.
		AXWriter writer;
		AXError error = encode(value, &writer);
		CHECK(error == kAXErrorSuccess, "random message %u is read but not written again: error %d", tried, (int) error);
		free(writer.bytes);
		CFRelease(value);
	}
	printf("%u random messages, %u accepted\n", tried, accepted);
	CHECK(accepted > 0 && accepted < tried, "the random messages are not varied");
	free(good.bytes);
}

int main(int argc, char **argv)
{
	const double seconds = argc > 1 ? atof(argv[1]) : 2;
	const size_t space = kAXCodecMaxLength + 0x10000;

	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(seconds + 100);
	randomState = argc > 2 ? strtoull(argv[2], NULL, 0) : 1;
	UInt8 *pages = mmap(NULL, space + 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	inputEnd = pages + space;
	if (pages == MAP_FAILED || mprotect(inputEnd, 0x10000, PROT_NONE) != 0) {
		printf("FAIL: no memory\n");
		return 1;
	}

	CFArrayRef samples = createSamples();
	testValues(samples);
	testBytes();
	testUnsendable();
	testDamaged();
	testSlow();
	testRandom(samples, seconds);
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
