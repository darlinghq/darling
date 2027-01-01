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

/*
 * Movies stored as 'moov' resources, with the sample data in the data fork of
 * the same file, and the movie state functions (Inside Macintosh: QuickTime).
 * The files are generated here: a music ('musi') track, a PCM sound track,
 * and a data-fork movie in a file that also has a resource fork.
 */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/Files.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

static unsigned char atoms[4096];
static unsigned pos;

static void be32(unsigned off, uint32_t v)
{
    atoms[off] = v >> 24;
    atoms[off + 1] = v >> 16;
    atoms[off + 2] = v >> 8;
    atoms[off + 3] = v;
}

static unsigned atom(const char *type)
{
    unsigned p = pos;
    memcpy(atoms + pos + 4, type, 4);
    pos += 8;
    return p;
}

static void close_atom(unsigned p)
{
    be32(p, pos - p);
}

static void u32(uint32_t v)
{
    be32(pos, v);
    pos += 4;
}

static void zeros(unsigned n)
{
    pos += n;
}

enum {
    MOVIE_SCALE = 600, MOVIE_DURATION = 300,
    DATA_HEAD = 16,                  /* bytes before the sound samples */
    FRAMES = 4000, RATE = 8000,
    DATA_LEN = DATA_HEAD + 2 * FRAMES
};

/* A movie atom with one track whose samples are in the same file's data
 * fork: a self-referencing alias. sound selects PCM, else music. */
static unsigned build_movie(int sound)
{
    unsigned m, a, t, md, mi, st, d;
    uint32_t scale = sound ? RATE : MOVIE_SCALE;
    uint32_t duration = sound ? FRAMES : MOVIE_DURATION;

    memset(atoms, 0, sizeof(atoms));
    pos = 0;
    m = atom("moov");
    a = atom("mvhd");
    zeros(12);
    u32(MOVIE_SCALE);
    u32(MOVIE_DURATION);
    u32(0x00010000);                 /* preferred rate */
    atoms[pos + 1] = 0x80;           /* preferred volume 0.5 */
    zeros(100 - 24);
    close_atom(a);

    t = atom("trak");
    a = atom("tkhd");
    u32(1);                          /* enabled */
    zeros(16);
    u32(MOVIE_DURATION);
    zeros(60);
    close_atom(a);
    md = atom("mdia");
    a = atom("mdhd");
    zeros(12);
    u32(scale);
    u32(duration);
    u32(0);
    close_atom(a);
    a = atom("hdlr");
    zeros(4);
    memcpy(atoms + pos, "mhlr", 4);
    memcpy(atoms + pos + 4, sound ? "soun" : "musi", 4);
    zeros(21);
    close_atom(a);
    mi = atom("minf");
    d = atom("dinf");
    a = atom("dref");
    u32(0);
    u32(1);
    {
        unsigned r = atom("alis");
        u32(1);                      /* self reference */
        close_atom(r);
    }
    close_atom(a);
    close_atom(d);
    st = atom("stbl");
    a = atom("stsd");
    u32(0);
    u32(1);
    {
        unsigned e = atom(sound ? "twos" : "musi");
        zeros(6);
        atoms[pos + 1] = 1;          /* data reference index */
        zeros(2);
        if (sound) {
            zeros(8);                /* version, revision, vendor */
            atoms[pos + 1] = 1;      /* channels */
            atoms[pos + 3] = 16;     /* sample size */
            zeros(8);
            u32((uint32_t)RATE << 16);
        } else {
            zeros(4);                /* music flags */
        }
        close_atom(e);
    }
    close_atom(a);
    a = atom("stts");
    u32(0);
    u32(1);
    u32(sound ? FRAMES : 2);
    u32(sound ? 1 : MOVIE_DURATION / 2);
    close_atom(a);
    a = atom("stsc");
    u32(0);
    u32(1);
    u32(1);
    u32(sound ? FRAMES : 2);
    u32(1);
    close_atom(a);
    a = atom("stsz");
    u32(0);
    if (sound) {
        u32(2);
        u32(FRAMES);
    } else {
        u32(0);
        u32(2);
        u32(8);
        u32(8);
    }
    close_atom(a);
    a = atom("stco");
    u32(0);
    u32(1);
    u32(sound ? DATA_HEAD : 0);
    close_atom(a);
    close_atom(st);
    close_atom(mi);
    close_atom(md);
    close_atom(t);
    close_atom(m);
    return pos;
}

