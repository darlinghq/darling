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

#include <QuickTime/QuickTime.h>
#include <CarbonCore/MacErrors.h>

#if !__LP64__
/* The media is in memory from the moment the movie is loaded, so there is
 * nothing to prepare for a movie that exists. GetMovieTimeScale looks the
 * movie up, which leaves the Movie Toolbox error for GetMoviesError; a movie
 * always has a time scale, so 0 means there is none. */
OSErr PrerollMovie(Movie theMovie, TimeValue time, Fixed rate)
{
    (void)time;
    (void)rate;
    return GetMovieTimeScale(theMovie) != 0 ? noErr : invalidMovie;
}
#else
void* PrerollMovie(void)
{
    return NULL;
}
#endif
