/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <CoreSpotlight/CSSearchableItemAttributeSet.h>
#import <CoreSpotlight/CSSearchableItemAttributeSet_General.h>
#import <CoreSpotlight/CSSearchableItemAttributeSet_Documents.h>
#import <objc/runtime.h>

__attribute__((visibility("hidden")))
static id CSDeepCopyValue(id value)
{
    if (value == nil) {
        return nil;
    }
    if ([value isKindOfClass:[NSArray class]]) {
        NSArray *src = (NSArray *)value;
        NSMutableArray *dst = [[NSMutableArray alloc] initWithCapacity:[src count]];
        for (id elem in src) {
            id copyElem = CSDeepCopyValue(elem);
            if (copyElem != nil) {
                [dst addObject:copyElem];
                [copyElem release];
            }
        }
        NSArray *frozen = [dst copy];
        [dst release];
        return frozen;
    }
    if ([value isKindOfClass:[NSDictionary class]]) {
        NSDictionary *src = (NSDictionary *)value;
        NSMutableDictionary *dst = [[NSMutableDictionary alloc] initWithCapacity:[src count]];
        for (id key in src) {
            id copyKey = [key conformsToProtocol:@protocol(NSCopying)] ? [((id<NSCopying>)key) copyWithZone:NULL] : [key retain];
            id copyVal = CSDeepCopyValue([src objectForKey:key]);
            if (copyKey != nil && copyVal != nil) {
                [dst setObject:copyVal forKey:copyKey];
            }
            [copyKey release];
            [copyVal release];
        }
        NSDictionary *frozen = [dst copy];
        [dst release];
        return frozen;
    }
    if ([value conformsToProtocol:@protocol(NSCopying)]) {
        return [((id<NSCopying>)value) copyWithZone:NULL];
    }
    return [value retain];
}

__attribute__((visibility("hidden")))
static NSSet *CSAllowedAttributeClasses(void)
{
    return [NSSet setWithObjects:[NSDictionary class],
            [NSArray class], [NSString class], [CSLocalizedString class],
            [NSNumber class], [NSDate class], [NSData class], [NSURL class], [NSNull class], nil];
}

__attribute__((visibility("hidden")))
static BOOL CSArrayOfStrings(id value)
{
    if (![value isKindOfClass:[NSArray class]]) {
        return NO;
    }
    for (id elem in (NSArray *)value) {
        if (![elem isKindOfClass:[NSString class]]) {
            return NO;
        }
    }
    return YES;
}

__attribute__((visibility("hidden")))
static BOOL CSAttributeValueIsValid(NSString *key, id value)
{
    static NSDictionary *types = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        Class str = [NSString class], arr = [NSArray class], url = [NSURL class];
        Class num = [NSNumber class], date = [NSDate class], data = [NSData class];
        types = [[NSDictionary alloc] initWithObjectsAndKeys:
            str, @"displayName", arr, @"alternateNames", str, @"path",
            url, @"contentURL", url, @"thumbnailURL", data, @"thumbnailData",
            url, @"darkThumbnailURL", str, @"relatedUniqueIdentifier",
            str, @"weakRelatedUniqueIdentifier", date, @"metadataModificationDate",
            str, @"contentType", arr, @"contentTypeTree", arr, @"keywords",
            str, @"title", str, @"version", num, @"userCreated", num, @"userOwned",
            num, @"userCurated", num, @"rankingHint", str, @"domainIdentifier",
            num, @"supportsPhoneCall", num, @"supportsNavigation",
            str, @"containerTitle", str, @"containerDisplayName",
            str, @"containerIdentifier", num, @"containerOrder",
            arr, @"providerDataTypeIdentifiers", arr, @"providerFileTypeIdentifiers",
            arr, @"providerInPlaceFileTypeIdentifiers", str, @"subject", str, @"theme",
            str, @"contentDescription", str, @"identifier", arr, @"audiences",
            num, @"fileSize", num, @"pageCount", num, @"pageWidth", num, @"pageHeight",
            str, @"securityMethod", str, @"creator", arr, @"encodingApplications",
            str, @"kind", arr, @"fontNames", date, @"contentModificationDate",
            str, @"textContent", nil];
    });
    Class expected = [types objectForKey:key];
    if (expected == Nil) {
        return YES;
    }
    if (![value isKindOfClass:expected]) {
        return NO;
    }
    return expected != [NSArray class] || CSArrayOfStrings(value);
}

