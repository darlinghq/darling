/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The libavutil and libavformat functions of Darling's FFmpeg wrappers (/usr/lib/native) that take a va_list, a
// FILE or a log callback. On an ARM64 guest these go through mldr's host-library bridge, whose descriptions cannot
// pass those types (the two C libraries define them differently); on x86_64 the same calls are native and give the
// same results, except for the FILE: the host's C library cannot write to a FILE of Darwin's, so av_hex_dump() is
// checked on ARM64 only, where the bridge writes to the FILE's descriptor.
// av_log() gets no variadic arguments here: Darling's code passes those to host functions in registers, as AAPCS64
// on Linux has them, not on the stack as Darwin's convention does (see read_variadic in emu_arm64_hostcall.c).
//   guest-cc.sh -o ffmpeg_log_bridge tests/src/ffmpeg_log_bridge.c \
//       <prefix>/usr/lib/native/libavutil.dylib <prefix>/usr/lib/native/libavformat.dylib
//   ./ffmpeg_log_bridge
// Exits 0 if everything passed, 77 if the host has no FFmpeg, 1 on failure.

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int darling_avutil_available(void);
int darling_avformat_available(void);

void av_log(void* avcl, int level, const char* fmt, ...);
void av_vlog(void* avcl, int level, const char* fmt, va_list vl);
void av_log_set_level(int level);
void av_log_set_callback(void (*callback)(void*, int, const char*, va_list));
void av_log_default_callback(void* avcl, int level, const char* fmt, va_list vl);
int av_log_format_line2(void* ptr, int level, const char* fmt, va_list vl, char* line, int line_size,
	int* print_prefix);
void av_hex_dump(FILE* f, const unsigned char* buf, int size);

#define AV_LOG_QUIET -8
#define AV_LOG_ERROR 16
#define AV_LOG_INFO 32

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static char received[256];
static int receivedLevel;
static int calls;

static void callback(void* avcl, int level, const char* fmt, va_list vl)
{
	(void)avcl;
	receivedLevel = level;
	vsnprintf(received, sizeof(received), fmt, vl);
	calls++;
}

static void vlog(int level, const char* fmt, ...)
{
	va_list vl;
	va_start(vl, fmt);
	av_vlog(NULL, level, fmt, vl);
	va_end(vl);
}

static int formatLine(char* line, int size, const char* fmt, ...)
{
	va_list vl;
	va_start(vl, fmt);
	int prefix = 1;
	const int length = av_log_format_line2(NULL, AV_LOG_INFO, fmt, vl, line, size, &prefix);
	va_end(vl);
	return length;
}

int main(void)
{
	if (!darling_avutil_available() || !darling_avformat_available()) {
		printf("SKIP: no host FFmpeg for this architecture\n");
		return 77;
	}
	av_log_set_level(AV_LOG_INFO);

	// A callback the program sets gets the messages av_log() and av_vlog() log, with their arguments.
	av_log_set_callback(callback);
	av_log(NULL, AV_LOG_ERROR, "plain text\n");
	CHECK(calls == 1 && receivedLevel == AV_LOG_ERROR && !strcmp(received, "plain text\n"),
		"av_log: %d call(s), level %d, \"%s\"", calls, receivedLevel, received);
	vlog(AV_LOG_INFO, "%s %d %.2f %c %lld %u\n", "text", -42, 2.5, 'x', 1LL << 40, 7u);
	CHECK(calls == 2 && receivedLevel == AV_LOG_INFO && !strcmp(received, "text -42 2.50 x 1099511627776 7\n"),
		"av_vlog: %d call(s), level %d, \"%s\"", calls, receivedLevel, received);

	// A line formatted from a va_list.
	char line[64];
	const int length = formatLine(line, sizeof(line), "%s=%d\n", "answer", 42);
	CHECK(length == 10 && !strcmp(line, "answer=42\n"), "av_log_format_line2: %d \"%s\"", length, line);

	// Back to the default callback, which writes to stderr: the program's callback gets nothing more.
	av_log_set_callback(av_log_default_callback);
	av_log_set_level(AV_LOG_QUIET);
	av_log(NULL, AV_LOG_ERROR, "not shown\n");
	CHECK(calls == 2, "the callback was called after the default one was set back");

#ifdef __arm64__
	// A hex dump into a FILE of the program's.
	char path[] = "/tmp/ffmpeg-log-bridge.XXXXXX";
	const int fd = mkstemp(path);
	FILE* f = fd >= 0 ? fdopen(fd, "w+") : NULL;
	CHECK(f != NULL, "cannot create %s", path);
	if (f) {
		static const unsigned char bytes[] = { 0xde, 0xad, 0xbe, 0xef };
		av_hex_dump(f, bytes, sizeof(bytes));
		fflush(f);
		rewind(f);
		char dump[256] = {0};
		const size_t read = fread(dump, 1, sizeof(dump) - 1, f);
		CHECK(read > 0 && strstr(dump, "de ad be ef"), "av_hex_dump wrote \"%s\"", dump);
		fclose(f);
		unlink(path);
	}
#endif

	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures ? 1 : 0;
}