static unsigned char data_fork[DATA_LEN];

static int make_spec(const char *path, FSSpec *spec)
{
    FSRef ref;
    return FSPathMakeRef((const UInt8 *)path, &ref, NULL) == noErr &&
           FSGetCatalogInfo(&ref, 0, NULL, NULL, spec, NULL) == noErr;
}

static int add_movie_resource(ResFileRefNum file, ResID id, const char *name,
                              unsigned length)
{
    Handle h = NULL;
    Str255 pname;

    pname[0] = (unsigned char)strlen(name);
    memcpy(pname + 1, name, pname[0]);
    if (PtrToHand(atoms, &h, length) != noErr)
        return 0;
    UseResFile(file);
    AddResource(h, 'moov', id, pname);
    return ResError() == noErr;
}

static int write_bytes(const char *path, const void *bytes, size_t length)
{
    FILE *f = fopen(path, "wb");
    int ok = f && fwrite(bytes, 1, length, f) == length;
    if (f)
        ok = fclose(f) == 0 && ok;
    return ok;
}

/* The music and sound movies as resources 128 and 200. */
static int make_resource_movies(const char *path, FSSpec *spec)
{
    ResFileRefNum file;
    int ok;

    if (!write_bytes(path, data_fork, sizeof(data_fork)) ||
        !make_spec(path, spec))
        return 0;
    FSpCreateResFile(spec, 'TVOD', MovieFileType, 0);
    file = FSpOpenResFile(spec, fsRdWrPerm);
    if (file == -1)
        return 0;
    ok = add_movie_resource(file, 128, "tune", build_movie(0));
    ok = add_movie_resource(file, 200, "tone", build_movie(1)) && ok;
    UpdateResFile(file);
    ok = ResError() == noErr && ok;
    CloseResFile(file);
    return ok;
}

/* A data-fork movie in a file whose resource fork has no movie. */
static int make_data_fork_movie(const char *path, FSSpec *spec)
{
    ResFileRefNum file;
    Handle h = NULL;
    unsigned length = build_movie(0);
    int ok;

    if (!write_bytes(path, atoms, length) || !make_spec(path, spec))
        return 0;
    FSpCreateResFile(spec, 'TVOD', MovieFileType, 0);
    file = FSpOpenResFile(spec, fsRdWrPerm);
    if (file == -1 || PtrToHand("x", &h, 1) != noErr)
        return 0;
    AddResource(h, 'TEXT', 128, "\p");
    UpdateResFile(file);
    ok = ResError() == noErr;
    CloseResFile(file);
    return ok;
}

static void check_music_movie(Movie m)
{
    OSType type = 0;
    Track t;

    CHECK(GetMovieTimeScale(m) == MOVIE_SCALE);
    CHECK(GetMovieDuration(m) == MOVIE_DURATION);
    CHECK(GetMovieTrackCount(m) == 1);
    t = GetMovieIndTrack(m, 1);
    CHECK(t != NULL);
    if (t) {
        Media media = GetTrackMedia(t);
        CHECK(media != NULL);
        if (media) {
            GetMediaHandlerDescription(media, &type, NULL, NULL);
            CHECK(type == 'musi');
            CHECK(GetMediaTimeScale(media) == MOVIE_SCALE);
            CHECK(GetMediaSampleCount(media) == 2);
        }
    }
}

