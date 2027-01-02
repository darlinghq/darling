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

NSString *FinderPathname(NSURL *url)
{
    NSString *path = [url path];
    NSUInteger end = [path length];
    while (end > 1 && [path characterAtIndex:end - 1] == '/')
        --end;
    return end == [path length] ? path : [path substringToIndex:end];
}

NSString *FinderPathnamesForURLs(NSArray<NSURL *> *urls)
{
    NSMutableArray<NSString *> *paths = [NSMutableArray arrayWithCapacity:urls.count];
    for (NSURL *url in urls)
        [paths addObject:FinderPathname(url)];
    return [paths componentsJoinedByString:@"\n"];
}

NSString *FinderCopyPathnameTitle(NSArray<NSURL *> *urls)
{
    if (urls.count == 1) {
        NSURL *url = [urls objectAtIndex:0];
        NSString *name = [[NSFileManager defaultManager] displayNameAtPath:FinderPathname(url)];
        return [NSString stringWithFormat:@"Copy “%@” as Pathname", name ?: [url lastPathComponent]];
    }
    return [NSString stringWithFormat:@"Copy %lu Items as Pathnames", (unsigned long) urls.count];
}
