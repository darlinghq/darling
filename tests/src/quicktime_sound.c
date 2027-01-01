/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/*
 * Plays a movie with a sound track that tests/quicktime/sound_movie.py makes
 * (Inside Macintosh: QuickTime; QuickTime File Format, Sound Media). The
 * program checks the movie's time and its sound description; what is heard
 * is checked from a recording by the same script.
 *
 *   quicktime_sound <movie> edits|stereo
 */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/Files.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static unsigned checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

static double seconds(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

/* Service the movie until it is done; returns how long that took. */
static double run(Movie movie, double limit)
{
    double start = seconds();

    while (seconds() - start < limit) {
        MoviesTask(movie, 0);
        if (IsMovieDone(movie))
            break;
        usleep(10000);
    }
    return seconds() - start;
}

int main(int argc, char **argv)
{
    FSRef ref;
    FSSpec spec;
    short refnum = 0, id = 0;
    Movie movie = NULL;
    int edits;
    /* what sound_movie.py writes */
    TimeValue duration;
    OSType format;
    short channels, bits;
    UnsignedFixed rate;
    TimeScale scale;
    double took;

    if (argc < 3) {
        fprintf(stderr, "usage: quicktime_sound <movie> edits|stereo\n");
        return 2;
    }
    edits = strcmp(argv[2], "edits") == 0;
    duration = edits ? 1500 : 900;
    format = edits ? 'twos' : 'sowt';
    channels = edits ? 1 : 2;
    bits = edits ? 8 : 16;
    rate = edits ? 0x2B7745D1 : 22050u << 16;
    scale = edits ? 11127 : 22050;

    CHECK(EnterMovies() == noErr);
    CHECK(FSPathMakeRef((const UInt8 *)argv[1], &ref, NULL) == noErr);
    CHECK(FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) == noErr);
    CHECK(OpenMovieFile(&spec, &refnum, fsRdPerm) == noErr);
    CHECK(NewMovieFromFile(&movie, refnum, &id, NULL, newMovieActive, NULL) == noErr);
    CHECK(CloseMovieFile(refnum) == noErr);
    if (!movie)
        goto out;
    CHECK(GetMovieDuration(movie) == duration);

    Media media = GetTrackMedia(GetMovieIndTrack(movie, 1));
    Handle description = NewHandle(0);

    CHECK(media != NULL);
    CHECK(GetMediaTimeScale(media) == scale);
    if (media && description) {
        GetMediaSampleDescription(media, 1, (SampleDescriptionHandle)description);
        CHECK(GetMoviesError() == noErr);
        CHECK(GetHandleSize(description) == sizeof(SoundDescription));
        if (GetHandleSize(description) == sizeof(SoundDescription)) {
            SoundDescription *d = (SoundDescription *)*description;

            CHECK(d->dataFormat == format);
            CHECK(d->numChannels == channels);
            CHECK(d->sampleSize == bits);
            CHECK(d->sampleRate == rate);
        }
    }
    if (description)
        DisposeHandle(description);

    StartMovie(movie);
    /* Opening the output, however slow, is not playing time (600ths). */
    CHECK(GetMovieTime(movie, NULL) < 120);
    took = run(movie, 10);
    CHECK(IsMovieDone(movie));
    CHECK(took > duration / 600.0 - 0.2 && took < duration / 600.0 + 1);
    CHECK(GetMovieTime(movie, NULL) == duration);
    /* Let the output play what it holds before the movie goes. */
    usleep(300000);
    DisposeMovie(movie);
    CHECK(GetMoviesError() == noErr);
out:
    ExitMovies();
    printf("quicktime_sound: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