static void check_samples(Movie m)
{
    Track t = GetMovieIndTrackType(m, 1, SoundMediaType, movieTrackMediaType);
    Handle out = NewHandle(0);
    SInt32 size = 0;

    CHECK(t != NULL && out != NULL);
    if (!t || !out)
        return;
    CHECK(GetMediaSample(GetTrackMedia(t), out, 0, &size, 0, NULL, NULL,
                         NULL, NULL, 100, NULL, NULL) == noErr);
    CHECK(size == 200);
    CHECK(size == 200 && memcmp(*out, data_fork + DATA_HEAD, 200) == 0);
    DisposeHandle(out);
}

static void check_permissions(const FSSpec *spec)
{
    static const SInt8 permissions[] = {
        fsCurPerm, fsRdPerm, fsWrPerm, fsRdWrPerm, fsRdWrShPerm
    };
    unsigned i;

    for (i = 0; i < sizeof(permissions); ++i) {
        short file = -1;
        Movie m = NULL;

        CHECK(OpenMovieFile(spec, &file, permissions[i]) == noErr);
        CHECK(GetMoviesError() == noErr);
        CHECK(NewMovieFromFile(&m, file, NULL, NULL, 0, NULL) == noErr);
        if (m)
            DisposeMovie(m);
        CHECK(CloseMovieFile(file) == noErr);
    }
    {
        short file = -1;
        CHECK(OpenMovieFile(spec, &file, 17) == paramErr);
        CHECK(file == -1);
    }
}

