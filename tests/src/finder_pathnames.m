/*
 * This file is part of Darling.
 *
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import "FinderPathname.h"
#include <stdio.h>
#include <stdlib.h>

static void check(NSString *actual, NSString *expected)
{
    if (![actual isEqualToString:expected]) {
        fprintf(stderr, "expected <%s>, got <%s>\n", [expected UTF8String], [actual UTF8String]);
        exit(1);
    }
}

int main(void)
{
    @autoreleasepool {
        NSString *name = @"space \"quote\"\na\u0308";
        NSString *path = [@"/guest/files" stringByAppendingPathComponent:name];
        NSURL *item = [NSURL fileURLWithPath:path isDirectory:NO];
        NSURL *folder = [NSURL fileURLWithPath:@"/guest/files/" isDirectory:YES];
        NSURL *root = [NSURL fileURLWithPath:@"/" isDirectory:YES];

        check(FinderPathname(folder), @"/guest/files");
        check(FinderPathname(root), @"/");
        check(FinderPathname(item), path);
        check(FinderPathnamesForURLs(@[ item ]), path);
        check(FinderPathnamesForURLs(@[ item, root, folder ]),
              [NSString stringWithFormat:@"%@\n/\n/guest/files", path]);
        check(FinderCopyPathnameTitle(@[ folder ]), @"Copy “files” as Pathname");
        check(FinderCopyPathnameTitle(@[ item ]), [NSString stringWithFormat:@"Copy “%@” as Pathname", name]);
        check(FinderCopyPathnameTitle(@[ item, folder ]), @"Copy 2 Items as Pathnames");
        puts("PASS: pathname strings and titles");
    }
    return 0;
}
