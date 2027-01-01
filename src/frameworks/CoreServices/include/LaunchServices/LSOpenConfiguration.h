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

#ifndef LSOPENCONFIGURATION_H_
#define LSOPENCONFIGURATION_H_
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// How to open a URL, for +[LSAppLink openWithURL:configuration:completionHandler:]. Not in the macOS SDK; declared in
// WebKit's LaunchServicesSPI.h (the getter isSensitive: observed on macOS 26.7.3). The LaunchServices umbrella leaves this header out, like LSRecord.h.
@interface _LSOpenConfiguration : NSObject <NSCopying, NSSecureCoding>
{
@private
	BOOL _sensitive;
	BOOL _allowURLOverrides;
	NSDictionary *_frontBoardOptions;
	NSURL *_referrerURL;
}
@property (readwrite, getter=isSensitive) BOOL sensitive;
@property (readwrite) BOOL allowURLOverrides;
@property (readwrite, copy, nullable) NSDictionary<NSString *, id> *frontBoardOptions;
@property (readwrite, copy, nonatomic, nullable) NSURL *referrerURL;
@end

NS_ASSUME_NONNULL_END

#endif
