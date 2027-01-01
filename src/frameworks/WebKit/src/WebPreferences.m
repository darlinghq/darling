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

// Used by the macOS framework and by the Mac Catalyst WebKitLegacy.

#import <Foundation/Foundation.h>
#if !defined(__ppc__)
#include <dispatch/dispatch.h>
#endif
#include <pthread.h>
#import <darling-stub-forwarding.h>

@class WebPreferences;

static pthread_mutex_t gNamedPreferencesLock = PTHREAD_MUTEX_INITIALIZER;
static NSMutableDictionary<NSString *, WebPreferences *> *gNamedPreferences = nil;

@interface WebPreferences : NSObject {
    NSString *_identifier;
    NSString *_standardFontFamily;
    NSString *_fixedFontFamily;
    int _defaultFontSize;
    int _defaultFixedFontSize;
    BOOL _javaScriptEnabled;
    BOOL _javaScriptCanOpenWindowsAutomatically;
    BOOL _loadsImagesAutomatically;
    BOOL _allowsAnimatedImages;
    BOOL _allowsAnimatedImageLooping;
    BOOL _plugInsEnabled;
    BOOL _userStyleSheetEnabled;
    BOOL _autosaves;
    NSURL *_userStyleSheetLocation;
    NSMutableDictionary *_values;    // the keys without an instance variable, when set
}
@end

@implementation WebPreferences

#if defined(__ppc__)
static WebPreferences *gStandardPreferences = nil;
static void createStandardPreferences(void) {
    gStandardPreferences = [[WebPreferences alloc] init];
}
+ (WebPreferences *)standardPreferences {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, createStandardPreferences);
    return gStandardPreferences;
}
#else
+ (WebPreferences *)standardPreferences {
    static WebPreferences *shared = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        shared = [[WebPreferences alloc] init];
    });
    return shared;
}
#endif

- (void)_initializeDefaultsWithIdentifier:(NSString *)identifier {
    _identifier = identifier;
    _standardFontFamily = [@"Times" copy];
    _fixedFontFamily = [@"Courier" copy];
    _defaultFontSize = 16;
    _defaultFixedFontSize = 13;
    _javaScriptEnabled = YES;
    _loadsImagesAutomatically = YES;
    _allowsAnimatedImages = YES;
    _allowsAnimatedImageLooping = YES;
    _plugInsEnabled = YES;
}

- (instancetype)init {
    return [self initWithIdentifier:nil];
}

- (instancetype)initWithIdentifier:(NSString *)anIdentifier {
    if (anIdentifier != nil && [anIdentifier length] > 0) {
        NSString *key = [anIdentifier copy];
        pthread_mutex_lock(&gNamedPreferencesLock);
        if (gNamedPreferences == nil) {
            gNamedPreferences = [[NSMutableDictionary alloc] init];
        }
        WebPreferences *existing = [gNamedPreferences objectForKey:key];
        if (existing != nil) {
            [existing retain];
            pthread_mutex_unlock(&gNamedPreferencesLock);
            [key release];
            [self release];
            return existing;
        }
        self = [super init];
        if (self != nil) {
            [self _initializeDefaultsWithIdentifier:key];
            [gNamedPreferences setObject:self forKey:_identifier];
        } else {
            [key release];
        }
        pthread_mutex_unlock(&gNamedPreferencesLock);
        return self;
    }

    if ((self = [super init])) {
        [self _initializeDefaultsWithIdentifier:nil];
    }
    return self;
}

- (void)dealloc {
    [_identifier release];
    [_standardFontFamily release];
    [_fixedFontFamily release];
    [_userStyleSheetLocation release];
    [_values release];
    [super dealloc];
}

- (NSString *)identifier { return [[_identifier retain] autorelease]; }
- (BOOL)autosaves { return _autosaves; }
- (void)setAutosaves:(BOOL)flag { _autosaves = flag; }

// The web views that use these preferences send them to the runner again.
- (void)_changed {
    [[NSNotificationCenter defaultCenter] postNotificationName:@"WebPreferencesChangedNotification" object:self];
}

- (void)_setValue:(id)value forPreference:(NSString *)key {
    if (_values == nil) {
        _values = [[NSMutableDictionary alloc] init];
    }
    if (value != nil) {
        [_values setObject:value forKey:key];
    } else {
        [_values removeObjectForKey:key];
    }
    [self _changed];
}

