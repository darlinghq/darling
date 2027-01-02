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

#import <OSAKit/OSALanguage.h>
#include <pthread.h>
#include <OpenScripting/OpenScripting.h>
#import <darling-stub-forwarding.h>

// OSAKit reports the AppleScript language; its features are the OSA feature flags of Darling's AppleScript component.
static const OSType kOSAScriptingComponentType = 'osa ';

static OSALanguage *appleScript;

static void createAppleScript(void)
{
    appleScript = [[OSALanguage alloc] init];
}

@implementation OSALanguage

+ (OSALanguage *)appleScriptLanguage
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, createAppleScript);
    return appleScript;
}

+ (NSArray *)availableLanguages
{
    return [NSArray arrayWithObject:[self appleScriptLanguage]];
}

+ (OSALanguage *)defaultLanguage
{
    return [self appleScriptLanguage];
}

+ (void)setDefaultLanguage:(OSALanguage *)language
{
}

+ (OSALanguage *)languageForName:(NSString *)name
{
    return [name isEqualToString:@"AppleScript"] ? [self appleScriptLanguage] : nil;
}

+ (OSALanguage *)languageForSubType:(OSType)subType
{
    return subType == kAppleScriptSubtype ? [self appleScriptLanguage] : nil;
}

+ (OSALanguage *)languageForScriptDataDescriptor:(NSAppleEventDescriptor *)descriptor
{
    return [self appleScriptLanguage];
}

+ (OSALanguage *)languageForScript:(id)script
{
    return [self appleScriptLanguage];
}

- (NSString *)name
{
    return @"AppleScript";
}

- (NSString *)info
{
    return @"AppleScript.";
}

- (NSString *)version
{
    return @"2.8";
}

- (OSType)type
{
    return kOSAScriptingComponentType;
}

- (OSType)subType
{
    return kAppleScriptSubtype;
}

- (OSType)manufacturer
{
    return 'appl';
}

- (NSUInteger)features
{
    return kOSASupportsCompiling | kOSASupportsGetSource | kOSASupportsAECoercion | kOSASupportsAESending |
        kOSASupportsConvenience | kOSASupportsEventHandling;
}

- (BOOL)isThreadSafe
{
    return YES;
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
