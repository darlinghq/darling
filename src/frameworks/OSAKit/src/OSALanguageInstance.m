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

#import <OSAKit/OSALanguageInstance.h>
#import <OSAKit/OSALanguage.h>
#include <pthread.h>
#include <OpenScripting/OpenScripting.h>
#import <darling-stub-forwarding.h>

static ComponentInstance defaultInstance;

static void openDefaultInstance(void)
{
    defaultInstance = OpenDefaultComponent(kOSAComponentType, kAppleScriptSubtype);
}

// A language instance is one instance of its language's scripting component, opened when first asked for.
@implementation OSALanguageInstance

+ (instancetype)languageInstanceWithLanguage:(OSALanguage *)language
{
    return [[[self alloc] initWithLanguage:language] autorelease];
}

+ (ComponentInstance)defaultAppleScriptComponentInstance
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, openDefaultInstance);
    return defaultInstance;
}

- (instancetype)initWithLanguage:(OSALanguage *)language
{
    if (language == nil) {
        [self release];
        return nil;
    }
    self = [super init];
    if (self != nil)
        _language = [language retain];
    return self;
}

- (void)dealloc
{
    if (_componentInstance != NULL)
        CloseComponent(_componentInstance);
    [_language release];
    [_defaultTarget release];
    [super dealloc];
}

- (OSALanguage *)language
{
    return [[_language retain] autorelease];
}

- (ComponentInstance)componentInstance
{
    @synchronized(self) {
        if (_componentInstance == NULL)
            _componentInstance = OpenDefaultComponent(kOSAComponentType, [_language subType]);
    }
    return _componentInstance;
}

- (NSAppleEventDescriptor *)defaultTarget
{
    return [[_defaultTarget retain] autorelease];
}

- (void)setDefaultTarget:(NSAppleEventDescriptor *)target
{
    [target retain];
    [_defaultTarget release];
    _defaultTarget = target;
}

- (NSAttributedString *)richTextFromDescriptor:(NSAppleEventDescriptor *)descriptor
{
    NSString *text = [descriptor stringValue];
    if (text == nil)
        return nil;
    return [[[NSAttributedString alloc] initWithString:text] autorelease];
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
