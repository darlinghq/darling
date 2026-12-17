/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#ifndef _CORESIMULATOR_SIM_HANDLER_REGISTRY_H_
#define _CORESIMULATOR_SIM_HANDLER_REGISTRY_H_

#import <Foundation/Foundation.h>
#import <Block.h>

static inline unsigned long long SimRegisterHandlerToken(
    id lockTarget,
    NSMutableDictionary **handlersStorage,
    unsigned long long *nextTokenStorage,
    dispatch_queue_t queue,
    id handler)
{
    (void)queue;
    id copiedHandler = handler != nil ? Block_copy(handler) : nil;
    unsigned long long token = 0;

    @synchronized (lockTarget) {
        if (*handlersStorage == nil) {
            *handlersStorage = [[NSMutableDictionary alloc] init];
        }
        token = ++(*nextTokenStorage);
        if (token == 0) {
            token = ++(*nextTokenStorage);
        }
        if (copiedHandler != nil) {
            NSNumber *key = [NSNumber numberWithUnsignedLongLong:token];
            [*handlersStorage setObject:copiedHandler forKey:key];
        }
    }

    if (copiedHandler != nil) {
        Block_release(copiedHandler);
    }
    return token;
}

static inline BOOL SimUnregisterHandlerToken(
    id lockTarget,
    NSMutableDictionary * const *handlersStorage,
    unsigned long long token,
    NSError **error)
{
    id removedHandler = nil;
    if (token != 0) {
        NSNumber *key = [NSNumber numberWithUnsignedLongLong:token];
        @synchronized (lockTarget) {
            NSMutableDictionary *handlers = handlersStorage != NULL ? *handlersStorage : nil;
            if (handlers != nil) {
                removedHandler = [[handlers objectForKey:key] retain];
                if (removedHandler != nil) {
                    [handlers removeObjectForKey:key];
                }
            }
        }
    }
    [removedHandler release];
    if (error != NULL) {
        *error = nil;
    }
    return YES;
}

#endif
