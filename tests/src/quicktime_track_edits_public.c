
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
        /* Backward, the duration runs in the direction of the search: from
         * the time found back to the edit before it (0 for the first). */
        TimeValue previous_d=i>1 ?
            (bounds[i-1]-bounds[i-2])*multiplier : 0;

        probe_edit_boundary(
            track,phase,"backward",t,
            TRACK_EDIT,-RATE,previous,previous_d);
    }
}

/* GetMediaSample may return less than the whole media in one call (a macOS
 * 10.14.4 Movie Toolbox returned a run of 24001 samples here), so the media
 * is read in as many calls as it takes. */
static void compare_pcm(Media media)
{
    Handle data = NewHandle(0);
    long consumed = 0, calls = 0;
    unsigned bad = 0;

    if (!CHECK(data != NULL))
        return;

    while (consumed < FRAMES && calls < 64) {
        long bytes = 0, count = 0, index = 0;
        TimeValue at = -1, duration = -1;
        short flags = 0;

        if (!CHECK(GetMediaSample(media, data, 0, &bytes, consumed,
            &at, &duration, NULL, &index, FRAMES - consumed, &count, &flags)
            == noErr))
            break;
        if (!CHECK(count > 0 && bytes == count * 2 && at == consumed &&
                   duration == 1 && GetHandleSize(data) >= bytes))
            break;
        for (long i = 0; i < bytes; ++i)
            if (((unsigned char *)*data)[i] != pattern((size_t)(consumed * 2 + i)))
                ++bad;
        consumed += count;
        ++calls;
    }
    CHECK(consumed == FRAMES);
    CHECK(bad == 0);
    printf("PCM_BYTES=%d PCM_MISMATCHES=%u\n", BYTES, bad);
    DisposeHandle(data);
}

/* Observations of a macOS 10.14.4 Movie Toolbox (32-bit), kept as
 * regressions: the search results below were read from that system for the
 * same calls (the probe sources are in the pull request). */
static void expect_next(Track track, const char *what, short flags,
                        TimeValue t, Fixed rate, TimeValue want_at,
                        TimeValue want_duration)
{
    TimeValue at = -777, duration = -777;

    GetTrackNextInterestingTime(track, flags, t, rate, &at, &duration);
    int ok = GetMoviesError() == noErr && at == want_at && duration == want_duration;
    if (!ok)
        printf("OBS %s t=%ld flags=%#x rate=%s: at=%ld (want %ld) duration=%ld (want %ld)\n",
               what, (long)t, flags, rate < 0 ? "-" : "+", (long)at, (long)want_at,
               (long)duration, (long)want_duration);
    CHECK(ok);
}

static int make_pcm_movie(const char *self, char tag, long rate, long frames,
                          Movie *movie, Track *track, Media *media, short *ref)
{
    char path[1024];
    unsigned char counted[256];
    FSSpec spec;
    const char *slash = strrchr(self, '/');
    int dirlen = slash ? (int)(slash - self) : 0;
    const char *root = strncmp(self, "/Volumes/SystemRoot/", 20) == 0
        ? "" : "/Volumes/SystemRoot";

    snprintf(path, sizeof(path), "%s%.*s/up14-%ld%c.mov", root, dirlen, self, (long)getpid(), tag);
    counted[0] = (unsigned char)strlen(path);
    memcpy(counted + 1, path, counted[0]);
    OSErr err = FSMakeFSSpec(0, 0, counted, &spec);
    if (!CHECK(err == noErr || err == fnfErr) ||
        !CHECK(CreateMovieFile(&spec, 0, 0,
                               createMovieFileDeleteCurFile | createMovieFileDontCreateResFile,
                               ref, movie) == noErr))
        return 0;
    SetMovieTimeScale(*movie, 600);
    *track = NewMovieTrack(*movie, 0, 0, 0x100);
    *media = *track ? NewTrackMedia(*track, SoundMediaType, rate, NULL, 0) : NULL;
    if (!CHECK(*media != NULL))
        return 0;

    Handle pcm = NewHandle(frames * 2);
    SoundDescriptionHandle desc = (SoundDescriptionHandle)NewHandleClear(sizeof(SoundDescription));
    TimeValue at = -1;
    int ok = pcm && desc;

    if (ok) {
        (*desc)->descSize = sizeof(SoundDescription);
        (*desc)->dataFormat = 0x736f7774;
        (*desc)->dataRefIndex = 1;
        (*desc)->numChannels = 1;
        (*desc)->sampleSize = 16;
        (*desc)->sampleRate = (UInt32)rate << 16;
        memset(*pcm, 0x11, frames * 2);
        ok = CHECK(BeginMediaEdits(*media) == noErr) &&
             CHECK(AddMediaSample(*media, pcm, 0, frames * 2, 1,
                   (SampleDescriptionHandle)desc, frames, 0, &at) == noErr) &&
             CHECK(EndMediaEdits(*media) == noErr);
    }
    if (pcm) DisposeHandle(pcm);
    if (desc) DisposeHandle((Handle)desc);
    return ok;
}

struct next_row { TimeValue t, at, duration; };

static void expect_rows(Track track, const char *what, short flags, Fixed rate,
                        const struct next_row *rows, int count)
{
    for (int i = 0; i < count; ++i)
        expect_next(track, what, flags, rows[i].t, rate, rows[i].at, rows[i].duration);
}

