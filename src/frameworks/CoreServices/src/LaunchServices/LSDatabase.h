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

#ifndef _LS_DATABASE_H
#define _LS_DATABASE_H

/*
 * The registry of launchservicesd (/private/var/db/launchservices.db), read through FMDB. The calls run one at a
 * time, each with the database:
 *
 *     LSDatabaseRef dq = getDatabaseQueue();
 *     LS_IN_DATABASE(dq, db) {
 *         ... queries on db ...
 *     } LS_END_DATABASE;
 *
 * Where the compiler has Blocks, this is an FMDatabaseQueue and the body is the block of its inDatabase:. Without
 * Blocks (the ppc slice, for Mac OS X 10.4 and 10.5, which had no Blocks and no libdispatch), it is one FMDatabase,
 * and the body runs in place while the database's lock is held. The body must therefore not leave by return, goto
 * or break, which the Blocks form does not allow either (a return there only ends the block).
 */

#import <Foundation/Foundation.h>
#import <fmdb/FMDatabase.h>

#if defined(__BLOCKS__)

#import <fmdb/FMDatabaseQueue.h>

typedef FMDatabaseQueue* LSDatabaseRef;

#define LS_IN_DATABASE(handle, db) [(handle) inDatabase:^(FMDatabase* db)
#define LS_END_DATABASE ]

#else

typedef FMDatabase* LSDatabaseRef;

// Takes the database's lock and returns the database; and gives the lock back and returns nil.
__attribute__((visibility("hidden"))) FMDatabase* _LSDatabaseEnter(LSDatabaseRef handle);
__attribute__((visibility("hidden"))) FMDatabase* _LSDatabaseLeave(LSDatabaseRef handle);

#define LS_IN_DATABASE(handle, db) \
	for (FMDatabase* db = _LSDatabaseEnter(handle); db != nil; db = _LSDatabaseLeave(handle))
#define LS_END_DATABASE

#endif

// The registry, or nil when it cannot be opened.
__attribute__((visibility("hidden"))) LSDatabaseRef getDatabaseQueue(void);

// Waits, once per process, until launchservicesd has registered the installed applications (LaunchServices.c)
__attribute__((visibility("hidden"))) void _LSWaitForRegistrations(void);

#endif
