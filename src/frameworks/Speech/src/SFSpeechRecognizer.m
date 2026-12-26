/*
 This file is part of Darling.

 Copyright (C) 2019-2026 Lubos Dolezel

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

#import <Speech/SFSpeechRecognizer.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>

// Darling ships no speech recognition models and no recognition service, which is the case the documentation names for
// a denied authorization and a recognizer that cannot be created.
static _Atomic SFSpeechRecognizerAuthorizationStatus authorization = SFSpeechRecognizerAuthorizationStatusNotDetermined;

@implementation SFSpeechRecognizer

+ (SFSpeechRecognizerAuthorizationStatus)authorizationStatus
{
    return authorization;
}

+ (void)requestAuthorization:(void (^)(SFSpeechRecognizerAuthorizationStatus status))handler
{
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        authorization = SFSpeechRecognizerAuthorizationStatusDenied;
        handler(SFSpeechRecognizerAuthorizationStatusDenied);
    });
}

+ (NSSet<NSLocale *> *)supportedLocales
{
    return [NSSet set];
}

// No locale is supported, so there is no recognizer to hand out.
- (instancetype)init
{
    [self release];
    return nil;
}

- (instancetype)initWithLocale:(NSLocale *)locale
{
    [self release];
    return nil;
}

- (BOOL)isAvailable
{
    return NO;
}

@end
