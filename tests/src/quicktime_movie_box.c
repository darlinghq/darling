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

#include <QuickTime/QuickTime.h>
#include <stdio.h>
#include <stdint.h>

static unsigned checks, failures;

static void check_box(const char *label, Movie movie)
{
    Rect bounds = {123, 234, 345, 456};
    OSErr error;

    (void)GetMoviesError();
    GetMovieBox(movie, &bounds);
    error = GetMoviesError();

    printf("BOX|%s|%d|%d|%d|%d|%d\n",
           label, bounds.top, bounds.left,
           bounds.bottom, bounds.right, (int)error);

    ++checks;

    if (bounds.top || bounds.left ||
        bounds.bottom || bounds.right || error != 0)
        ++failures;
}

int main(void)
{
    Movie movie;
    Track track;
    Media media;

    setvbuf(stdout, NULL, _IONBF, 0);

    if (sizeof(Rect) != 8 || EnterMovies() != 0)
        return 90;

    movie = NewMovie(0);
    if (!movie) {
        ExitMovies();
        return 91;
    }

    check_box("empty", movie);

    track = NewMovieTrack(movie, 0, 0, 0x0100);
    if (!track) {
        DisposeMovie(movie);
        ExitMovies();
        return 92;
    }

    check_box("track-without-media", movie);

    media = NewTrackMedia(track, SoundMediaType, 48000, NULL, 0);
    if (!media) {
        DisposeMovie(movie);
        ExitMovies();
        return 93;
    }

    check_box("sound-media", movie);

    DisposeMovie(movie);
    ExitMovies();

    printf("QT_MOVIE_BOX checks=%u failures=%u\n",checks,failures);
    return failures ? 1 : 0;
}
