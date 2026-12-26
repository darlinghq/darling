// CFLAGS: -fobjc-arc -framework Foundation
/* The methods of PBDataReader that classes generated for macOS 26 read a message with, as they behave there.
 * PBReaderReadUint32() and the other small readers aren't exported on macOS 26: that code uses the data itself. */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface Reader : NSObject
- (instancetype)initWithData:(NSData *)data;
- (NSData *)data;
- (size_t)position;
- (void)setPosition:(size_t)position;
- (size_t)length;
- (BOOL)hasError;
- (void)_setError;
@end
typedef struct { size_t first, second; } Mark;

static int failures;
#define CHECK(condition) do { int ok = !!(condition); printf("%s %s\n", ok ? "PASS" : "FAIL", #condition); failures += !ok; } while (0)
#define AT(reader, p, l, e) ([reader position] == (p) && [reader length] == (l) && [reader hasError] == (e))

static uint64_t varint(Reader *reader)
{
	uint64_t value = 0;
	for (unsigned shift = 0; shift < 64; shift += 7) {
		uint8_t byte = 0;
		size_t position = [reader position];
		if (position >= [reader length]) {
			[reader _setError];
			return 0;
		}
		[[reader data] getBytes:&byte range:NSMakeRange(position, 1)];
		[reader setPosition:position + 1];
		value |= (uint64_t)(byte & 0x7f) << shift;
		if (!(byte & 0x80))
			break;
	}
	return value;
}

int main(void)
{
	@autoreleasepool {
		void *framework = dlopen("/System/Library/PrivateFrameworks/ProtocolBuffer.framework/ProtocolBuffer", RTLD_NOW);
		Class readerClass = NSClassFromString(@"PBDataReader");
		NSString *(*readString)(Reader *) = dlsym(framework, "PBReaderReadString");
		BOOL (*placeMark)(Reader *, Mark *) = dlsym(framework, "PBReaderPlaceMark");
		void (*recallMark)(Reader *, Mark *) = dlsym(framework, "PBReaderRecallMark");
		BOOL (*skip)(Reader *, uint32_t, uint8_t) = dlsym(framework, "PBReaderSkipValueWithTag");
		if (!readerClass || !skip || !readString || !placeMark || !recallMark) {
			printf("FAIL no PBDataReader\n");
			return 1;
		}

		// 1: 150, 2: "abc", 3: { 1: 7 }, 4: 1
		const uint8_t bytes[] = { 0x08, 0x96, 0x01, 0x12, 3, 'a', 'b', 'c', 0x1a, 2, 0x08, 7, 0x20, 1 };
		NSData *data = [NSData dataWithBytes:bytes length:sizeof(bytes)];
		Reader *reader = [[readerClass alloc] initWithData:data];
		CHECK(AT(reader, 0, 14, NO));
		uint64_t number = 0, inner = 0, last = 0;
		NSString *string = nil;
		while ([reader position] < [reader length] && ![reader hasError]) {
			uint64_t tag = varint(reader) >> 3;
			if (tag == 1) {
				number = varint(reader);
			} else if (tag == 2) {
				string = readString(reader);
				CHECK(AT(reader, 8, 14, NO));
			} else if (tag == 3) {
				Mark mark;
				CHECK(placeMark(reader, &mark));
				CHECK(AT(reader, 10, 12, NO));
				varint(reader);
				inner = varint(reader);
				CHECK([reader position] == [reader length]);
				recallMark(reader, &mark);
				CHECK(AT(reader, 12, 14, NO));
			} else {
				last = varint(reader);
			}
		}
		CHECK(number == 150 && [string isEqual:@"abc"] && inner == 7 && last == 1);
		CHECK(AT(reader, 14, 14, NO));

		CHECK(varint(reader) == 0 && AT(reader, 14, 14, YES));
		[reader setPosition:3];
		CHECK(AT(reader, 3, 14, YES));

		reader = [[readerClass alloc] initWithData:data];
		[reader setPosition:4];
		CHECK([readString(reader) isEqual:@"abc"]);
		[reader setPosition:50];
		CHECK(AT(reader, 50, 14, NO));
		CHECK(readString(reader).length == 0 && [reader hasError]);

		reader = [[readerClass alloc] initWithData:data];
		[reader setPosition:50];
		skip(reader, 1, 1);
		CHECK(AT(reader, 50, 14, YES));

		const uint8_t invalid[] = { 2, 0xff, 0xfe, 1 };
		reader = [[readerClass alloc] initWithData:[NSData dataWithBytes:invalid length:sizeof(invalid)]];
		CHECK(readString(reader) == nil && AT(reader, 3, 4, NO));

		CHECK(AT([[readerClass alloc] initWithData:nil], 0, 0, NO));
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
