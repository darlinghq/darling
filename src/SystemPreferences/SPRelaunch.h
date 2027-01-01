/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#import <Foundation/Foundation.h>
#import "SPArchitecture.h"
#include <sys/types.h>

extern NSString * const SPRelaunchArgument;

SPArchitecture SPRunningArchitecture(void);
SPArchitecture SPChooseBundleArchitecture(NSArray *paneArchitectures, NSBundle *application);
NSString *SPProcessorNames(NSArray *architectures);
NSString *SPProcessorName(SPArchitecture architecture);

// Returns a posix_spawn error number, or zero when the executable started.
int SPRelaunchForPane(SPArchitecture architecture, NSString *path, NSString *anchor, NSPoint topLeft);

SPArchitecture SPChooseExecutableArchitecture(NSArray *paneArchitectures, NSString *executable);
int SPSpawnArchitecture(SPArchitecture architecture, const char *executable, char *const argv[],
    int socket, pid_t *child);