int main(void)
{
    static const short flags[] = {
        newMovieActive, newMovieDontResolveDataRefs,
        newMovieDontAskUnresolvedDataRefs, newMovieDontAutoAlternates
    };
    char resource_path[] = "/tmp/qt-rsrc-movie-XXXXXX";
    char fork_path[] = "/tmp/qt-rsrc-data-XXXXXX";
    FSSpec spec, fork_spec;
    short file = -1, id;
    Str255 name;
    Boolean changed = 1;
    Movie music = NULL, m = NULL;
    ResFileRefNum current;
    TimeValue time;
    unsigned i;
    int fd;

    for (i = 0; i < sizeof(data_fork); ++i)
        data_fork[i] = (unsigned char)(i * 7 + 3);
    fd = mkstemp(resource_path);
    if (fd < 0)
        return 2;
    close(fd);
    fd = mkstemp(fork_path);
    if (fd < 0)
        return 2;
    close(fd);

    CHECK(EnterMovies() == noErr);
    if (!make_resource_movies(resource_path, &spec) ||
        !make_data_fork_movie(fork_path, &fork_spec)) {
        printf("cannot make the movie files\n");
        return 2;
    }

    check_permissions(&spec);

    CHECK(OpenMovieFile(&spec, &file, fsCurPerm) == noErr);
    current = CurResFile();
    {
        /* an open resource file is an open access path to the File Manager */
        FSForkInfo info;
        FSRef ref;
        CHECK(FSGetForkCBInfo(file, 0, NULL, NULL, &info, &ref, NULL) == noErr);
        CHECK(GetMoviesError() == noErr);
        CHECK(info.flags & 0x02);
    }

    /* resource ID 0: the first movie resource, whose ID is returned */
    id = 0;
    memset(name, 0, sizeof(name));
    CHECK(NewMovieFromFile(&music, file, &id, name, newMovieActive,
                           &changed) == noErr);
    CHECK(music != NULL);
    CHECK(id == 128);
    CHECK(name[0] == 4 && memcmp(name + 1, "tune", 4) == 0);
    CHECK(changed == 0);
    CHECK(CurResFile() == current);
    if (!music) {
        printf("QUICKTIME_RESOURCE_MOVIE FAIL\n");
        return 1;
    }
    check_music_movie(music);
    CHECK(GetMovieActive(music));
    CHECK(GetMovieVolume(music) == 0x80);

    for (i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i) {
        m = NULL;
        CHECK(NewMovieFromFile(&m, file, NULL, NULL, flags[i], NULL) == noErr);
        if (m) {
            CHECK(!GetMovieActive(m) == (flags[i] != newMovieActive));
            DisposeMovie(m);
        }
    }
    m = NULL;
    CHECK(NewMovieFromFile(&m, file, NULL, NULL, 0x4000, NULL) == unimpErr);
    CHECK(GetMoviesError() == unimpErr);
    CHECK(m == NULL);

    id = 200;
    m = NULL;
    CHECK(NewMovieFromFile(&m, file, &id, NULL, 0, NULL) == noErr);
    CHECK(id == 200);
    if (m) {
        check_samples(m);
        DisposeMovie(m);
    }
    id = 999;
    m = NULL;
    CHECK(NewMovieFromFile(&m, file, &id, NULL, 0, NULL) == resNotFound);
    CHECK(GetMoviesError() == resNotFound);
    CHECK(m == NULL);
    /* the data fork holds sample data only */
    id = movieInDataForkResID;
    CHECK(NewMovieFromFile(&m, file, &id, NULL, 0, NULL) != noErr);
    CHECK(m == NULL);

    CHECK(LoadMovieIntoRam(music, 0, MOVIE_DURATION, 0) == noErr);
    CHECK(GetMoviesError() == noErr);
    CHECK(LoadMovieIntoRam(music, -1, MOVIE_DURATION, 0) == paramErr);
    CHECK(GetMoviesError() == paramErr);

    CHECK(CloseMovieFile(file) == noErr);

    SetMovieActive(music, false);
    CHECK(GetMoviesError() == noErr);
    CHECK(!GetMovieActive(music));
    SetMovieActive(music, true);
    CHECK(GetMovieActive(music));
    SetMovieVolume(music, 0x82);
    CHECK(GetMoviesError() == noErr);
    CHECK(GetMovieVolume(music) == 0x82);
    SetMovieVolume(music, -0x100);
    CHECK(GetMovieVolume(music) == -0x100);
    CHECK(GetMoviesError() == noErr);

    GoToBeginningOfMovie(music);
    CHECK(GetMovieTime(music, NULL) == 0);
    CHECK(!IsMovieDone(music));
    StartMovie(music);
    CHECK(GetMoviesError() == noErr);
    usleep(100000);
    MoviesTask(music, 0);
    time = GetMovieTime(music, NULL);
    CHECK(time > 0 && time <= MOVIE_DURATION);
    for (i = 0; i < 200 && !IsMovieDone(music); ++i) {
        usleep(20000);
        MoviesTask(music, 0);
    }
    CHECK(IsMovieDone(music));
    CHECK(GetMovieTime(music, NULL) == MOVIE_DURATION);
    StopMovie(music);
    DisposeMovie(music);

    CHECK(!GetMovieActive(music));
    CHECK(GetMoviesError() == invalidMovie);
    CHECK(GetMovieVolume(music) == 0);
    CHECK(GetMoviesError() == invalidMovie);
    CHECK(LoadMovieIntoRam(music, 0, 1, 0) == invalidMovie);

    /* a resource fork without a movie: the movie in the data fork */
    CHECK(OpenMovieFile(&fork_spec, &file, fsRdPerm) == noErr);
    id = 0;
    m = NULL;
    CHECK(NewMovieFromFile(&m, file, &id, NULL, 0, NULL) == noErr);
    CHECK(id == movieInDataForkResID);
    if (m) {
        check_music_movie(m);
        DisposeMovie(m);
    }
    CHECK(CloseMovieFile(file) == noErr);

    unlink(resource_path);
    unlink(fork_path);
    ExitMovies();
    printf("QUICKTIME_RESOURCE_MOVIE %s (%u checks, %u failed)\n",
           failures ? "FAIL" : "PASS", checks, failures);
    return failures != 0;
}
