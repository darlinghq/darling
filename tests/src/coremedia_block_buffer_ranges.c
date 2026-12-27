// CFLAGS: -framework CoreMedia -framework CoreFoundation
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

// The errors of CMBlockBuffer functions for ranges that are empty, start past the end, or reach past it.
// Apple's documentation only names the error codes; which one a range gets was measured on macOS 26.7.3 (arm64).
// Prints PASS when everything holds; the exit code is the number of failed checks.

#include <CoreMedia/CMBlockBuffer.h>
#include <stdio.h>

enum {
	badOffset = kCMBlockBufferBadOffsetParameterErr,
	badLength = kCMBlockBufferBadLengthParameterErr,
	empty = kCMBlockBufferEmptyBBufErr,
};

static int failures;

static void expect(const char *call, size_t offset, size_t length, OSStatus status, OSStatus expected)
{
	if (status != expected) {
		printf("FAIL %s of %zd bytes at %zd: %d, not %d\n", call, length, offset, (int)status, (int)expected);
		failures++;
	}
}

static const struct {
	size_t offset, length;
	OSStatus copy, fill, create;	// copy is also the error of replace and of access, create that of append
	OSStatus copyEmpty, accessEmpty;
} ranges[] = {
	{ 0, 0, badLength, 0, badLength, badLength, badLength },
	{ 0, 8, 0, 0, 0, empty, badOffset },
	{ 0, 9, badLength, badLength, badLength, empty, badOffset },
	{ 3, 0, badLength, 0, badLength, badLength, badLength },
	{ 7, 2, badLength, badLength, badLength, empty, badOffset },
	{ 8, 0, badLength, badOffset, badLength, badLength, badLength },
	{ 8, 1, badOffset, badOffset, badOffset, empty, badOffset },
	{ 9, 0, badLength, badOffset, badLength, badLength, badLength },
	{ 9, 1, badOffset, badOffset, badOffset, empty, badOffset },
	{ -1, 4, badOffset, badOffset, badOffset, empty, badOffset },
};

int main(void)
{
	CMBlockBufferRef buffer = NULL, none = NULL;
	char bytes[16] = { 0 }, *pointer;
	if (CMBlockBufferCreateWithMemoryBlock(NULL, NULL, 8, NULL, NULL, 0, 8, kCMBlockBufferAssureMemoryNowFlag,
			&buffer) != 0 || CMBlockBufferCreateEmpty(NULL, 0, 0, &none) != 0) {
		printf("FAIL: no buffers\n");
		return 1;
	}
	for (size_t i = 0; i < sizeof(ranges) / sizeof(ranges[0]); i++) {
		size_t offset = ranges[i].offset, length = ranges[i].length;
		expect("copy", offset, length, CMBlockBufferCopyDataBytes(buffer, offset, length, bytes), ranges[i].copy);
		expect("replace", offset, length, CMBlockBufferReplaceDataBytes(bytes, buffer, offset, length), ranges[i].copy);
		expect("access", offset, length, CMBlockBufferAccessDataBytes(buffer, offset, length, bytes, &pointer),
			ranges[i].copy);
		expect("fill", offset, length, CMBlockBufferFillDataBytes(0, buffer, offset, length), ranges[i].fill);

		expect("empty copy", offset, length, CMBlockBufferCopyDataBytes(none, offset, length, bytes),
			ranges[i].copyEmpty);
		expect("empty replace", offset, length, CMBlockBufferReplaceDataBytes(bytes, none, offset, length),
			ranges[i].copyEmpty);
		expect("empty access", offset, length, CMBlockBufferAccessDataBytes(none, offset, length, bytes, &pointer),
			ranges[i].accessEmpty);
		expect("empty fill", offset, length, CMBlockBufferFillDataBytes(0, none, offset, length), empty);

		CMBlockBufferRef made = NULL;
		expect("create", offset, length, CMBlockBufferCreateWithMemoryBlock(NULL, NULL, 8, NULL, NULL, offset, length,
			0, &made), ranges[i].create);
		if (made != NULL)
			CFRelease(made);
		if (CMBlockBufferCreateEmpty(NULL, 0, 0, &made) == 0) {
			expect("append", offset, length, CMBlockBufferAppendMemoryBlock(made, NULL, 8, NULL, NULL, offset, length,
				0), ranges[i].create);
			CFRelease(made);
		}
	}
	CFRelease(buffer);
	CFRelease(none);
	if (failures == 0)
		printf("PASS\n");
	return failures;
}
