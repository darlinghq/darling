
/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Independent normal-rate track edit and MOV round-trip witness. */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/Files.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacErrors.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define FRAMES 144000
#define BYTES (FRAMES * 2)
#define RATE 65536
#define TRACK_EDIT 4
#define EDGE_OK 0x4000

static unsigned checks, failures;

static int check_result(int ok, const char *what, int line)
{
    ++checks;
    if (!ok) {
        ++failures;
        if (failures <= 80)
            printf("FAIL %d %s\n", line, what);
    }
    return ok;
}

#define CHECK(x) check_result(!!(x), #x, __LINE__)
#define NEED(x) do { if (!CHECK(x)) goto done; } while (0)

static unsigned char pattern(size_t i)
{
    return (unsigned char)((i * 37u + 19u + (i >> 5)) & 255u);
}

static TimeValue expected(TimeValue t, int multiplier)
{
    if (t < 120 * multiplier || t >= 540 * multiplier)
        return -1;

    if (t < 420 * multiplier)
        return 24000 + ((t - 120 * multiplier) * 80) / multiplier;

    return 96000 + ((t - 420 * multiplier) * 80) / multiplier;
}

/*
 * Oracle based on the explicit edit operations in this fixture.
 * Track edits are entries, not discontinuities in the PCM signal.
 * This is a documentation-derived regression, not an Apple runtime trace.
 */
static void probe_edit_boundary(
    Track track, const char *phase, const char *mode,
    TimeValue query, short flags, Fixed rate,
    TimeValue wanted, TimeValue wanted_duration)
{
    TimeValue at=-777, duration=-777;

    GetTrackNextInterestingTime(
        track,flags,query,rate,&at,&duration);

    OSErr err=GetMoviesError();

    int ok=err==noErr && at==wanted &&
        (wanted<0 || duration==wanted_duration);

    printf(
        "EDIT_QUERY phase=%s mode=%s query=%ld "
        "actual=%ld expected=%ld duration=%ld "
        "expected_duration=%ld error=%d ok=%d\n",
        phase,mode,(long)query,(long)at,(long)wanted,
        (long)duration,(long)wanted_duration,(int)err,ok);

    CHECK(ok);
}

static void compare_track(
    Movie movie, Track track, int multiplier,
    int split, const char *phase)
{
    CHECK(GetTrackOffset(track) == 120 * multiplier);
    CHECK(GetTrackDuration(track) == 540 * multiplier);
    CHECK(GetMovieDuration(movie) == 540 * multiplier);

    for (TimeValue t = -1; t <= 540 * multiplier; ++t)
        CHECK(TrackTimeToMediaTime(t, track) == expected(t, multiplier));

    CHECK(GetTrackEditRate(track, 150 * multiplier) == RATE);

    const int simple[] = {0,120,420,540};
    const int edited[] = {0,120,220,250,420,540};
    const int *bounds = split ? edited : simple;
    int n = split ? 6 : 4;
    TimeValue at = -777, duration = -777;

    GetTrackNextInterestingTime(track, TRACK_EDIT,
        150 * multiplier, RATE, &at, &duration);
    printf(
        "BOUNDARY_LEGACY phase=%s actual=%ld old=%ld expected=%ld\n",
        phase,(long)at,(long)(420*multiplier),
        (long)(bounds[2]*multiplier));

    CHECK(at == bounds[2]*multiplier &&
          duration == (bounds[3]-bounds[2])*multiplier &&
          GetMoviesError() == noErr);

    GetTrackNextInterestingTime(track, TRACK_EDIT | EDGE_OK,
        420 * multiplier, RATE, &at, &duration);
    CHECK(at == 420 * multiplier);

    for(int i=0;i<n;i++) {
        TimeValue t=bounds[i]*multiplier;
        TimeValue d=i+1<n ?
            (bounds[i+1]-bounds[i])*multiplier : 0;

        probe_edit_boundary(
            track,phase,"edge",t,
            TRACK_EDIT|EDGE_OK,RATE,t,d);

        TimeValue next=i+1<n ?
            bounds[i+1]*multiplier : -1;
        TimeValue next_d=i+2<n ?
            (bounds[i+2]-bounds[i+1])*multiplier : 0;

        probe_edit_boundary(
            track,phase,"forward",t,
            TRACK_EDIT,RATE,next,next_d);

        TimeValue previous=i>0 ?
            bounds[i-1]*multiplier : -1;
        TimeValue previous_d=i>0 ?
            (bounds[i]-bounds[i-1])*multiplier : 0;

        probe_edit_boundary(
            track,phase,"backward",t,
            TRACK_EDIT,-RATE,previous,previous_d);
    }
}

static void compare_pcm(Media media)
{
    Handle data = NewHandle(0);
    long bytes = 0;
    long count = 0;
    TimeValue at = -1, duration = -1;
    long index = 0;
    short flags = 0;

    if (!CHECK(data != NULL))
        return;

    if (CHECK(GetMediaSample(media, data, 0, &bytes, 0,
        &at, &duration, NULL, &index, FRAMES, &count, &flags)
        == noErr)) {

        if (CHECK(bytes == BYTES && count == FRAMES &&
                  at == 0 && duration == 1 &&
                  GetHandleSize(data) == BYTES)) {

            unsigned bad = 0;
            for (size_t i = 0; i < BYTES; ++i)
                if (((unsigned char *)*data)[i] != pattern(i))
                    ++bad;
            CHECK(bad == 0);
            printf("PCM_BYTES=%d PCM_MISMATCHES=%u\n", BYTES, bad);
        }
    }
    DisposeHandle(data);
}

