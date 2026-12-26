// Copyright (C) 2026 Lubos Dolezel
//
// OpenMovieFile and NewMovieFromFile with sound files: AIFF, AIFF-C and WAVE files become movies with one sound track whose samples are those
// of the file. The file type or the file name extension tells that a file is a sound file. The numbers were observed black-box on Mojave
// 10.14.4 (i386) with files made the same way.
#include <CoreServices/CoreServices.h>
#include <QuickTime/QuickTime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s line %d: %s\n", current, __LINE__, #cond); failures++; } } while (0)

static const char *current = "";
static char folder[] = "/tmp/qtsoundXXXXXX";
static UInt8 file[16384];
static size_t fileSize;

static void put(const void *data, size_t size) { memcpy(file + fileSize, data, size); fileSize += size; }
static void put4(const char *type) { put(type, 4); }
static void number(UInt32 v, int width, int little)
{
	for (int i = 0; i < width; i++)
		file[fileSize++] = (UInt8) (v >> 8 * (little ? i : width - 1 - i));
}
static UInt8 sampleByte(size_t i) { return (UInt8) (i * 7 + (i >> 8)); }

// 2000 frames at 44100 Hz
enum { kFrames = 2000 };

static void aiff(int channels, int bits, const char *compression, UInt32 frames)
{
	size_t bytes = (size_t) frames * channels * (bits / 8);
	fileSize = 0;
	put4("FORM"); number(4 + (compression ? 12 + 32 : 26) + 16 + (UInt32) bytes, 4, 0); put4(compression ? "AIFC" : "AIFF");
	if (compression) { put4("FVER"); number(4, 4, 0); number(0xA2805140, 4, 0); }
	put4("COMM"); number(compression ? 24 : 18, 4, 0); number(channels, 2, 0); number(frames, 4, 0); number(bits, 2, 0);
	put("\x40\x0e\xac\x44\0\0\0\0\0\0", 10);
	if (compression) { put4(compression); number(0, 2, 0); }
	put4("SSND"); number(8 + (UInt32) bytes, 4, 0); number(0, 4, 0); number(0, 4, 0);
	for (size_t i = 0; i < bytes; i++)
		file[fileSize++] = sampleByte(i);
}

static void wave(int channels, int bits)
{
	size_t bytes = (size_t) kFrames * channels * (bits / 8);
	fileSize = 0;
	put4("RIFF"); number(36 + (UInt32) bytes, 4, 1); put4("WAVE"); put4("fmt "); number(16, 4, 1); number(1, 2, 1); number(channels, 2, 1);
	number(44100, 4, 1); number(44100 * channels * bits / 8, 4, 1); number(channels * bits / 8, 2, 1); number(bits, 2, 1);
	put4("data"); number((UInt32) bytes, 4, 1);
	for (size_t i = 0; i < bytes; i++)
		file[fileSize++] = sampleByte(i);
}

static Movie open_movie(const char *name, const char *type, OSErr expected)
{
	char path[128];
	FSRef ref;
	FSSpec spec;
	short refNum = -1, id = 0;
	Movie movie = NULL;

	current = name;
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	FILE *f = fopen(path, "w");
	CHECK(f && fwrite(file, 1, fileSize, f) == fileSize);
	fclose(f);
	if (type) {
		char info[32] = { 0 };
		memcpy(info, type, 4);
		CHECK(setxattr(path, "com.apple.FinderInfo", info, sizeof(info), 0, 0) == 0);
	}
	CHECK(FSPathMakeRef((const UInt8 *) path, &ref, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) == noErr);
	CHECK(OpenMovieFile(&spec, &refNum, fsRdPerm) == noErr);
	OSErr error = NewMovieFromFile(&movie, refNum, &id, NULL, newMovieActive, NULL);
	CHECK(error == expected && (movie != NULL) == (expected == noErr) && id == 0);
	CloseMovieFile(refNum);
	unlink(path);
	return movie;
}

