/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#include <Foundation/Foundation.h>

@class OSLogEventSource;

@interface OSLogEventStore : NSObject {
@private
    BOOL (^_upgradeConfirmationHandler)(void);
}

+ (instancetype)localStore;

// The block's arity is unknown: the @? type encoding (v24@0:8@?16) hides it, and the handler is never
// called, so the signature below is only a placeholder.
- (void)setUpgradeConfirmationHandler:(BOOL (^)(void))handler;
- (void)prepareWithCompletionHandler:(void (^)(OSLogEventSource *source, NSError *error))handler;

@end
