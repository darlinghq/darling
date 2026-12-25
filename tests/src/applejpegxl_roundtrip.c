// SPDX-License-Identifier: GPL-3.0-or-later
// Guest test of AppleJPEGXL.framework: the version functions, a lossless 4x4 RGBA round trip and a lossy
// 32x32 RGB one, on the threaded runner. A copy from the dyld shared cache has the same path, so an image
// with MH_DYLIB_IN_CACHE fails the test.
// CFLAGS: -Isrc/private-frameworks/AppleJPEGXL/include -Isrc/external/libjxl/lib/include -F/System/Library/PrivateFrameworks -framework AppleJPEGXL
#include <dlfcn.h>
#include <jxl/decode.h>
#include <jxl/encode.h>
#include <jxl/thread_parallel_runner.h>
#include <mach-o/loader.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NAME "applejpegxl-roundtrip"

#ifndef MH_DYLIB_IN_CACHE
#define MH_DYLIB_IN_CACHE 0x80000000u
#endif

static void check(int ok, const char *what)
{
	if (ok)
		return;
	printf("FAIL: " NAME ": %s\n", what);
	exit(1);
}

// Encodes and decodes an sRGB image with 8 bits per sample; lossless keeps the samples, otherwise distance 1.
static void round_trip(void *runner, uint32_t side, uint32_t channels, int lossless, const uint8_t *pixels,
	uint8_t *decoded)
{
	const size_t bytes = (size_t)side * side * channels;
	const JxlPixelFormat format = {channels, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0};
	static uint8_t data[1 << 16];

	JxlEncoder *enc = JxlEncoderCreate(NULL);
	check(enc && JxlEncoderSetParallelRunner(enc, JxlThreadParallelRunner, runner) == JXL_ENC_SUCCESS, "encoder");
	JxlBasicInfo info;
	JxlEncoderInitBasicInfo(&info);
	info.xsize = info.ysize = side;
	if (channels == 4) {
		info.alpha_bits = 8;
		info.num_extra_channels = 1;
	}
	info.uses_original_profile = lossless ? JXL_TRUE : JXL_FALSE; // lossy goes through XYB
	check(JxlEncoderSetBasicInfo(enc, &info) == JXL_ENC_SUCCESS, "set basic info");
	JxlColorEncoding color;
	JxlColorEncodingSetToSRGB(&color, JXL_FALSE);
	check(JxlEncoderSetColorEncoding(enc, &color) == JXL_ENC_SUCCESS, "set colour");
	JxlEncoderFrameSettings *settings = JxlEncoderFrameSettingsCreate(enc, NULL);
	if (lossless)
		check(JxlEncoderSetFrameLossless(settings, JXL_TRUE) == JXL_ENC_SUCCESS, "lossless");
	else
		check(JxlEncoderSetFrameDistance(settings, 1.0f) == JXL_ENC_SUCCESS, "distance");
	check(JxlEncoderAddImageFrame(settings, &format, pixels, bytes) == JXL_ENC_SUCCESS, "add frame");
	JxlEncoderCloseInput(enc);
	uint8_t *next = data;
	size_t avail = sizeof data;
	check(JxlEncoderProcessOutput(enc, &next, &avail) == JXL_ENC_SUCCESS, "encode");
	size_t size = (size_t)(next - data);
	JxlEncoderDestroy(enc);
	JxlSignature signature = JxlSignatureCheck(data, size);
	check(signature == JXL_SIG_CODESTREAM || signature == JXL_SIG_CONTAINER, "signature");

	JxlDecoder *dec = JxlDecoderCreate(NULL);
	check(dec && JxlDecoderSubscribeEvents(dec, JXL_DEC_FULL_IMAGE) == JXL_DEC_SUCCESS, "decoder");
	check(JxlDecoderSetParallelRunner(dec, JxlThreadParallelRunner, runner) == JXL_DEC_SUCCESS, "decoder runner");
	check(JxlDecoderSetInput(dec, data, size) == JXL_DEC_SUCCESS, "input");
	JxlDecoderCloseInput(dec);
	check(JxlDecoderProcessInput(dec) == JXL_DEC_NEED_IMAGE_OUT_BUFFER, "need buffer");
	check(JxlDecoderSetImageOutBuffer(dec, &format, decoded, bytes) == JXL_DEC_SUCCESS, "set buffer");
	check(JxlDecoderProcessInput(dec) == JXL_DEC_FULL_IMAGE, "decode");
	JxlDecoderDestroy(dec);
}

int main(void)
{
	Dl_info image;
	check(dladdr((const void *)JxlDecoderVersion, &image) && image.dli_fname, "dladdr");
	printf("LOADED: " NAME ": %s\n", image.dli_fname);
	fflush(stdout);
	check(!(((const struct mach_header *)image.dli_fbase)->flags & MH_DYLIB_IN_CACHE), "image is from the dyld cache");
	check(JxlDecoderVersion() == 13000 && JxlEncoderVersion() == 13000, "version is not 0.13.0");
	void *runner = JxlThreadParallelRunnerCreate(NULL, 2);
	check(runner != NULL, "runner");

	uint8_t pixels[4 * 4 * 4], decoded[sizeof pixels];
	for (size_t i = 0; i < sizeof pixels; i++)
		pixels[i] = (uint8_t)(i * 37 + 11);
	round_trip(runner, 4, 4, 1, pixels, decoded);
	check(!memcmp(pixels, decoded, sizeof pixels), "lossless pixels differ");

	static uint8_t smooth[32 * 32 * 3], lossy[sizeof smooth];
	for (size_t i = 0; i < sizeof smooth; i++) {
		size_t x = i / 3 % 32, y = i / 3 / 32, c = i % 3;
		smooth[i] = (uint8_t)(c == 0 ? 40 + 5 * x : c == 1 ? 40 + 5 * y : 200 - 2 * (x + y));
	}
	round_trip(runner, 32, 3, 0, smooth, lossy);
	unsigned long total = 0;
	int worst = 0;
	for (size_t i = 0; i < sizeof smooth; i++) {
		int error = abs((int)lossy[i] - (int)smooth[i]);
		total += error;
		if (error > worst)
			worst = error;
	}
	printf("lossy: mean error %.2f, worst %d\n", (double)total / sizeof smooth, worst);
	check(total <= 4 * sizeof smooth && worst <= 24, "lossy error too large");

	JxlThreadParallelRunnerDestroy(runner);
	printf("PASS: " NAME "\n");
	return 0;
}
