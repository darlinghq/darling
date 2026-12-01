// CFLAGS: -framework Foundation
// Copyright (C) 2026 Lubos Dolezel
/*
 * Range handling of NSMutableData and NSData.
 *
 * The documented contract is that the NSData/NSMutableData methods taking an
 * NSRange raise NSRangeException for a range outside the data and leave the
 * data unchanged. -replaceBytesInRange:withBytes:length:,
 * -subdataWithRange: and -getBytes:range: require the whole range inside the
 * data; -replaceBytesInRange:withBytes: and -resetBytesInRange: are
 * documented to extend the data when the range reaches past the end.
 *
 * The expectations below were observed on macOS 10.14.4 and macOS 26.7.3
 * (identical on both) with a 10 byte "abcdefghij" object: see the probe
 * nsmutabledata-range.m. Behaviour that the documentation leaves open (the
 * 2-argument replace/reset growth with a range starting at or before the end,
 * a zero-length range starting past the end for the 2-argument and reset
 * forms, and zero-fill for a NULL buffer) is marked QUIRK below.
 *
 * Every case runs in a forked child so that a crash is reported as a failure
 * of that case instead of ending the test. No ARC.
 */
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

#define BIG ((NSUInteger)-1)

enum Op { R3, R2, RESET, SUBDATA, GETBYTES, CFREPLACE, CFDELETE, SETLEN_HUGE, APPEND_HUGE };

typedef struct {
	const char *name;
	enum Op op;
	NSUInteger loc, len;
	const char *rep;      // replacement bytes, may be NULL
	NSUInteger replen;    // R3 / CFREPLACE
	int raises;           // expect NSRangeException
	const char *expect;   // expected data when !raises ("." stands for a zero byte)
} Case;

