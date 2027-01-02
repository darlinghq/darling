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
#include <sys/attr.h>
#include <sys/param.h>
#include <unistd.h>

// The name as it is stored on the disk. URLs spell accented letters decomposed whatever the disk has, and a program outside
// Darling finds a file only under the name it was made with.
static NSString *FinderStoredName(NSString *path)
{
    struct attrlist wanted = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_NAME };
    struct {
        uint32_t length;
        attrreference_t name;
        char text[3 * NAME_MAX + 1];
    } __attribute__((aligned(4), packed)) found;
    if (getattrlist([path fileSystemRepresentation], &wanted, &found, sizeof(found), FSOPT_NOFOLLOW) != 0)
        return nil;
    return [NSString stringWithUTF8String:(const char *) &found.name + found.name.attr_dataoffset];
}

NSString *FinderPathname(NSURL *url)
{
    NSString *path = [url path];
    NSUInteger end = [path length];
    while (end > 1 && [path characterAtIndex:end - 1] == '/')
        --end;
    if (end != [path length])
        path = [path substringToIndex:end];
    if ([path canBeConvertedToEncoding:NSASCIIStringEncoding])
        return path;

    NSMutableArray<NSString *> *names = [[path componentsSeparatedByString:@"/"] mutableCopy];
    for (NSUInteger i = 0; i < names.count; i++) {
        NSString *name = [names objectAtIndex:i];
        if ([name canBeConvertedToEncoding:NSASCIIStringEncoding])
            continue;
        NSString *stored = FinderStoredName([[names subarrayWithRange:NSMakeRange(0, i + 1)] componentsJoinedByString:@"/"]);
        // The root of a volume can have another name than its mount point
        if ([[stored decomposedStringWithCanonicalMapping] isEqual:[name decomposedStringWithCanonicalMapping]])
            [names replaceObjectAtIndex:i withObject:stored];
    }
    return [names componentsJoinedByString:@"/"];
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