__attribute__((visibility("hidden")))
static BOOL CSAttributeDictionaryIsValid(NSDictionary *dict, BOOL typed)
{
    for (id key in dict) {
        if (![key isKindOfClass:[NSString class]]) {
            return NO;
        }
        if (typed && !CSAttributeValueIsValid(key, [dict objectForKey:key])) {
            return NO;
        }
    }
    return YES;
}

@implementation CSSearchableItemAttributeSet

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
    return [self initWithItemContentType:@""];
}

- (instancetype)initWithItemContentType:(nonnull NSString *)itemContentType
{
    if (![itemContentType isKindOfClass:[NSString class]]) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _attributes = [[NSMutableDictionary alloc] init];
        _customAttributes = [[NSMutableDictionary alloc] init];
        if ([itemContentType length] > 0) {
            NSString *copied = [itemContentType copy];
            [_attributes setObject:copied forKey:@"contentType"];
            [copied release];
        }
    }
    return self;
}

- (instancetype)initWithContentType:(nonnull UTType *)contentType
{
    if (![contentType isKindOfClass:[UTType class]] || [contentType identifier] == nil) {
        [self release];
        return nil;
    }
    return [self initWithItemContentType:[contentType identifier]];
}

- (void)dealloc
{
    [_attributes release];
    [_customAttributes release];
    [super dealloc];
}

- (id)_csObjectForKey:(NSString *)key { return [[[_attributes objectForKey:key] retain] autorelease]; }

- (void)_csSetCopiedObject:(id)value forKey:(NSString *)key
{
    if (value == nil) {
        [_attributes removeObjectForKey:key];
        return;
    }
    id copied = CSDeepCopyValue(value);
    if (copied != nil) {
        [_attributes setObject:copied forKey:key];
        [copied release];
    }
}

- (void)_csSetRetainedObject:(id)value forKey:(NSString *)key
{
    if (value == nil) {
        [_attributes removeObjectForKey:key];
    } else {
        [_attributes setObject:value forKey:key];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    CSSearchableItemAttributeSet *copy = [[[self class] allocWithZone:zone] initWithItemContentType:@""];
    for (NSString *key in _attributes) {
        id valCopy = CSDeepCopyValue([_attributes objectForKey:key]);
        if (valCopy != nil) {
            [copy->_attributes setObject:valCopy forKey:key];
            [valCopy release];
        }
    }
    for (NSString *key in _customAttributes) {
        id valCopy = CSDeepCopyValue([_customAttributes objectForKey:key]);
        if (valCopy != nil) {
            [copy->_customAttributes setObject:valCopy forKey:key];
            [valCopy release];
        }
    }
    return copy;
}

- (BOOL)isEqual:(id)other
{
    if (other == self) {
        return YES;
    }
    if (![other isKindOfClass:[CSSearchableItemAttributeSet class]]) {
        return NO;
    }
    CSSearchableItemAttributeSet *o = (CSSearchableItemAttributeSet *)other;
    return [_attributes isEqual:o->_attributes] && [_customAttributes isEqual:o->_customAttributes];
}

- (NSUInteger)hash { return [_attributes hash] ^ [_customAttributes hash]; }

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeObject:_attributes forKey:@"attributes"];
        [coder encodeObject:_customAttributes forKey:@"customAttributes"];
    }
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }
    NSSet *allowed = CSAllowedAttributeClasses();
    NSDictionary *attrs = [coder decodeObjectOfClasses:allowed forKey:@"attributes"];
    NSDictionary *custom = [coder decodeObjectOfClasses:allowed forKey:@"customAttributes"];
    if (([coder respondsToSelector:@selector(error)] && [coder error] != nil) ||
        (attrs != nil && ![attrs isKindOfClass:[NSDictionary class]]) ||
        (custom != nil && ![custom isKindOfClass:[NSDictionary class]]) ||
        (attrs != nil && !CSAttributeDictionaryIsValid(attrs, YES)) ||
        (custom != nil && !CSAttributeDictionaryIsValid(custom, NO))) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _attributes = attrs ? [attrs mutableCopy] : [[NSMutableDictionary alloc] init];
        _customAttributes = custom ? [custom mutableCopy] : [[NSMutableDictionary alloc] init];
    }
    return self;
}

@end

@implementation CSSearchableItemAttributeSet (CSCustomAttributes)

- (void)setValue:(nullable id<NSSecureCoding>)value forCustomKey:(CSCustomAttributeKey *)key
{
    if (![key isKindOfClass:[CSCustomAttributeKey class]] || [key keyName] == nil) {
        return;
    }
    if (value == nil) {
        [_customAttributes removeObjectForKey:[key keyName]];
        return;
    }
    id copied = CSDeepCopyValue(value);
    if (copied != nil) {
        [_customAttributes setObject:copied forKey:[key keyName]];
        [copied release];
    }
}