static void observations(const char *self)
{
    Movie movie = NULL;
    Track track = NULL;
    Media media = NULL;
    short ref = -1;

    /* Media at 100 samples per second under a movie scale of 600: a sample
     * starts every 6 movie time units. */
    if (make_pcm_movie(self, 's', 100, 2000, &movie, &track, &media, &ref) &&
        CHECK(InsertMediaIntoTrack(track, 0, 0, 100, RATE) == noErr) &&
        CHECK(GetTrackDuration(track) == 600)) {
        static const struct next_row fwd[] = {
            {0,6,6},{1,6,6},{5,6,6},{6,12,6},{7,12,6},{8,12,6},{11,12,6},{12,18,6},
            {13,18,6},{599,-1,0},{600,-1,0}};
        static const struct next_row bwd[] = {
            {0,-1,0},{1,-1,0},{5,-1,0},{6,0,0},{7,0,0},{8,0,0},{11,0,0},{12,6,6},
            {13,6,6},{599,588,6},{600,594,6}};
        static const struct next_row fwd_edge[] = {
            {0,0,6},{1,6,6},{5,12,6},{6,6,6},{7,12,6},{8,12,6},{11,18,6},{12,12,6},
            {13,18,6},{599,-1,0},{600,-1,0}};
        static const struct next_row bwd_edge[] = {
            {0,0,0},{1,0,0},{5,0,0},{6,6,6},{7,6,6},{8,6,6},{11,6,6},{12,12,6},
            {13,12,6},{599,594,6},{600,594,6}};

        expect_rows(track, "sample forward", 1, RATE, fwd, 11);
        expect_rows(track, "sample backward", 1, -RATE, bwd, 11);
        expect_rows(track, "sample forward edge", 1 | EDGE_OK, RATE, fwd_edge, 11);
        expect_rows(track, "sample backward edge", 1 | EDGE_OK, -RATE, bwd_edge, 11);
        /* Every PCM sample is a sync sample. */
        expect_rows(track, "sync forward", 8, RATE, fwd, 11);
        /* With the track edit flag the samples are not searched. */
        expect_next(track, "edit+sample", 1 | TRACK_EDIT, 3, RATE, 600, 0);
        expect_next(track, "no flags", 0, 3, RATE, -1, 0);
    }
    if (ref > 0) CloseMovieFile(ref);
    if (movie) DisposeMovie(movie);
    movie = NULL; track = NULL; media = NULL; ref = -1;

    /* A track that starts with media: the search backward starts from the
     * segment that holds the time. */
    if (make_pcm_movie(self, 't', 48000, FRAMES, &movie, &track, &media, &ref) &&
        CHECK(InsertMediaIntoTrack(track, 0, 0, 24000, RATE) == noErr)) {
        expect_next(track, "one segment", TRACK_EDIT | EDGE_OK, 0, RATE, 0, 300);
        expect_next(track, "one segment", TRACK_EDIT, 0, RATE, 300, 0);
        expect_next(track, "one segment", TRACK_EDIT, 1, -RATE, -1, 0);
        expect_next(track, "one segment", TRACK_EDIT | EDGE_OK, 1, -RATE, 0, 0);
        expect_next(track, "one segment", TRACK_EDIT | EDGE_OK, 0, -RATE, 0, 0);
        expect_next(track, "one segment", TRACK_EDIT | EDGE_OK, 300, -RATE, 300, 300);
        expect_next(track, "one segment", TRACK_EDIT, 300, -RATE, 0, 0);
        expect_next(track, "no flags", 0, 3, RATE, -1, 0);

        /* A second segment of media that does not follow the first. */
        CHECK(InsertMediaIntoTrack(track, -1, 48000, 24000, RATE) == noErr);
        expect_next(track, "two segments", TRACK_EDIT, 0, RATE, 300, 300);
        expect_next(track, "two segments", TRACK_EDIT, 300, RATE, 600, 0);
        expect_next(track, "two segments", TRACK_EDIT, 301, -RATE, 0, 0);
        expect_next(track, "two segments", TRACK_EDIT, 300, -RATE, 0, 0);
        expect_next(track, "two segments", TRACK_EDIT | EDGE_OK, 600, -RATE, 600, 300);

        /* Media at the end of the media is not placed; a position after the
         * end of the track leaves empty time. */
        TimeValue before = GetTrackDuration(track);
        CHECK(InsertMediaIntoTrack(track, 0, FRAMES + 10, 100, RATE) == noErr);
        CHECK(GetTrackDuration(track) == before);
        CHECK(InsertMediaIntoTrack(track, before + 100, 0, 800, RATE) == noErr);
        CHECK(GetTrackDuration(track) == before + 110);
        CHECK(TrackTimeToMediaTime(before + 99, track) == -1);
        CHECK(TrackTimeToMediaTime(before + 100, track) == 0);
    }
    if (ref > 0) CloseMovieFile(ref);
    if (movie) DisposeMovie(movie);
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
        createMovieFileDeleteCurFile | createMovieFileDontCreateResFile,
        &ref, &movie) == noErr);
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
    /* Media that starts at the end of the media is not placed, and not an
     * error; media that reaches past the end is refused. */
    CHECK(InsertMediaIntoTrack(track, 0, FRAMES, 1, RATE) == noErr);
    CHECK(InsertMediaIntoTrack(track, 0, FRAMES - 1, 2, RATE) == invalidDuration);
    CHECK(InsertMediaIntoTrack(track, 0, -1, 2, RATE) == invalidTime);
    CHECK(InsertMediaIntoTrack(track, 0, 0, 0, RATE) == invalidDuration);
    CHECK(InsertMediaIntoTrack(track, -2, 0, 80, RATE) == invalidTime);
    CHECK(DeleteTrackSegment(track, 0, -1) == invalidDuration);
    CHECK(DeleteTrackSegment(track, 10000, 5) == noErr);
    CHECK(InsertEmptyTrackSegment(track, -1, 5) == invalidTime);
    CHECK(InsertEmptyTrackSegment(track, 10, 0) == invalidDuration);
    CHECK(InsertEmptyTrackSegment(track, 10000, 5) == noErr);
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

    observations(self);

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