int main(int argc, char **argv)
{
    Movie movie = NULL, reopened = NULL;
    Track track = NULL;
    Media media = NULL;
    Handle pcm = NULL;
    SoundDescriptionHandle desc = NULL;

    short ref = -1, reref = -1;
    short id = movieInDataForkResID;
    FSSpec spec;

    char path[1024];
    unsigned char counted[256];

    setvbuf(stdout, NULL, _IONBF, 0);

    const char *self = argc ? argv[0] : "";
    const char *slash = strrchr(self, '/');
    int dirlen = slash ? (int)(slash - self) : 0;

    const char *root = strncmp(self, "/Volumes/SystemRoot/", 20) == 0
        ? "" : "/Volumes/SystemRoot";

    snprintf(path, sizeof(path), "%s%.*s/up14-%ld.mov",
        root, dirlen, self, (long)getpid());

    printf("OUTPUT_FILE=%s\n", path);

    NEED(strlen(path) < 256);

    counted[0] = (unsigned char)strlen(path);
    memcpy(counted + 1, path, counted[0]);

    NEED(EnterMovies() == noErr);

    OSErr err = FSMakeFSSpec(0, 0, counted, &spec);
    NEED(err == noErr || err == fnfErr);

    NEED(CreateMovieFile(&spec, 0, 0,
        createMovieFileDontCreateResFile, &ref, &movie) == noErr);
    NEED(movie != NULL);

    SetMovieTimeScale(movie, 600);
    NEED(GetMoviesError() == noErr);

    track = NewMovieTrack(movie, 0, 0, 0x100);
    NEED(track != NULL);

    media = NewTrackMedia(track, SoundMediaType, 48000, NULL, 0);
    NEED(media != NULL);

    pcm = NewHandle(BYTES);
    desc = (SoundDescriptionHandle)NewHandleClear(
        sizeof(SoundDescription));
    NEED(pcm != NULL && desc != NULL);

    for (size_t i = 0; i < BYTES; ++i)
        ((unsigned char *)*pcm)[i] = pattern(i);

    (*desc)->descSize = sizeof(SoundDescription);
    (*desc)->dataFormat = 0x736f7774;
    (*desc)->dataRefIndex = 1;
    (*desc)->numChannels = 1;
    (*desc)->sampleSize = 16;
    (*desc)->sampleRate = (UInt32)48000 << 16;

    TimeValue at = -1;

    NEED(BeginMediaEdits(media) == noErr);
    NEED(AddMediaSample(media, pcm, 0, BYTES, 1,
        (SampleDescriptionHandle)desc, FRAMES, 0, &at) == noErr);
    NEED(at == 0);
    NEED(EndMediaEdits(media) == noErr);

    NEED(InsertMediaIntoTrack(track, 0, 24000, 24000, RATE) == noErr);
    NEED(InsertMediaIntoTrack(track, 300, 96000, 9600, RATE) == noErr);

    SetTrackOffset(track, 120);
    CHECK(GetMoviesError() == noErr);
    compare_track(movie, track, 1, 0, "initial");

    NEED(InsertEmptyTrackSegment(track, 420, 60) == noErr);
    CHECK(GetTrackDuration(track) == 600);
    CHECK(TrackTimeToMediaTime(419, track) == 47920);
    CHECK(TrackTimeToMediaTime(420, track) == -1);
    CHECK(TrackTimeToMediaTime(479, track) == -1);
    CHECK(TrackTimeToMediaTime(480, track) == 96000);

    NEED(DeleteTrackSegment(track, 420, 60) == noErr);
    compare_track(movie, track, 1, 0, "empty_removed");

    NEED(DeleteTrackSegment(track, 220, 30) == noErr);
    CHECK(GetTrackDuration(track) == 510);
    CHECK(TrackTimeToMediaTime(220, track) == 34400);

    NEED(InsertMediaIntoTrack(track, 220, 32000, 2400, RATE) == noErr);
    compare_track(movie, track, 1, 1, "split_reinserted");

    CHECK(DeleteTrackSegment(track, -1, 1) != noErr);
    CHECK(InsertMediaIntoTrack(track, 0, FRAMES, 1, RATE) != noErr);
    compare_track(movie, track, 1, 1, "negative_calls");

    CHECK(GetMediaDuration(media) == FRAMES);
    compare_pcm(media);

    SetMovieTimeScale(movie, 1200);
    NEED(GetMoviesError() == noErr);
    compare_track(movie, track, 2, 1, "rescaled");

    NEED(AddMovieResource(movie, ref, &id, NULL) == noErr);
    NEED(id == movieInDataForkResID);

    NEED(CloseMovieFile(ref) == noErr);
    ref = -1;

    DisposeMovie(movie);
    movie = NULL;

    NEED(OpenMovieFile(&spec, &reref, fsRdPerm) == noErr);
    NEED(NewMovieFromFile(&reopened, reref, NULL, NULL, 0, NULL) == noErr);
    NEED(reopened != NULL);
    NEED(GetMovieTimeScale(reopened) == 1200);

    track = GetMovieIndTrack(reopened, 1);
    NEED(track != NULL);

    compare_track(reopened, track, 2, 1, "reopened");
    media = GetTrackMedia(track);
    NEED(media != NULL);
    CHECK(GetMediaDuration(media) == FRAMES);
    compare_pcm(media);

done:
    if (pcm) DisposeHandle(pcm);
    if (desc) DisposeHandle((Handle)desc);
    if (movie) DisposeMovie(movie);
    if (reopened) DisposeMovie(reopened);
    if (ref > 0) CloseMovieFile(ref);
    if (reref > 0) CloseMovieFile(reref);

    ExitMovies();

    printf("QT_UP14_EDITS checks=%u failures=%u\n", checks, failures);
    return failures != 0;
}