- (nullable id<NSSecureCoding>)valueForCustomKey:(CSCustomAttributeKey *)key
{
    if (![key isKindOfClass:[CSCustomAttributeKey class]] || [key keyName] == nil) {
        return nil;
    }
    return [[[_customAttributes objectForKey:[key keyName]] retain] autorelease];
}

@end

#define CS_COPY_PROP(type, getter, setter, key) \
- (type)getter { return [self _csObjectForKey:(key)]; } \
- (void)setter:(type)value { [self _csSetCopiedObject:value forKey:(key)]; }

#define CS_STRONG_PROP(type, getter, setter, key) \
- (type)getter { return [self _csObjectForKey:(key)]; } \
- (void)setter:(type)value { [self _csSetRetainedObject:value forKey:(key)]; }

@implementation CSSearchableItemAttributeSet (CSGeneral)
CS_COPY_PROP(NSString *, displayName, setDisplayName, @"displayName")
CS_COPY_PROP(NSArray<NSString *> *, alternateNames, setAlternateNames, @"alternateNames")
CS_COPY_PROP(NSString *, path, setPath, @"path")
CS_STRONG_PROP(NSURL *, contentURL, setContentURL, @"contentURL")
CS_STRONG_PROP(NSURL *, thumbnailURL, setThumbnailURL, @"thumbnailURL")
CS_COPY_PROP(NSData *, thumbnailData, setThumbnailData, @"thumbnailData")
CS_STRONG_PROP(NSURL *, darkThumbnailURL, setDarkThumbnailURL, @"darkThumbnailURL")
CS_COPY_PROP(NSString *, relatedUniqueIdentifier, setRelatedUniqueIdentifier, @"relatedUniqueIdentifier")
CS_COPY_PROP(NSString *, weakRelatedUniqueIdentifier, setWeakRelatedUniqueIdentifier, @"weakRelatedUniqueIdentifier")
CS_STRONG_PROP(NSDate *, metadataModificationDate, setMetadataModificationDate, @"metadataModificationDate")
CS_COPY_PROP(NSString *, contentType, setContentType, @"contentType")
CS_COPY_PROP(NSArray<NSString *> *, contentTypeTree, setContentTypeTree, @"contentTypeTree")
CS_COPY_PROP(NSArray<NSString *> *, keywords, setKeywords, @"keywords")
CS_COPY_PROP(NSString *, title, setTitle, @"title")
CS_COPY_PROP(NSString *, version, setVersion, @"version")
CS_STRONG_PROP(NSNumber *, isUserCreated, setUserCreated, @"userCreated")
CS_STRONG_PROP(NSNumber *, isUserOwned, setUserOwned, @"userOwned")
CS_STRONG_PROP(NSNumber *, isUserCurated, setUserCurated, @"userCurated")
CS_STRONG_PROP(NSNumber *, rankingHint, setRankingHint, @"rankingHint")
CS_COPY_PROP(NSString *, domainIdentifier, setDomainIdentifier, @"domainIdentifier")
@end

@implementation CSSearchableItemAttributeSet (CSActionExtras)
CS_STRONG_PROP(NSNumber *, supportsPhoneCall, setSupportsPhoneCall, @"supportsPhoneCall")
CS_STRONG_PROP(NSNumber *, supportsNavigation, setSupportsNavigation, @"supportsNavigation")
@end

@implementation CSSearchableItemAttributeSet (CSContainment)
CS_COPY_PROP(NSString *, containerTitle, setContainerTitle, @"containerTitle")
CS_COPY_PROP(NSString *, containerDisplayName, setContainerDisplayName, @"containerDisplayName")
CS_COPY_PROP(NSString *, containerIdentifier, setContainerIdentifier, @"containerIdentifier")
CS_STRONG_PROP(NSNumber *, containerOrder, setContainerOrder, @"containerOrder")
@end

@implementation CSSearchableItemAttributeSet (CSItemProvider)
CS_COPY_PROP(NSArray<NSString *> *, providerDataTypeIdentifiers, setProviderDataTypeIdentifiers, @"providerDataTypeIdentifiers")
CS_COPY_PROP(NSArray<NSString *> *, providerFileTypeIdentifiers, setProviderFileTypeIdentifiers, @"providerFileTypeIdentifiers")
CS_COPY_PROP(NSArray<NSString *> *, providerInPlaceFileTypeIdentifiers, setProviderInPlaceFileTypeIdentifiers, @"providerInPlaceFileTypeIdentifiers")
@end

