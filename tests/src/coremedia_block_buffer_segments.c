// CFLAGS: -DDARLING=1 -framework CoreMedia -framework CoreFoundation
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// Block buffers made of several memory blocks and references to other buffers. Outside
// "#ifdef DARLING" the expected values follow Apple's documentation:
// https://developer.apple.com/documentation/coremedia/cmblockbuffer-api
// or what a small public-API program measured on macOS 26.7.3 (25G342), a GitHub-hosted Mac:
// https://github.com/cristim/darling/actions/runs/51292612550
// Inside it they are Darling's own choices, which were not measured or differ from macOS.
// Prints PASS when everything holds; the exit code is the number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define EXPECT(condition) \
	do { \
		if (!(condition)) { \
			printf("FAIL line %d: %s\n", __LINE__, #condition); \
			failures++; \
		} \
	} while (0)

static int allocations, frees;

static void *countingAlloc(void *refCon, size_t size)
{
	allocations++;
	return malloc(size);
}

static void countingFree(void *refCon, void *block, size_t size)
{
	frees++;
	free(block);
}

static int holds(CMBlockBufferRef buffer, const char *bytes)
{
	char copy[64];
	size_t length = strlen(bytes);
	// copying nothing is an error
	return CMBlockBufferGetDataLength(buffer) == length
		&& (length == 0 || (CMBlockBufferCopyDataBytes(buffer, 0, length, copy) == kCMBlockBufferNoErr
			&& memcmp(copy, bytes, length) == 0));
}

static void test_segments(void)
{
	static char data[] = "abcdefgh";
	CMBlockBufferRef source = NULL, frame = NULL, part = NULL, copy = NULL;
	char temporary[16], *pointer = NULL;
	size_t atOffset = 0, total = 0;

	EXPECT(CMBlockBufferCreateEmpty(NULL, 0, 0, &frame) == kCMBlockBufferNoErr && frame != NULL);
	if (frame == NULL)
		return;
	EXPECT(CMBlockBufferGetDataLength(frame) == 0);
	EXPECT(CMBlockBufferIsEmpty(frame));
	EXPECT(CMBlockBufferGetDataPointer(frame, 0, NULL, NULL, &pointer) == kCMBlockBufferBadOffsetParameterErr);
	EXPECT(CMBlockBufferAssureBlockMemory(frame) == kCMBlockBufferEmptyBBufErr);
	EXPECT(CMBlockBufferReplaceDataBytes("x", frame, 0, 0) == kCMBlockBufferBadLengthParameterErr);
	EXPECT(!CMBlockBufferIsRangeContiguous(frame, 0, 0));

	// a block that is not yet allocated counts, and replacing bytes allocates it
	EXPECT(CMBlockBufferAppendMemoryBlock(frame, NULL, 4, NULL, NULL, 0, 4, 0) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferGetDataLength(frame) == 4 && !CMBlockBufferIsEmpty(frame));
	EXPECT(CMBlockBufferReplaceDataBytes("WXYZ", frame, 0, 4) == kCMBlockBufferNoErr);

	EXPECT(CMBlockBufferCreateWithMemoryBlock(NULL, data, 8, kCFAllocatorNull, NULL, 0, 8, 0, &source) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferAppendBufferReference(frame, source, 2, 4, 0) == kCMBlockBufferNoErr);
	EXPECT(holds(frame, "WXYZcdef"));

	EXPECT(CMBlockBufferGetDataPointer(frame, 0, &atOffset, &total, &pointer) == kCMBlockBufferNoErr);
	EXPECT(atOffset == 4 && total == 8);
	EXPECT(CMBlockBufferGetDataPointer(frame, 5, &atOffset, NULL, &pointer) == kCMBlockBufferNoErr);
	EXPECT(atOffset == 3 && pointer == data + 3);
	EXPECT(CMBlockBufferIsRangeContiguous(frame, 0, 4));
	EXPECT(CMBlockBufferIsRangeContiguous(frame, 4, 0));
	EXPECT(!CMBlockBufferIsRangeContiguous(frame, 0, 8));
	EXPECT(!CMBlockBufferIsRangeContiguous(frame, 0, 0));
	EXPECT(!CMBlockBufferIsRangeContiguous(frame, 3, 2));

	EXPECT(CMBlockBufferAccessDataBytes(frame, 4, 4, temporary, &pointer) == kCMBlockBufferNoErr);
	EXPECT(pointer == data + 2);
	EXPECT(CMBlockBufferAccessDataBytes(frame, 2, 4, temporary, &pointer) == kCMBlockBufferNoErr);
	EXPECT(pointer == temporary && memcmp(temporary, "YZcd", 4) == 0);
	pointer = temporary;
	EXPECT(CMBlockBufferAccessDataBytes(frame, 6, 4, temporary, &pointer) != kCMBlockBufferNoErr);
	EXPECT(pointer == NULL);

	// replacing across two blocks writes through the reference
	EXPECT(CMBlockBufferReplaceDataBytes("1234", frame, 2, 4) == kCMBlockBufferNoErr);
	EXPECT(holds(frame, "WX1234ef") && strcmp(data, "ab34efgh") == 0);
	EXPECT(CMBlockBufferReplaceDataBytes("1234", frame, 6, 4) != kCMBlockBufferNoErr);
	EXPECT(holds(frame, "WX1234ef"));

	EXPECT(CMBlockBufferCreateWithBufferReference(NULL, frame, 2, 4, 0, &part) == kCMBlockBufferNoErr);
	EXPECT(holds(part, "1234"));

	EXPECT(CMBlockBufferCreateContiguous(NULL, frame, NULL, NULL, 2, 4, 0, &copy) == kCMBlockBufferNoErr);
	EXPECT(holds(copy, "1234") && CMBlockBufferIsRangeContiguous(copy, 0, 4));
	if (copy != NULL)
		CFRelease(copy);
	copy = NULL;
	EXPECT(CMBlockBufferCreateContiguous(NULL, frame, NULL, NULL, 4, 0, kCMBlockBufferAlwaysCopyDataFlag, &copy)
		== kCMBlockBufferNoErr);
	EXPECT(holds(copy, "34ef"));
	EXPECT(CMBlockBufferGetDataPointer(copy, 0, NULL, NULL, &pointer) == kCMBlockBufferNoErr && pointer != data + 2);
	if (copy != NULL)
		CFRelease(copy);

	// a length of 0 appends the rest of the target
	EXPECT(CMBlockBufferAppendBufferReference(frame, source, 6, 0, 0) == kCMBlockBufferNoErr);
	EXPECT(holds(frame, "WX1234efgh"));

	CMBlockBufferRef empty = NULL, other = NULL;
	EXPECT(CMBlockBufferCreateEmpty(NULL, 4, 0, &empty) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferCopyDataBytes(source, 0, 0, temporary) == kCMBlockBufferBadLengthParameterErr);
	EXPECT(CMBlockBufferAppendMemoryBlock(frame, data, 4, kCFAllocatorNull, NULL, 0, 0, 0)
		== kCMBlockBufferBadLengthParameterErr);
	EXPECT(CMBlockBufferAppendBufferReference(frame, empty, 0, 0, 0) == kCMBlockBufferEmptyBBufErr);
	EXPECT(CMBlockBufferAppendBufferReference(frame, source, 8, 0, 0) == kCMBlockBufferBadOffsetParameterErr);
	EXPECT(CMBlockBufferAppendBufferReference(frame, source, 4, 8, 0) == kCMBlockBufferBadLengthParameterErr);
	EXPECT(CMBlockBufferCreateWithBufferReference(NULL, source, 4, 8, 0, &other)
		== kCMBlockBufferBadLengthParameterErr && other == NULL);
	EXPECT(CMBlockBufferCreateWithBufferReference(NULL, empty, 0, 0, kCMBlockBufferPermitEmptyReferenceFlag, &other)
		== kCMBlockBufferBadLengthParameterErr && other == NULL);
	EXPECT(CMBlockBufferCreateContiguous(NULL, empty, NULL, NULL, 0, 0, 0, &other) == kCMBlockBufferEmptyBBufErr);
	EXPECT(CMBlockBufferAccessDataBytes(source, 0, 0, temporary, &pointer) == kCMBlockBufferBadLengthParameterErr);
	EXPECT(CMBlockBufferAccessDataBytes(source, 0, 4, NULL, &pointer) == kCMBlockBufferBadPointerParameterErr);
	EXPECT(holds(frame, "WX1234efgh"));

	// the custom block source is not looked at when nothing is copied
	CMBlockBufferCustomBlockSource wrong = { 7, countingAlloc, countingFree, NULL };
	EXPECT(CMBlockBufferCreateContiguous(NULL, source, NULL, &wrong, 0, 8, 0, &other) == kCMBlockBufferNoErr);
	if (other != NULL)
		CFRelease(other);

	// blocks that are adjacent in memory are still two
	other = NULL;
	EXPECT(CMBlockBufferCreateWithMemoryBlock(NULL, data, 4, kCFAllocatorNull, NULL, 0, 4, 0, &other) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferAppendMemoryBlock(other, data + 4, 4, kCFAllocatorNull, NULL, 0, 4, 0) == kCMBlockBufferNoErr);
	EXPECT(!CMBlockBufferIsRangeContiguous(other, 0, 8));
	if (other != NULL)
		CFRelease(other);

	// a reference to data that is not there yet
	other = NULL;
	EXPECT(CMBlockBufferCreateWithBufferReference(NULL, empty, 0, 4, kCMBlockBufferPermitEmptyReferenceFlag, &other)
		== kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferGetDataLength(other) == 4 && !CMBlockBufferIsEmpty(other));
	EXPECT(CMBlockBufferGetDataPointer(other, 0, NULL, NULL, &pointer) == kCMBlockBufferBadOffsetParameterErr);
	EXPECT(CMBlockBufferCopyDataBytes(other, 0, 4, temporary) == kCMBlockBufferBadOffsetParameterErr);
	EXPECT(CMBlockBufferReplaceDataBytes("1234", other, 0, 4) == kCMBlockBufferBadOffsetParameterErr);
	EXPECT(CMBlockBufferAssureBlockMemory(other) == kCMBlockBufferEmptyBBufErr);
	EXPECT(CMBlockBufferAppendMemoryBlock(empty, data, 8, kCFAllocatorNull, NULL, 0, 8, 0) == kCMBlockBufferNoErr);
	EXPECT(holds(other, "ab34"));
	if (other != NULL)
		CFRelease(other);
	CFRelease(empty);

#ifdef DARLING
	// no cycles, although macOS accepts them: neither itself nor a buffer that refers to it
	other = NULL;
	EXPECT(CMBlockBufferAppendBufferReference(frame, frame, 0, 4, 0) == kCMBlockBufferBadPointerParameterErr);
	EXPECT(CMBlockBufferAppendBufferReference(source, part, 0, 2, 0) == kCMBlockBufferBadPointerParameterErr);
	EXPECT(CMBlockBufferCreateWithBufferReference(NULL, source, 0, 0, kCMBlockBufferDontOptimizeDepthFlag, &other)
		== kCMBlockBufferNoErr && holds(other, "ab34efgh"));
	EXPECT(CMBlockBufferAppendBufferReference(source, other, 0, 2, 0) == kCMBlockBufferBadPointerParameterErr);
	if (other != NULL)
		CFRelease(other);
#endif

	CFRelease(part);
	CFRelease(frame);
	CFRelease(source);
}

static void *failingAlloc(void *refCon, size_t size)
{
	return NULL;
}

static void test_failed_appends(void)
{
	static char data[] = "abcd";
	CMBlockBufferCustomBlockSource failing = { kCMBlockBufferCustomBlockSourceVersion, failingAlloc, countingFree, NULL };
	CMBlockBufferCustomBlockSource wrong = { 7, countingAlloc, countingFree, NULL };
	CMBlockBufferRef buffer = NULL;
	allocations = frees = 0;

	EXPECT(CMBlockBufferCreateWithMemoryBlock(NULL, data, 4, kCFAllocatorNull, NULL, 0, 4, 0, &buffer) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferAppendMemoryBlock(buffer, NULL, 4, NULL, &failing, 0, 4, kCMBlockBufferAssureMemoryNowFlag)
		== kCMBlockBufferBlockAllocationFailedErr);
	EXPECT(CMBlockBufferAppendMemoryBlock(buffer, data, 4, NULL, &wrong, 0, 4, 0) == kCMBlockBufferBadCustomBlockSourceErr);
	EXPECT(CMBlockBufferAppendMemoryBlock(buffer, data, 0, NULL, &failing, 0, 0, 0) == kCMBlockBufferBadLengthParameterErr);
	failing.AllocateBlock = NULL;
	CMBlockBufferRef other = NULL;
	EXPECT(CMBlockBufferCreateWithMemoryBlock(NULL, NULL, 4, NULL, &failing, 0, 4, 0, &other)
		== kCMBlockBufferBadCustomBlockSourceErr && other == NULL);
	EXPECT(holds(buffer, "abcd"));
	CFRelease(buffer);
	EXPECT(allocations == 0 && frees == 0 && strcmp(data, "abcd") == 0);
}

#ifdef DARLING
// only the buffers that the new references target can close a cycle
static void test_part_without_cycle(void)
{
	static char first[] = "ab", second[] = "cd";
	CMBlockBufferRef x = NULL, z = NULL, both = NULL;

	EXPECT(CMBlockBufferCreateWithMemoryBlock(NULL, first, 2, kCFAllocatorNull, NULL, 0, 2, 0, &x) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferCreateWithMemoryBlock(NULL, second, 2, kCFAllocatorNull, NULL, 0, 2, 0, &z) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferCreateWithBufferReference(NULL, x, 0, 2, 0, &both) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferAppendBufferReference(both, z, 0, 2, 0) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferAppendBufferReference(x, both, 2, 2, 0) == kCMBlockBufferNoErr);
	EXPECT(holds(x, "abcd"));
	// ranges that only refer to other buffers may also be appended to their own buffer
	EXPECT(CMBlockBufferAppendBufferReference(both, both, 0, 4, 0) == kCMBlockBufferNoErr);
	EXPECT(holds(both, "abcdabcd"));
	CFRelease(both);
	CFRelease(x);
	CFRelease(z);
}

static int samples;

static OSStatus takeSample(CMSampleBufferRef sample, CMItemCount index, void *refcon)
{
	static const char *const expected[] = { "abc", "", "de" };
	CMBlockBufferRef data = CMSampleBufferGetDataBuffer(sample);
	EXPECT(data != NULL && holds(data, expected[index]));
	samples++;
	return noErr;
}

// samples that lie across blocks, one of them without bytes. Without timing they are refused, as macOS
// does.
static void test_each_sample(void)
{
	static char first[] = "ab", second[] = "cde";
	size_t sizes[3] = { 3, 0, 2 };
	CMBlockBufferRef buffer = NULL;
	CMSampleBufferRef sampleBuffer = NULL;

	EXPECT(CMBlockBufferCreateWithMemoryBlock(NULL, first, 2, kCFAllocatorNull, NULL, 0, 2, 0, &buffer) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferAppendMemoryBlock(buffer, second, 3, kCFAllocatorNull, NULL, 0, 3, 0) == kCMBlockBufferNoErr);
	EXPECT(CMSampleBufferCreate(NULL, buffer, true, NULL, NULL, NULL, 3, 0, NULL, 3, sizes, &sampleBuffer) == noErr);
	EXPECT(CMSampleBufferCallForEachSample(sampleBuffer, takeSample, NULL)
		== kCMSampleBufferError_BufferHasNoSampleTimingInfo);
	CFRelease(sampleBuffer);
	const CMSampleTimingInfo timing = { CMTimeMake(1, 30), kCMTimeZero, kCMTimeInvalid };
	EXPECT(CMSampleBufferCreate(NULL, buffer, true, NULL, NULL, NULL, 3, 1, &timing, 3, sizes, &sampleBuffer) == noErr);
	EXPECT(CMSampleBufferCallForEachSample(sampleBuffer, takeSample, NULL) == noErr);
	EXPECT(samples == 3);
	CFRelease(sampleBuffer);
	CFRelease(buffer);
}
#endif

static void test_ownership(void)
{
	CMBlockBufferCustomBlockSource custom = { kCMBlockBufferCustomBlockSourceVersion, countingAlloc, countingFree, NULL };
	CMBlockBufferRef owner = NULL, reference = NULL;

	EXPECT(CMBlockBufferCreateEmpty(NULL, 0, 0, &owner) == kCMBlockBufferNoErr);
	if (owner == NULL)
		return;
	EXPECT(CMBlockBufferAppendMemoryBlock(owner, NULL, 8, NULL, &custom, 0, 8, kCMBlockBufferAssureMemoryNowFlag)
		== kCMBlockBufferNoErr);
	EXPECT(allocations == 1);
	EXPECT(CMBlockBufferFillDataBytes('q', owner, 0, 8) == kCMBlockBufferNoErr);
	EXPECT(CMBlockBufferCreateWithBufferReference(NULL, owner, 1, 3, 0, &reference) == kCMBlockBufferNoErr);
	CFRelease(owner);
	EXPECT(frees == 0);
	EXPECT(holds(reference, "qqq"));
	CFRelease(reference);
	EXPECT(allocations == 1 && frees == 1);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	test_segments();
	test_ownership();
	test_failed_appends();
#ifdef DARLING
	test_part_without_cycle();
	test_each_sample();
#endif
	EXPECT(CMBlockBufferIsEmpty(NULL));
	EXPECT(!CMBlockBufferIsRangeContiguous(NULL, 0, 0));
	if (failures == 0)
		printf("PASS\n");
	return failures;
}