static const Case cases[] = {
	// -replaceBytesInRange:withBytes:length: and CFDataReplaceBytes on an NSMutableData
	{"R3 loc past end",              R3, 20, 2, "XYZ", 3, 1, NULL},
	{"R3 loc past end, length 0",    R3, 20, 2, "XYZ", 0, 1, NULL},
	{"R3 loc==len+1, length 0",      R3, 11, 0, "XYZ", 3, 1, NULL},
	{"R3 loc==len, len 2",           R3, 10, 2, "XYZ", 3, 1, NULL},
	{"R3 loc==len, len 2, shrink",   R3, 10, 2, "XYZ", 0, 1, NULL},
	{"R3 inside, end past",          R3, 8, 5, "XYZ", 3, 1, NULL},
	{"R3 inside, end past, shrink",  R3, 8, 5, NULL, 0, 1, NULL},
	{"R3 inside, end past, NULL",    R3, 8, 5, NULL, 3, 1, NULL},
	{"R3 length overflow",           R3, 2, BIG, "XYZ", 3, 1, NULL},
	{"R3 length 1 past end",         R3, 0, 11, "XYZ", 3, 1, NULL},
	{"R3 length far past end",       R3, 2, 20, "XYZ", 3, 1, NULL},
	{"R3 length far past end, empty", R3, 0, 100000, NULL, 0, 1, NULL},
	{"R3 location huge",             R3, BIG, 2, "XYZ", 3, 1, NULL},
	{"R3 append",                    R3, 10, 0, "XYZ", 3, 0, "abcdefghijXYZ"},
	{"R3 append length 0",           R3, 10, 0, "XYZ", 0, 0, "abcdefghij"},
	{"R3 append NULL length 0",      R3, 10, 0, NULL, 0, 0, "abcdefghij"},
	// QUIRK: a NULL buffer with a non-zero length writes zero bytes.
	{"R3 append NULL, length 3",     R3, 10, 0, NULL, 3, 0, "abcdefghij..."},
	{"R3 inside, grow",              R3, 2, 3, "XYZXY", 5, 0, "abXYZXYfghij"},
	{"R3 inside, same size",         R3, 2, 3, "XYZ", 3, 0, "abXYZfghij"},
	{"R3 inside, shrink",            R3, 2, 3, "X", 1, 0, "abXfghij"},
	{"R3 inside, delete",            R3, 2, 3, "XYZ", 0, 0, "abfghij"},
	{"R3 inside, NULL zero-fill",    R3, 2, 3, NULL, 3, 0, "ab...fghij"},
	{"R3 whole data",                R3, 0, 10, "XY", 2, 0, "XY"},
	{"CF replace loc past end",      CFREPLACE, 20, 2, "XYZ", 3, 1, NULL},
	{"CF replace loc==len+1",        CFREPLACE, 11, 0, "XYZ", 3, 1, NULL},
	{"CF replace loc==len, len 2",   CFREPLACE, 10, 2, "XYZ", 3, 1, NULL},
	{"CF replace inside, end past",  CFREPLACE, 8, 5, "XYZ", 3, 1, NULL},
	{"CF replace length overflow",   CFREPLACE, 2, BIG, "XYZ", 3, 1, NULL},
	{"CF replace length far past end", CFREPLACE, 2, 20, "XYZ", 3, 1, NULL},
	{"CF replace append",            CFREPLACE, 10, 0, "XYZ", 3, 0, "abcdefghijXYZ"},
	{"CF replace inside",            CFREPLACE, 2, 3, "XYZ", 3, 0, "abXYZfghij"},
	{"CF delete past end",           CFDELETE, 8, 5, NULL, 0, 1, NULL},
	{"CF delete inside",             CFDELETE, 2, 3, NULL, 0, 0, "abfghij"},
	// A failed allocation must leave the data as it was (the exception name is
	// not specified, only that the object stays usable).
	{"setLength: unsatisfiable",     SETLEN_HUGE, 0, 0, NULL, 0, 2, NULL},
	{"appendBytes unsatisfiable",    APPEND_HUGE, 0, 0, NULL, 0, 2, NULL},
	// -replaceBytesInRange:withBytes: (length is the range length)
	{"R2 loc past end",              R2, 20, 2, "XYZXYZXYZXYZXYZXYZ", 0, 1, NULL},
	{"R2 length overflow",          R2, 2, BIG, "XYZXYZXYZXYZXYZXYZ", 0, 1, NULL},
	{"R2 location huge",            R2, BIG, 2, "XYZXYZXYZXYZXYZXYZ", 0, 1, NULL},
	{"R2 inside",                   R2, 2, 3, "XYZXYZXYZXYZXYZXYZ", 0, 0, "abXYZfghij"},
	// QUIRK: a range starting inside or at the end of the data and reaching
	// past it extends the data; a zero-length range past the end is a no-op.
	{"R2 loc==len, len 2 extends",  R2, 10, 2, "XYZXYZXYZXYZXYZXYZ", 0, 0, "abcdefghijXY"},
	{"R2 inside, end past extends", R2, 8, 5, "XYZXYZXYZXYZXYZXYZ", 0, 0, "abcdefghXYZXY"},
	{"R2 loc==len+1, length 0",     R2, 11, 0, "XYZXYZXYZXYZXYZXYZ", 0, 0, "abcdefghij"},
	// -resetBytesInRange:
	{"reset loc past end",          RESET, 20, 2, NULL, 0, 1, NULL},
	{"reset length overflow",       RESET, 2, BIG, NULL, 0, 1, NULL},
	{"reset location huge",         RESET, BIG, 2, NULL, 0, 1, NULL},
	{"reset inside",                RESET, 2, 3, NULL, 0, 0, "ab...fghij"},
	// QUIRK: same growth rule as the 2-argument replace.
	{"reset loc==len, len 2 extends", RESET, 10, 2, NULL, 0, 0, "abcdefghij.."},
	{"reset inside, end past extends", RESET, 8, 5, NULL, 0, 0, "abcdefgh....."},
	{"reset loc==len+1, length 0",  RESET, 11, 0, NULL, 0, 0, "abcdefghij"},
	// -subdataWithRange: and -getBytes:range:
	{"subdata loc past end",        SUBDATA, 20, 2, NULL, 0, 1, NULL},
	{"subdata loc==len, len 2",     SUBDATA, 10, 2, NULL, 0, 1, NULL},
	{"subdata inside, end past",    SUBDATA, 8, 5, NULL, 0, 1, NULL},
	{"subdata length overflow",     SUBDATA, 2, BIG, NULL, 0, 1, NULL},
	{"subdata location huge",       SUBDATA, BIG, 2, NULL, 0, 1, NULL},
	{"subdata inside",              SUBDATA, 2, 3, NULL, 0, 0, "cde"},
	{"subdata loc==len, length 0",  SUBDATA, 10, 0, NULL, 0, 0, ""},
	{"subdata loc==len+1, length 0", SUBDATA, 11, 0, NULL, 0, 0, ""},
	{"getBytes loc past end",       GETBYTES, 20, 2, NULL, 0, 1, NULL},
	{"getBytes loc==len, len 2",    GETBYTES, 10, 2, NULL, 0, 1, NULL},
	{"getBytes inside, end past",   GETBYTES, 8, 5, NULL, 0, 1, NULL},
	{"getBytes length overflow",    GETBYTES, 2, BIG, NULL, 0, 1, NULL},
	{"getBytes location huge",      GETBYTES, BIG, 2, NULL, 0, 1, NULL},
	{"getBytes inside",             GETBYTES, 2, 3, NULL, 0, 0, "cde"},
	{"getBytes loc==len, length 0", GETBYTES, 10, 0, NULL, 0, 0, ""},
	{"getBytes loc==len+1, length 0", GETBYTES, 11, 0, NULL, 0, 0, ""},
};

