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

#import <Foundation/Foundation.h>
#import <MapKit/MapKit.h>

// Observed on macOS 26.7.3 without a network: a request answers with an error on the main thread. A second one before
// that has the error 1, also after a cancel, and one that was cancelled while it runs never answers. Darling has no map
// service, so every request ends that way.
static inline void MKRequestFail(id request, BOOL *loading, BOOL *cancelled, NSInteger code, void (^answer)(NSError *))
{
    BOOL busy = *loading;
    *loading = YES;
    [request retain];
    dispatch_async(dispatch_get_main_queue(), ^{
        if (busy || !*cancelled)
        {
            if (!busy || *cancelled)
                *loading = NO;
            answer([NSError errorWithDomain:MKErrorDomain code:busy ? 1 /* MKErrorUnknown */ : code userInfo:nil]);
        }
        [request release];
    });
}
