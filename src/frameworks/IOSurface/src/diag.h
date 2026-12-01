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

#ifndef IOSURFACE_DIAG_H
#define IOSURFACE_DIAG_H

#include <sys/cdefs.h>

__BEGIN_DECLS

// Logs message (with NSLog), for a failure that repeats for every frame or
// surface of a program. The first report for each distinct key is logged;
// later ones with the same key are held back and counted, and the next one
// that comes at least _IOSURFACE_DIAG_INTERVAL seconds after the last logged
// report is logged with the number held back. A message is at most 511
// bytes. Only a few keys are tracked; the rest share one.
#define _IOSURFACE_DIAG_INTERVAL 10.0

__attribute__((visibility("hidden")))
void _IOSurfaceLogLimited(const char* key, const char* message);

__END_DECLS

#endif
