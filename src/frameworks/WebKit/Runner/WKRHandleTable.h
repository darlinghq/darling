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

// The handles of one hosted view: the runner's script objects the client holds (strong, counted),
// and the stand-ins of the client's objects that scripts hold (weak). ARC.

#import <Foundation/Foundation.h>

@interface WKRHandleTable : NSObject

// The handle of an object, one more reference to it being sent to the client.
- (uint32_t)handleByRetainingObject:(id)object;
- (id)objectForHandle:(uint32_t)handle;
- (void)releaseHandle:(uint32_t)handle references:(uint32_t)references;

- (id)clientObjectForHandle:(uint32_t)handle;
// Kept weakly: it goes when no script holds it.
- (void)setClientObject:(id)object forHandle:(uint32_t)handle;

@end
