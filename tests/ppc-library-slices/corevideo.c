// Copyright (C) 2026 Lubos Dolezel

#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CVBuffer.h>
#include <CoreVideo/CVDisplayLink.h>
#include <CoreVideo/CVPixelBuffer.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static volatile int frames;

static CVReturn frame(CVDisplayLinkRef link, const CVTimeStamp* now, const CVTimeStamp* output,
	CVOptionFlags flags_in, CVOptionFlags* flags_out, void* context)
{
	if (context == &frames && now->hostTime != 0 && output->hostTime > now->hostTime)
		frames++;
	return kCVReturnSuccess;
}

static int check_frames(CVDisplayLinkRef link)
{
	if (CVDisplayLinkSetOutputCallback(link, frame, (void*)&frames) != kCVReturnSuccess ||
		CVDisplayLinkStart(link) != kCVReturnSuccess)
		return 0;
	for (int i = 0; i < 500 && frames < 3; i++)
		usleep(10000);
	return CVDisplayLinkStop(link) == kCVReturnSuccess && frames >= 3;
}

struct format_test {
	OSType format;
	size_t bytes_per_pixel;
};

static int check_format(const struct format_test* test)
{
	CVPixelBufferRef buffer = NULL;
	if (CVPixelBufferCreate(kCFAllocatorDefault, 3, 2, test->format, NULL, &buffer) != kCVReturnSuccess || !buffer)
		return 0;

	size_t bytes_per_row = CVPixelBufferGetBytesPerRow(buffer);
	if (bytes_per_row < 3 * test->bytes_per_pixel || CVPixelBufferGetPlaneCount(buffer) != 0 ||
		CVPixelBufferLockBaseAddress(buffer, 0) != kCVReturnSuccess) {
		CVPixelBufferRelease(buffer);
		return 0;
	}

	uint8_t expected[4] = { 0x11, 0x42, 0x73, 0xa4 };
	uint8_t* pixel = (uint8_t*)CVPixelBufferGetBaseAddress(buffer) + bytes_per_row + test->bytes_per_pixel;
	memcpy(pixel, expected, test->bytes_per_pixel);
	int correct = memcmp(pixel, expected, test->bytes_per_pixel) == 0;
	CVPixelBufferUnlockBaseAddress(buffer, 0);

	CVBufferSetAttachment(buffer, CFSTR("test-key"), CFSTR("test-value"), kCVAttachmentMode_ShouldPropagate);
	CVAttachmentMode mode = kCVAttachmentMode_ShouldNotPropagate;
	CFTypeRef value = CVBufferGetAttachment(buffer, CFSTR("test-key"), &mode);
	correct = correct && value && CFEqual(value, CFSTR("test-value")) && mode == kCVAttachmentMode_ShouldPropagate;
	CVPixelBufferRelease(buffer);
	return correct;
}

int main(void)
{
	static const struct format_test formats[] = {
		{ kCVPixelFormatType_32ARGB, 4 },
		{ kCVPixelFormatType_32BGRA, 4 },
		{ kCVPixelFormatType_24RGB, 3 },
		{ kCVPixelFormatType_422YpCbCr8, 2 }
	};
	for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
		if (!check_format(&formats[i]))
			return 1;
	}

	CVDisplayLinkRef display_link = NULL;
	if (CVDisplayLinkCreateWithActiveCGDisplays(&display_link) != kCVReturnSuccess || !display_link)
		return 1;
	if (!check_frames(display_link))
		return 1;
	CVDisplayLinkRelease(display_link);
	puts("PASS");
	return 0;
}