- (NSString *)standardFontFamily { return [[_standardFontFamily retain] autorelease]; }
- (void)setStandardFontFamily:(NSString *)family {
    NSString *copy = [family copy] ?: [@"Times" copy];
    [_standardFontFamily release];
    _standardFontFamily = copy;
    [self _changed];
}
- (int)defaultFontSize { return _defaultFontSize; }
- (void)setDefaultFontSize:(int)size { _defaultFontSize = size > 0 ? size : 16; [self _changed]; }

- (NSString *)fixedFontFamily { return [[_fixedFontFamily retain] autorelease]; }
- (void)setFixedFontFamily:(NSString *)family {
    NSString *copy = [family copy] ?: [@"Courier" copy];
    [_fixedFontFamily release];
    _fixedFontFamily = copy;
    [self _changed];
}
- (int)defaultFixedFontSize { return _defaultFixedFontSize; }
- (void)setDefaultFixedFontSize:(int)size { _defaultFixedFontSize = size > 0 ? size : 13; [self _changed]; }

- (BOOL)isJavaScriptEnabled { return _javaScriptEnabled; }
- (void)setJavaScriptEnabled:(BOOL)flag { _javaScriptEnabled = flag; [self _changed]; }
- (BOOL)javaScriptCanOpenWindowsAutomatically { return _javaScriptCanOpenWindowsAutomatically; }
- (void)setJavaScriptCanOpenWindowsAutomatically:(BOOL)flag { _javaScriptCanOpenWindowsAutomatically = flag; [self _changed]; }
- (BOOL)loadsImagesAutomatically { return _loadsImagesAutomatically; }
- (void)setLoadsImagesAutomatically:(BOOL)flag { _loadsImagesAutomatically = flag; [self _changed]; }
- (BOOL)allowsAnimatedImages { return _allowsAnimatedImages; }
- (void)setAllowsAnimatedImages:(BOOL)flag { _allowsAnimatedImages = flag; [self _changed]; }
- (BOOL)allowsAnimatedImageLooping { return _allowsAnimatedImageLooping; }
- (void)setAllowsAnimatedImageLooping:(BOOL)flag { _allowsAnimatedImageLooping = flag; [self _changed]; }
- (BOOL)arePlugInsEnabled { return _plugInsEnabled; }
- (void)setPlugInsEnabled:(BOOL)flag { _plugInsEnabled = flag; [self _changed]; }
- (BOOL)userStyleSheetEnabled { return _userStyleSheetEnabled; }
- (void)setUserStyleSheetEnabled:(BOOL)flag { _userStyleSheetEnabled = flag; [self _changed]; }
- (NSURL *)userStyleSheetLocation { return [[_userStyleSheetLocation retain] autorelease]; }
- (void)setUserStyleSheetLocation:(NSURL *)loc {
    if (loc != _userStyleSheetLocation) {
        [_userStyleSheetLocation release];
        _userStyleSheetLocation = [loc retain];
        [self _changed];
    }
}

