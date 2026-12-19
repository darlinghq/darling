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

#import <Foundation/Foundation.h>

typedef void (^PKDiscoveryDriverFoundBlock)(NSArray *plugIns, NSError *error);

@interface PKDiscoveryDriver : NSObject {
@private
    NSDictionary *_attributes;
    NSUInteger _flags;
    PKDiscoveryDriverFoundBlock _found;
    BOOL _started;
    BOOL _cancelled;
}

- (instancetype)initWithAttributes:(NSDictionary *)attributes
                             flags:(NSUInteger)flags
                             found:(PKDiscoveryDriverFoundBlock)found;
- (void)start;
- (void)cancel;
- (BOOL)isCancelled;

@end
