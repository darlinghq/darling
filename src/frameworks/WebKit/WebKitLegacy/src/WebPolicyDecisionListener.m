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

// macOS exports a class of this name. Policy decisions are asked by an engine, which there is none of,
// so no listener is ever handed out.

#import <Foundation/Foundation.h>
#import "WKStubForwarding.h"

@interface WebPolicyDecisionListener : NSObject
@end

@implementation WebPolicyDecisionListener

- (void)use {}
- (void)download {}
- (void)ignore {}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