- (NSString *)sansSerifFontFamily { NSString *value = [_values objectForKey:@"sansSerifFontFamily"]; return value ? [[value retain] autorelease] : @"Helvetica"; }
- (void)setSansSerifFontFamily:(NSString *)family { [self _setValue:[[family copy] autorelease] forPreference:@"sansSerifFontFamily"]; }
- (NSString *)serifFontFamily { NSString *value = [_values objectForKey:@"serifFontFamily"]; return value ? [[value retain] autorelease] : @"Times"; }
- (void)setSerifFontFamily:(NSString *)family { [self _setValue:[[family copy] autorelease] forPreference:@"serifFontFamily"]; }
- (NSString *)cursiveFontFamily { NSString *value = [_values objectForKey:@"cursiveFontFamily"]; return value ? [[value retain] autorelease] : @"Apple Chancery"; }
- (void)setCursiveFontFamily:(NSString *)family { [self _setValue:[[family copy] autorelease] forPreference:@"cursiveFontFamily"]; }
- (NSString *)fantasyFontFamily { NSString *value = [_values objectForKey:@"fantasyFontFamily"]; return value ? [[value retain] autorelease] : @"Papyrus"; }
- (void)setFantasyFontFamily:(NSString *)family { [self _setValue:[[family copy] autorelease] forPreference:@"fantasyFontFamily"]; }
- (NSString *)defaultTextEncodingName { NSString *value = [_values objectForKey:@"defaultTextEncodingName"]; return value ? [[value retain] autorelease] : @"ISO-8859-1"; }
- (void)setDefaultTextEncodingName:(NSString *)family { [self _setValue:[[family copy] autorelease] forPreference:@"defaultTextEncodingName"]; }
- (int)minimumFontSize { return [[_values objectForKey:@"minimumFontSize"] intValue]; }
- (void)setMinimumFontSize:(int)size { [self _setValue:[NSNumber numberWithInt:size > 0 ? size : 0] forPreference:@"minimumFontSize"]; }
- (int)minimumLogicalFontSize { return [[_values objectForKey:@"minimumLogicalFontSize"] intValue]; }
- (void)setMinimumLogicalFontSize:(int)size { [self _setValue:[NSNumber numberWithInt:size > 0 ? size : 0] forPreference:@"minimumLogicalFontSize"]; }
- (BOOL)isJavaEnabled { NSNumber *value = [_values objectForKey:@"javaEnabled"]; return value ? [value boolValue] : NO; }
- (void)setJavaEnabled:(BOOL)flag { [self _setValue:[NSNumber numberWithBool:flag] forPreference:@"javaEnabled"]; }
- (BOOL)privateBrowsingEnabled { NSNumber *value = [_values objectForKey:@"privateBrowsingEnabled"]; return value ? [value boolValue] : NO; }
- (void)setPrivateBrowsingEnabled:(BOOL)flag { [self _setValue:[NSNumber numberWithBool:flag] forPreference:@"privateBrowsingEnabled"]; }
- (BOOL)shouldPrintBackgrounds { NSNumber *value = [_values objectForKey:@"shouldPrintBackgrounds"]; return value ? [value boolValue] : NO; }
- (void)setShouldPrintBackgrounds:(BOOL)flag { [self _setValue:[NSNumber numberWithBool:flag] forPreference:@"shouldPrintBackgrounds"]; }
- (BOOL)tabsToLinks { NSNumber *value = [_values objectForKey:@"tabsToLinks"]; return value ? [value boolValue] : NO; }
- (void)setTabsToLinks:(BOOL)flag { [self _setValue:[NSNumber numberWithBool:flag] forPreference:@"tabsToLinks"]; }
- (BOOL)usesPageCache { NSNumber *value = [_values objectForKey:@"usesPageCache"]; return value ? [value boolValue] : YES; }
- (void)setUsesPageCache:(BOOL)flag { [self _setValue:[NSNumber numberWithBool:flag] forPreference:@"usesPageCache"]; }

// Every preference the runner applies, by the key its WebPreferences knows it by.
- (NSDictionary *)_wkr_settings {
    NSMutableDictionary *settings = [NSMutableDictionary dictionaryWithDictionary:_values];
    [settings setObject:_standardFontFamily forKey:@"standardFontFamily"];
    [settings setObject:_fixedFontFamily forKey:@"fixedFontFamily"];
    [settings setObject:[NSNumber numberWithInt:_defaultFontSize] forKey:@"defaultFontSize"];
    [settings setObject:[NSNumber numberWithInt:_defaultFixedFontSize] forKey:@"defaultFixedFontSize"];
    [settings setObject:[NSNumber numberWithBool:_javaScriptEnabled] forKey:@"javaScriptEnabled"];
    [settings setObject:[NSNumber numberWithBool:_javaScriptCanOpenWindowsAutomatically] forKey:@"javaScriptCanOpenWindowsAutomatically"];
    [settings setObject:[NSNumber numberWithBool:_loadsImagesAutomatically] forKey:@"loadsImagesAutomatically"];
    [settings setObject:[NSNumber numberWithBool:_allowsAnimatedImages] forKey:@"allowsAnimatedImages"];
    [settings setObject:[NSNumber numberWithBool:_allowsAnimatedImageLooping] forKey:@"allowsAnimatedImageLooping"];
    [settings setObject:[NSNumber numberWithBool:_plugInsEnabled] forKey:@"plugInsEnabled"];
    [settings setObject:[NSNumber numberWithBool:_userStyleSheetEnabled] forKey:@"userStyleSheetEnabled"];
    if (_userStyleSheetLocation != nil) {
        [settings setObject:[_userStyleSheetLocation absoluteString] forKey:@"userStyleSheetLocation"];
    }
    return settings;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
