/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/*
 * Plays the movie with a music track that tests/quicktime/music_movie.py makes
 * (Inside Macintosh: QuickTime). The program checks the movie's time; what is
 * heard is checked from a recording by the same script.
 *
 *   quicktime_music <movie> [play|controls]
 *
 * play: from the start to the end. controls: from 1 s at twice the rate, then
 * StopMovie, and StartMovie again with volume 0.
 */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/Files.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Resources.h>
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

/* Service the movie for a while; returns how long it took to be done. */
static double run(Movie movie, double limit)
{
    double start = seconds(), now = start;

    while (now - start < limit) {
        MoviesTask(movie, 0);
        if (IsMovieDone(movie))
            break;
        usleep(10000);
        now = seconds();
    }
    return seconds() - start;
}

int main(int argc, char **argv)
{
    FSRef ref;
    FSSpec spec;
    short refnum = 0, id = 0;
    Movie movie = NULL;
    double took;

    if (argc < 2) {
        fprintf(stderr, "usage: quicktime_music <movie> [play|controls]\n");
        return 2;
    }
    CHECK(EnterMovies() == noErr);
    CHECK(FSPathMakeRef((const UInt8 *)argv[1], &ref, NULL) == noErr);
    CHECK(FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) == noErr);
    CHECK(OpenMovieFile(&spec, &refnum, fsRdPerm) == noErr);
    CHECK(NewMovieFromFile(&movie, refnum, &id, NULL, newMovieActive, NULL) == noErr);
    CHECK(CloseMovieFile(refnum) == noErr);
    if (!movie)
        goto out;
    CHECK(GetMovieDuration(movie) == 3000);
    CHECK(LoadMovieIntoRam(movie, 0, 3000, 0) == noErr);

    if (argc > 2 && strcmp(argv[2], "controls") == 0) {
        SetMovieTimeValue(movie, 600);
        SetMovieRate(movie, 0x20000);
        CHECK(GetMoviesError() == noErr);
        run(movie, 0.9);
        StopMovie(movie);
        CHECK(GetMovieTime(movie, NULL) > 1500 && GetMovieTime(movie, NULL) < 2100);
        usleep(800000);
        SetMovieVolume(movie, 0);
        StartMovie(movie);
        took = run(movie, 10);
        CHECK(IsMovieDone(movie));
    } else {
        StartMovie(movie);
        took = run(movie, 10);
        CHECK(IsMovieDone(movie));
        CHECK(took > 4.8 && took < 6);
        CHECK(GetMovieTime(movie, NULL) == 3000);
        /* The last notes' release and reverb. */
        usleep(300000);
    }
    DisposeMovie(movie);
    CHECK(GetMoviesError() == noErr);
out:
    ExitMovies();
    printf("quicktime_music: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
