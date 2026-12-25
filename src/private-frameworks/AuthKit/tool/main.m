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

#import "DAICommand.h"
#import "DAITerminal.h"
#include <signal.h>
#include <stdio.h>
#include <sys/resource.h>

int main(int argc, char **argv)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSMutableArray *arguments = [NSMutableArray array];
    struct rlimit none = { 0, 0 };
    int status = 1;

    // The memory of this process contains secrets.
    setrlimit(RLIMIT_CORE, &none);
    // Writing to a connection that the other side has closed is an error to report, not a reason to end.
    signal(SIGPIPE, SIG_IGN);

    for (int i = 1; i < argc; i++) {
        [arguments addObject:[NSString stringWithUTF8String:argv[i]] ?: @""];
    }

    DAICurlTransport *transport = [[[DAICurlTransport alloc] init] autorelease];

    if (transport == nil) {
        fprintf(stderr, "The system's list of trusted certificates cannot be read.\n");
    } else {
        DAITerminal *terminal = [[[DAITerminal alloc] init] autorelease];
        DAICommand *command = [[[DAICommand alloc] initWithTransport:transport console:terminal] autorelease];

        status = [command runWithArguments:arguments];
    }
    [pool drain];
    return status;
}
