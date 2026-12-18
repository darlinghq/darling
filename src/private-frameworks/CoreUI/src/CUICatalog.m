/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <CoreUI/CUICatalog.h>
#import <CoreUI/CUINamedColor.h>
#import <CoreUI/CUINamedImage.h>
#import <CoreUI/CUINamedVectorGlyph.h>
#import "CUICarParser.h"
#import <dispatch/dispatch.h>
#import <darling-stub-forwarding.h>

@implementation CUICatalog

- (void)dealloc
{
    [_carArchive release];
    _carArchive = nil;
    [_catalogURL release];
    _catalogURL = nil;
    [super dealloc];
}

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error
{
    self = [super init];
    if (self == nil) {
        if (error != NULL) {
            *error = [NSError errorWithDomain:NSCocoaErrorDomain
                                         code:NSFileReadNoSuchFileError
                                     userInfo:nil];
        }
        return nil;
    }
    NSString *path = (url != nil && [url isFileURL]) ? [url path] : nil;
    BOOL isDir = NO;
    BOOL exists = ([path length] > 0) &&
                  [[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDir];
    if (!exists || isDir) {
        if (error != NULL) {
            *error = [NSError errorWithDomain:NSCocoaErrorDomain
                                         code:NSFileReadNoSuchFileError
                                     userInfo:nil];
        }
        [self release];
        return nil;
    }
    _catalogURL = [url copy];
    return self;
}

- (instancetype)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle error:(NSError **)error
{
    if (name == nil || [name length] == 0)
        return [self initWithURL:nil error:error];
    NSBundle *resolved = bundle != nil ? bundle : [NSBundle mainBundle];
    NSURL *url = [resolved URLForResource:name withExtension:@"car"];
    if (url == nil && [[name pathExtension] caseInsensitiveCompare:@"car"] == NSOrderedSame) {
        url = [resolved URLForResource:[name stringByDeletingPathExtension] withExtension:@"car"];
    }
    return [self initWithURL:url error:error];
}

+ (instancetype)defaultUICatalogForBundle:(NSBundle *)bundle
{
    static NSMutableDictionary *cache = nil;
    NSBundle *resolved = bundle != nil ? bundle : [NSBundle mainBundle];
    NSURL *url = [resolved URLForResource:@"Assets" withExtension:@"car"];
    if (url == nil)
        return nil;
    NSString *path = [[url URLByStandardizingPath] path];
    if ([path length] == 0)
        path = [url path];
    if ([path length] == 0)
        return nil;
    NSString *key = [NSString stringWithFormat:@"%p:%@", (void *)self, path];

    @synchronized([CUICatalog class]) {
        if (cache == nil)
            cache = [[NSMutableDictionary alloc] init];
        CUICatalog *catalog = [cache objectForKey:key];
        if (catalog == nil) {
            catalog = [[self alloc] initWithURL:url error:NULL];
            if (catalog != nil) {
                [cache setObject:catalog forKey:key];
                [catalog release];
            }
        }
        return [[catalog retain] autorelease];
    }
}

+ (instancetype)systemUICatalog
{
    static CUICatalog *sysCatalog = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSBundle *bundle = [NSBundle bundleWithPath:@"/System/Library/CoreServices/SystemAppearance.bundle"];
        if (bundle != nil) {
            sysCatalog = [[CUICatalog alloc] initWithName:@"SystemAppearance" fromBundle:bundle error:NULL];
        }
    });
    return [[sysCatalog retain] autorelease];
}

- (CUICarArchive *)_ensureArchive
{
    @synchronized(self) {
        if (!_catalogParsed) {
            if (_catalogURL != nil) {
                _carArchive = [[CUICarArchive alloc] initWithURL:_catalogURL];
            }
            _catalogParsed = YES;
        }
        return (CUICarArchive *)_carArchive;
    }
}

- (NSArray *)appearanceNames
{
    CUICarArchive *archive = [self _ensureArchive];
    NSArray *names = [archive appearanceNames];
    return (names != nil) ? names : [NSArray array];
}

- (CUINamedColor *)colorWithName:(NSString *)name
                    displayGamut:(NSInteger)gamut
                     deviceIdiom:(NSInteger)idiom
                  appearanceName:(NSString *)appearanceName
{
    if (name == nil || [name length] == 0)
        return nil;
    CUICarArchive *archive = [self _ensureArchive];
    if (archive == nil)
        return nil;
    NSString *matched = nil;
    CGColorRef cg = [archive copyColorForName:name
                                 displayGamut:gamut
                                  deviceIdiom:idiom
                               appearanceName:appearanceName
                            matchedAppearance:&matched];
    if (cg == NULL)
        return nil;
    // Only a color matched to the dark key is dark; Aqua, UIAppearance* and empty names map to System.
    NSString *resolved = [matched isEqualToString:@"NSAppearanceNameDarkAqua"]
        ? @"NSAppearanceNameDarkAqua" : @"NSAppearanceNameSystem";
    CUINamedColor *color = [[CUINamedColor alloc] initWithName:name
                                                       cgColor:cg
                                               systemColorName:nil
                                     substituteWithSystemColor:NO
                                                    appearance:resolved];
    CGColorRelease(cg);
    return [color autorelease];
}

- (CUINamedImage *)imageWithName:(NSString *)name
                     scaleFactor:(double)scaleFactor
                    displayGamut:(NSInteger)gamut
                 layoutDirection:(NSInteger)layoutDirection
                  appearanceName:(NSString *)appearanceName
                          locale:(NSLocale *)locale
{
    (void)name;
    (void)scaleFactor;
    (void)gamut;
    (void)layoutDirection;
    (void)appearanceName;
    (void)locale;
    return nil;
}

- (CUINamedVectorGlyph *)namedVectorGlyphWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                      deviceIdiom:(NSInteger)idiom
                                  layoutDirection:(NSInteger)layoutDirection
                                        glyphSize:(NSInteger)glyphSize
                                      glyphWeight:(NSInteger)glyphWeight
                                   glyphPointSize:(double)glyphPointSize
                                   appearanceName:(NSString *)appearanceName
                                           locale:(NSLocale *)locale
{
    (void)name;
    (void)scaleFactor;
    (void)idiom;
    (void)layoutDirection;
    (void)glyphSize;
    (void)glyphWeight;
    (void)glyphPointSize;
    (void)appearanceName;
    (void)locale;
    return nil;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