@implementation CSSearchableItemAttributeSet (CSDocuments)

- (void)moveFrom:(CSSearchableItemAttributeSet *)sourceAttributeSet
{
    if (sourceAttributeSet == nil || sourceAttributeSet == self) {
        return;
    }
    [_attributes setDictionary:sourceAttributeSet->_attributes];
    [_customAttributes setDictionary:sourceAttributeSet->_customAttributes];
    [sourceAttributeSet->_attributes removeAllObjects];
    [sourceAttributeSet->_customAttributes removeAllObjects];
}

CS_COPY_PROP(NSString *, subject, setSubject, @"subject")
CS_COPY_PROP(NSString *, theme, setTheme, @"theme")
CS_COPY_PROP(NSString *, contentDescription, setContentDescription, @"contentDescription")
CS_COPY_PROP(NSString *, identifier, setIdentifier, @"identifier")
CS_COPY_PROP(NSArray<NSString *> *, audiences, setAudiences, @"audiences")
CS_STRONG_PROP(NSNumber *, fileSize, setFileSize, @"fileSize")
CS_STRONG_PROP(NSNumber *, pageCount, setPageCount, @"pageCount")
CS_STRONG_PROP(NSNumber *, pageWidth, setPageWidth, @"pageWidth")
CS_STRONG_PROP(NSNumber *, pageHeight, setPageHeight, @"pageHeight")
CS_COPY_PROP(NSString *, securityMethod, setSecurityMethod, @"securityMethod")
CS_COPY_PROP(NSString *, creator, setCreator, @"creator")
CS_COPY_PROP(NSArray<NSString *> *, encodingApplications, setEncodingApplications, @"encodingApplications")
CS_COPY_PROP(NSString *, kind, setKind, @"kind")
CS_COPY_PROP(NSArray<NSString *> *, fontNames, setFontNames, @"fontNames")
@end

@implementation CSSearchableItemAttributeSet (CSMedia)
CS_STRONG_PROP(NSDate *, contentModificationDate, setContentModificationDate, @"contentModificationDate")
CS_STRONG_PROP(NSDate *, addedDate, setAddedDate, @"addedDate")
CS_STRONG_PROP(NSNumber *, duration, setDuration, @"duration")
CS_STRONG_PROP(NSNumber *, isStreamable, setStreamable, @"streamable")
CS_STRONG_PROP(NSNumber *, deliveryType, setDeliveryType, @"deliveryType")
CS_STRONG_PROP(NSNumber *, isLocal, setLocal, @"local")
CS_STRONG_PROP(NSNumber *, playCount, setPlayCount, @"playCount")
CS_COPY_PROP(NSArray<NSString *> *, codecs, setCodecs, @"codecs")
CS_COPY_PROP(NSArray<NSString *> *, languages, setLanguages, @"languages")
CS_STRONG_PROP(NSNumber *, audioBitRate, setAudioBitRate, @"audioBitRate")
CS_STRONG_PROP(NSNumber *, audioChannelCount, setAudioChannelCount, @"audioChannelCount")
CS_STRONG_PROP(NSNumber *, audioSampleRate, setAudioSampleRate, @"audioSampleRate")
CS_COPY_PROP(NSString *, genre, setGenre, @"genre")
CS_STRONG_PROP(NSNumber *, audioTrackNumber, setAudioTrackNumber, @"audioTrackNumber")
CS_COPY_PROP(NSString *, artist, setArtist, @"artist")
CS_COPY_PROP(NSString *, album, setAlbum, @"album")
@end

@implementation CSSearchableItemAttributeSet (CSMessaging)
CS_COPY_PROP(NSString *, textContent, setTextContent, @"textContent")
@end

#if __OBJC2__
static const void *kCSUserActivityContentAttributeSetKey = &kCSUserActivityContentAttributeSetKey;

@implementation NSUserActivity (CSSearchableItemAttributeSet)

- (CSSearchableItemAttributeSet *)contentAttributeSet
{
    CSSearchableItemAttributeSet *set = objc_getAssociatedObject(self, kCSUserActivityContentAttributeSetKey);
    return [[set retain] autorelease];
}

- (void)setContentAttributeSet:(CSSearchableItemAttributeSet *)contentAttributeSet
{
    objc_setAssociatedObject(self, kCSUserActivityContentAttributeSetKey, contentAttributeSet, OBJC_ASSOCIATION_COPY);
}

@end
#endif