static NSMutableData *makeData(void)
{
	return [NSMutableData dataWithBytes:"abcdefghij" length:10];
}

static void readable(NSData *d, char *out, size_t cap)
{
	const unsigned char *p = [d bytes];
	size_t n = [d length] < cap - 1 ? [d length] : cap - 1;
	for (size_t i = 0; i < n; i++)
		out[i] = p[i] ? p[i] : '.';
	out[n] = 0;
}

// Runs one case in the child; returns 0 on pass.
static int runCase(const Case *c)
{
	NSMutableData *d = makeData();
	NSRange r = NSMakeRange(c->loc, c->len);
	char got[64] = {0};
	BOOL raised = NO;
	NSString *excName = nil;

	@try {
		switch (c->op) {
		case R3:
			[d replaceBytesInRange:r withBytes:c->rep length:c->replen];
			break;
		case R2:
			[d replaceBytesInRange:r withBytes:c->rep];
			break;
		case RESET:
			[d resetBytesInRange:r];
			break;
		case SUBDATA: {
			NSData *s = [d subdataWithRange:r];
			readable(s, got, sizeof got);
			break;
		}
		case GETBYTES: {
			char buf[16];
			memset(buf, 0, sizeof buf);
			[d getBytes:buf range:r];
			memcpy(got, buf, c->len < 15 ? c->len : 15);
			break;
		}
		case CFREPLACE:
			CFDataReplaceBytes((CFMutableDataRef)d, CFRangeMake(c->loc, c->len), (const UInt8 *)c->rep, c->replen);
			break;
		case CFDELETE:
			CFDataDeleteBytes((CFMutableDataRef)d, CFRangeMake(c->loc, c->len));
			break;
		case SETLEN_HUGE:
			[d setLength:BIG - 4096];
			break;
		case APPEND_HUGE:
			[d appendBytes:"X" length:BIG - 4096];
			break;
		}
	} @catch (NSException *e) {
		raised = YES;
		excName = [e name];
	}

	if (c->raises == 2) {
		// Any exception is acceptable, but the data must be unmodified.
		readable(d, got, sizeof got);
		if (!raised || strcmp(got, "abcdefghij") != 0 || [d length] != 10) {
			printf("  raised=%d, data \"%s\" length %lu\n", raised, got, (unsigned long)[d length]);
			return 1;
		}
		return 0;
	}
	if (c->raises) {
		if (!raised) {
			printf("  expected NSRangeException, none raised\n");
			return 1;
		}
		if (![excName isEqualToString:NSRangeException]) {
			printf("  raised %s, expected NSRangeException\n", [excName UTF8String]);
			return 1;
		}
		// The data must be unmodified.
		readable(d, got, sizeof got);
		if (strcmp(got, "abcdefghij") != 0) {
			printf("  data modified by the failed call: \"%s\"\n", got);
			return 1;
		}
		return 0;
	}

	if (raised) {
		printf("  unexpected %s\n", [excName UTF8String]);
		return 1;
	}
	if (c->op == SUBDATA || c->op == GETBYTES) {
		if (c->op == GETBYTES) {
			for (NSUInteger i = 0; i < c->len && i < 15; i++)
				if (!got[i]) got[i] = '.';
		}
		if (strcmp(got, c->expect) != 0) {
			printf("  got \"%s\", expected \"%s\"\n", got, c->expect);
			return 1;
		}
		return 0;
	}
	readable(d, got, sizeof got);
	if (strcmp(got, c->expect) != 0 || [d length] != strlen(c->expect)) {
		printf("  got \"%s\" (length %lu), expected \"%s\"\n", got, (unsigned long)[d length], c->expect);
		return 1;
	}
	return 0;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	int failures = 0;
	size_t n = sizeof cases / sizeof cases[0];

	for (size_t i = 0; i < n; i++) {
		fflush(stdout);
		pid_t pid = fork();
		if (pid == 0) {
			NSAutoreleasePool *p = [[NSAutoreleasePool alloc] init];
			int rc = runCase(&cases[i]);
			[p release];
			fflush(stdout);
			_exit(rc);
		}
		int st = 0;
		waitpid(pid, &st, 0);
		if (WIFSIGNALED(st)) {
			printf("FAIL: %s: crashed with signal %d\n", cases[i].name, WTERMSIG(st));
			failures++;
		} else if (WEXITSTATUS(st)) {
			printf("FAIL: %s\n", cases[i].name);
			failures++;
		}
	}

	if (failures) {
		printf("FAIL: %d of %zu cases\n", failures, n);
		return 1;
	}
	printf("PASS: %zu cases\n", n);
	[pool release];
	return 0;
}
