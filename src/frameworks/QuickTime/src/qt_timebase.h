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

/* The time base of a movie and the callback events scheduled on it. A time
 * base reads its time and rate from the movie's timeline; the owner brings
 * the timeline up to date through the sync function before it is read. */

#ifndef QT_TIMEBASE_H
#define QT_TIMEBASE_H

#include <QuickTime/QuickTime.h>

#include "qt_timeline.h"

/* What GetMoviesError reports next (QuickTime.c). */
__attribute__((visibility("hidden")))
void qt_movies_set_error(OSErr error);

#if !__LP64__
/* A time base for the timeline of owner. NULL when memory is short. */
__attribute__((visibility("hidden")))
TimeBase qt_timebase_new(struct qt_timeline *timeline,
                         void (*sync)(void *owner), void *owner);

/* Calls the callbacks of the time base whose events happened since they
 * were scheduled or last looked at. A callback may dispose of the time base
 * (by disposing of its movie) or schedule callbacks again. */
__attribute__((visibility("hidden")))
void qt_timebase_service(TimeBase tb);

/* Calls the callbacks scheduled for the disposal of the time base, then
 * frees it. Its callbacks stay allocated, without a time base, until they
 * are disposed of. */
__attribute__((visibility("hidden")))
void qt_timebase_dispose(TimeBase tb);
#endif

#endif
