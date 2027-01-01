/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <AppKit/AppKit.h>
#import <LocalAuthentication/LocalAuthentication.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(12.0))
@interface LAAuthenticationView : NSView

- (instancetype)initWithContext:(LAContext *)context;
- (instancetype)initWithContext:(LAContext *)context controlSize:(NSControlSize)controlSize;

@property (nonatomic, readonly) LAContext *context;
@property (nonatomic, readonly) NSControlSize controlSize;

@end

NS_ASSUME_NONNULL_END
