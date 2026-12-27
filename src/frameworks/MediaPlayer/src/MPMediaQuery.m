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

#import <MediaPlayer/MediaPlayer.h>

// Queries of the media library, see MPMediaLibrary.m.

static BOOL sameOrEqual(id a, id b) {
    return a == b || [a isEqual: b];
}

@implementation MPMediaPredicate

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    return [self init];
}

- (void) encodeWithCoder: (NSCoder *) coder {
}

@end

@implementation MPMediaPropertyPredicate

@synthesize value = _value, property = _property, comparisonType = _comparisonType;

+ (MPMediaPropertyPredicate *) predicateWithValue: (id) value forProperty: (NSString *) property {
    return [self predicateWithValue: value forProperty: property comparisonType: MPMediaPredicateComparisonEqualTo];
}

+ (MPMediaPropertyPredicate *) predicateWithValue: (id) value forProperty: (NSString *) property comparisonType: (MPMediaPredicateComparison) comparisonType {
    // A filter also accepts these properties of playlists.
    if (![MPMediaItem canFilterByProperty: property] && ![@[ @"playlistPersistentID", @"name", @"playlistAttributes" ] containsObject: property ?: @""])
        [NSException raise: NSInvalidArgumentException format: @"MPMediaPropertyPredicate cannot filter using the %@ property.", property];
    MPMediaPropertyPredicate *predicate = [[[self alloc] init] autorelease];
    predicate->_value = [value copy];
    predicate->_property = [property copy];
    predicate->_comparisonType = comparisonType;
    return predicate;
}

- (void) dealloc {
    [_value release];
    [_property release];
    [super dealloc];
}

- (BOOL) isEqual: (id) object {
    if (![object isKindOfClass: [MPMediaPropertyPredicate class]])
        return NO;
    MPMediaPropertyPredicate *other = object;
    return _comparisonType == other->_comparisonType && sameOrEqual(_property, other->_property) && sameOrEqual(_value, other->_value);
}

- (NSUInteger) hash {
    return [_property hash] ^ [_value hash];
}

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    self = [super initWithCoder: coder];
    if (self) {
        NSSet *values = [NSSet setWithObjects: [NSString class], [NSNumber class], [NSDate class], [NSURL class], nil];
        _value = [[coder decodeObjectOfClasses: values forKey: @"value"] copy];
        // Darling's unarchiver does not hold property list values to the class.
        NSString *property = [coder decodeObjectOfClass: [NSString class] forKey: @"property"];
        if (![property isKindOfClass: [NSString class]]) {
            [self release];
            return nil;
        }
        _property = [property copy];
        _comparisonType = [coder decodeIntegerForKey: @"comparisonType"];
    }
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeObject: _value forKey: @"value"];
    [coder encodeObject: _property forKey: @"property"];
    [coder encodeInteger: _comparisonType forKey: @"comparisonType"];
}

@end

@implementation MPMediaQuery

@synthesize groupingType = _groupingType;

- (instancetype) initWithFilterPredicates: (NSSet *) filterPredicates {
    self = [super init];
    if (self)
        self.filterPredicates = filterPredicates;
    return self;
}

- (instancetype) init {
    return [self initWithFilterPredicates: nil];
}

- (void) dealloc {
    [_filterPredicates release];
    [super dealloc];
}

- (NSSet *) filterPredicates {
    return [[_filterPredicates retain] autorelease];
}

// An empty set reads back as nil.
- (void) setFilterPredicates: (NSSet *) filterPredicates {
    NSSet *old = _filterPredicates;
    _filterPredicates = [filterPredicates count] > 0 ? [filterPredicates copy] : nil;
    [old release];
}

- (void) addFilterPredicate: (MPMediaPredicate *) predicate {
    self.filterPredicates = [_filterPredicates ?: [NSSet set] setByAddingObject: predicate];
}

- (void) removeFilterPredicate: (MPMediaPredicate *) predicate {
    NSMutableSet *predicates = [NSMutableSet setWithSet: _filterPredicates ?: [NSSet set]];
    [predicates removeObject: predicate];
    self.filterPredicates = predicates;
}

- (id) copyWithZone: (NSZone *) zone {
    MPMediaQuery *copy = [[[self class] allocWithZone: zone] initWithFilterPredicates: _filterPredicates];
    copy.groupingType = _groupingType;
    return copy;
}

- (BOOL) isEqual: (id) object {
    if (![object isKindOfClass: [MPMediaQuery class]])
        return NO;
    MPMediaQuery *other = object;
    return _groupingType == other->_groupingType && sameOrEqual(_filterPredicates, other->_filterPredicates);
}

- (NSUInteger) hash {
    return [_filterPredicates hash] ^ _groupingType;
}

+ (BOOL) supportsSecureCoding {
    return YES;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    NSSet *classes = [NSSet setWithObjects: [NSSet class], [MPMediaPredicate class], nil];
    self = [self initWithFilterPredicates: [coder decodeObjectOfClasses: classes forKey: @"filterPredicates"]];
    if (self)
        _groupingType = [coder decodeIntegerForKey: @"groupingType"];
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeObject: _filterPredicates forKey: @"filterPredicates"];
    [coder encodeInteger: _groupingType forKey: @"groupingType"];
}

// What macOS answers without permission to use the library.
- (NSArray *) items {
    return nil;
}

- (NSArray *) collections {
    return nil;
}

- (NSArray *) itemSections {
    return nil;
}

- (NSArray *) collectionSections {
    return nil;
}

static MPMediaQuery *query(MPMediaGrouping grouping, MPMediaType types, NSNumber *compilation) {
    MPMediaQuery *query = [[[MPMediaQuery alloc] init] autorelease];
    query.groupingType = grouping;
    if (types)
        [query addFilterPredicate: [MPMediaPropertyPredicate predicateWithValue: @(types) forProperty: MPMediaItemPropertyMediaType]];
    if (compilation)
        [query addFilterPredicate: [MPMediaPropertyPredicate predicateWithValue: compilation forProperty: @"isCompilation"]];
    return query;
}

static const MPMediaType songs = MPMediaTypeMusic | MPMediaTypeMusicVideo;

+ (MPMediaQuery *) albumsQuery {
    return query(MPMediaGroupingAlbum, songs, nil);
}

// On macOS this and +compilationsQuery compare isCompilation in a way that is not public.
+ (MPMediaQuery *) artistsQuery {
    return query(MPMediaGroupingArtist, songs, @NO);
}

+ (MPMediaQuery *) songsQuery {
    return query(MPMediaGroupingTitle, songs, nil);
}

+ (MPMediaQuery *) playlistsQuery {
    return query(MPMediaGroupingPlaylist, 0, nil);
}

+ (MPMediaQuery *) podcastsQuery {
    return query(MPMediaGroupingPodcastTitle, MPMediaTypePodcast | MPMediaTypeVideoPodcast, nil);
}

+ (MPMediaQuery *) audiobooksQuery {
    return query(MPMediaGroupingAlbum, MPMediaTypeAudioBook, nil);
}

+ (MPMediaQuery *) compilationsQuery {
    return query(MPMediaGroupingAlbum, songs, @YES);
}

+ (MPMediaQuery *) composersQuery {
    return query(MPMediaGroupingComposer, songs, nil);
}

+ (MPMediaQuery *) genresQuery {
    return query(MPMediaGroupingGenre, songs, nil);
}

@end
