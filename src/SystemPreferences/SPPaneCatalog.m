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

#import "SPPaneCatalog.h"

@implementation SPPaneCatalog

- (void)dealloc
{
    [_directories release];
    [_groupDefinitions release];
    [_catchAll release];
    [_panes release];
    [_added release];
    [_byIdentifier release];
    [super dealloc];
}

+ (NSArray *)defaultSearchDirectories
{
    return [NSArray arrayWithObjects:
        @"/System/Library/PreferencePanes",
        @"/Library/PreferencePanes",
        [NSHomeDirectory() stringByAppendingPathComponent:@"Library/PreferencePanes"],
        nil];
}

- (instancetype)initWithSearchDirectories:(NSArray *)directories groupsPath:(NSString *)groupsPath
{
    self = [super init];
    if (self == nil)
        return nil;
    _directories = [directories copy];
    NSDictionary *groups = groupsPath != nil ? [NSDictionary dictionaryWithContentsOfFile:groupsPath] : nil;
    id definitions = [groups objectForKey:@"groups"];
    id catchAll = [groups objectForKey:@"catchAllGroupID"];
    _groupDefinitions = [definitions isKindOfClass:[NSArray class]] ? [definitions copy] : [[NSArray alloc] init];
    _catchAll = [catchAll isKindOfClass:[NSString class]] ? [catchAll copy] : @"addons";
    _added = [[NSMutableArray alloc] init];
    [self reload];
    return self;
}

- (NSString *)catchAllGroupIdentifier
{
    return _catchAll;
}

- (void)reload
{
    NSMutableArray *panes = [[NSMutableArray alloc] init];
    NSMutableDictionary *byIdentifier = [[NSMutableDictionary alloc] init];
    NSFileManager *manager = [NSFileManager defaultManager];

    for (NSString *directory in _directories) {
        NSArray *names = [[manager contentsOfDirectoryAtPath:directory error:NULL] sortedArrayUsingSelector:@selector(compare:)];
        for (NSString *name in names) {
            if (![[name pathExtension] isEqualToString:@"prefPane"])
                continue;
            SPPane *pane = [[SPPane alloc] initWithPath:[directory stringByAppendingPathComponent:name]];
            // an earlier directory wins over a later one with the same identifier
            if (pane != nil && [byIdentifier objectForKey:pane.identifier] == nil) {
                [byIdentifier setObject:pane forKey:pane.identifier];
                [panes addObject:pane];
            }
            [pane release];
        }
    }
    for (SPPane *pane in _added) {
        if ([byIdentifier objectForKey:pane.identifier] == nil) {
            [byIdentifier setObject:pane forKey:pane.identifier];
            [panes addObject:pane];
        }
    }

    // group membership: the listed groups first, the rest in the catch-all group
    NSMutableSet *listed = [NSMutableSet set];
    for (NSDictionary *group in _groupDefinitions) {
        for (NSString *identifier in [group objectForKey:@"panes"]) {
            SPPane *pane = [byIdentifier objectForKey:identifier];
            if (pane != nil) {
                pane.groupIdentifier = [group objectForKey:@"identifier"];
                [listed addObject:identifier];
            }
        }
    }
    for (SPPane *pane in panes) {
        if (![listed containsObject:pane.identifier])
            pane.groupIdentifier = _catchAll;
    }
    [_panes release];
    _panes = panes;
    [_byIdentifier release];
    _byIdentifier = byIdentifier;
}

- (NSArray *)groupIdentifiers
{
    NSMutableArray *result = [NSMutableArray array];
    for (NSDictionary *group in _groupDefinitions) {
        NSString *identifier = [group objectForKey:@"identifier"];
        if ([[self panesInGroup:identifier] count] != 0 && ![result containsObject:identifier])
            [result addObject:identifier];
    }
    if ([[self panesInGroup:_catchAll] count] != 0 && ![result containsObject:_catchAll])
        [result addObject:_catchAll];
    return result;
}

- (NSArray *)panesInGroup:(NSString *)groupIdentifier
{
    NSMutableArray *result = [NSMutableArray array];
    for (NSDictionary *group in _groupDefinitions) {
        if (![[group objectForKey:@"identifier"] isEqualToString:groupIdentifier])
            continue;
        // the group's own order
        for (NSString *identifier in [group objectForKey:@"panes"]) {
            SPPane *pane = [_byIdentifier objectForKey:identifier];
            if (pane != nil && [pane.groupIdentifier isEqualToString:groupIdentifier])
                [result addObject:pane];
        }
    }
    if ([groupIdentifier isEqualToString:_catchAll]) {
        NSMutableArray *others = [NSMutableArray array];
        for (SPPane *pane in _panes) {
            if ([pane.groupIdentifier isEqualToString:_catchAll] && ![result containsObject:pane])
                [others addObject:pane];
        }
        [others sortUsingSelector:@selector(compareLabel:)];
        [result addObjectsFromArray:others];
    }
    return result;
}

- (NSArray *)allPanes
{
    return [[_panes retain] autorelease];
}

- (SPPane *)paneWithIdentifier:(NSString *)identifier
{
    return identifier != nil ? [[[_byIdentifier objectForKey:identifier] retain] autorelease] : nil;
}

- (SPPane *)paneAtPath:(NSString *)path
{
    SPPane *pane = [[[SPPane alloc] initWithPath:path] autorelease];
    SPPane *known = [self paneWithIdentifier:pane.identifier];
    return known != nil ? known : pane;
}

- (BOOL)addPane:(SPPane *)pane
{
    if ([self paneWithIdentifier:pane.identifier] != nil)
        return NO;
    [_added addObject:pane];
    [self reload];
    return YES;
}

@end