static void sound(const char *name, const char *type, OSType format, int channels, int bits, long frames)
{
	Movie movie = open_movie(name, type, noErr);
	if (!movie)
		return;
	CHECK(GetMovieTrackCount(movie) == 1 && GetMovieTimeScale(movie) == 600);
	CHECK(GetMovieDuration(movie) == frames * 600 / 44100);
	Track track = GetMovieIndTrackType(movie, 1, SoundMediaType, movieTrackMediaType);
	Media media = GetTrackMedia(track);
	CHECK(track && media && GetMediaSampleCount(media) == frames && GetMediaTimeScale(media) == 44100);
	CHECK(GetMediaDuration(media) == frames);

	SoundDescriptionHandle description = (SoundDescriptionHandle) NewHandle(0);
	GetMediaSampleDescription(media, 1, (SampleDescriptionHandle) description);
	CHECK(GetMoviesError() == noErr);
	CHECK((*description)->dataFormat == format && (*description)->numChannels == channels && (*description)->sampleSize == bits);
	CHECK((*description)->sampleRate == 44100u << 16);
	SoundDescriptionV1Ptr details = (SoundDescriptionV1Ptr) *description;
	CHECK(GetHandleSize((Handle) description) == 52 && (*description)->descSize == 52 && (*description)->version == 1);
	CHECK((*description)->compressionID == -1 && (*description)->packetSize == 0);
	CHECK(details->samplesPerPacket == 1 && details->bytesPerPacket == bits / 8);
	CHECK(details->bytesPerFrame == channels * bits / 8 && details->bytesPerSample == bits / 8);

	const long frameBytes = channels * bits / 8;
	Handle data = NewHandle(0);
	SInt32 size = 0, count = 0;
	TimeValue at = -1, duration = 0;
	CHECK(GetMediaSample(media, data, 400, &size, 100, &at, &duration, NULL, NULL, 0, &count, NULL) == noErr);
	CHECK(at == 100 && duration == 1 && size == 400 && count == 400 / frameBytes && GetHandleSize(data) == 400);
	for (long i = 0; i < 400; i++)
		if ((UInt8) (*data)[i] != sampleByte(100 * frameBytes + i)) {
			CHECK(!"the samples are those of the file");
			break;
		}
	// past the end there are no samples
	SInt32 index = 7;
	SInt16 flags = 7;
	CHECK(GetMediaSample(media, data, 0, &size, frames, &at, &duration, NULL, &index, 100, &count, &flags) == invalidTime);
	CHECK(size == 0 && at == 100 && duration == 0 && index == 0 && count == 0 && flags == 0 && GetHandleSize(data) == 400);
	DisposeHandle(data);
	DisposeHandle((Handle) description);
	DisposeMovie(movie);
}

int main(void)
{
	CHECK(mkdtemp(folder) != NULL);
	CHECK(EnterMovies() == noErr);

	aiff(1, 16, NULL, kFrames);
	sound("mono.aiff", NULL, 'twos', 1, 16, kFrames);
	sound("mono.aif", NULL, 'twos', 1, 16, kFrames);
	sound("CAPITALS.AIFF", NULL, 'twos', 1, 16, kFrames);
	sound("plain.aifc", NULL, 'twos', 1, 16, kFrames);
	sound("by its type", "AIFF", 'twos', 1, 16, kFrames);
	open_movie("no type", NULL, badPublicMovieAtom); // noMovieFound on macOS
	open_movie("other.wav", NULL, badFileFormat);
	fileSize = 1000;
	sound("cut off.aiff", NULL, 'twos', 1, 16, 473);
	aiff(2, 16, NULL, kFrames);
	sound("stereo.aiff", NULL, 'twos', 2, 16, kFrames);
	aiff(1, 8, NULL, kFrames);
	sound("bytes.aiff", NULL, 'twos', 1, 8, kFrames);
	aiff(2, 16, "sowt", kFrames);
	sound("little.aifc", NULL, 'sowt', 2, 16, kFrames);
	aiff(1, 16, "NONE", kFrames);
	sound("none.aifc", NULL, 'twos', 1, 16, kFrames);
	wave(2, 16);
	sound("stereo.wav", NULL, 'sowt', 2, 16, kFrames);
	sound("a wave", "WAVE", 'sowt', 2, 16, kFrames);
	wave(1, 8);
	sound("bytes.wav", NULL, 'raw ', 1, 8, kFrames);

	aiff(1, 16, NULL, 0);
	Movie movie = open_movie("empty.aiff", NULL, noErr);
	CHECK(movie && GetMovieTrackCount(movie) == 0 && GetMovieDuration(movie) == 0);

	ExitMovies();
	rmdir(folder);
	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
