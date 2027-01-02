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

@interface CISampler : NSObject

@end

// Values: black-box observation on macOS 26.1 (Build 25B78). A program printed each constant that the
// public CoreImage SDK headers export. No Apple binary or private source was read.
extern NSString *const kCISamplerAffineMatrix;
extern NSString *const kCISamplerColorSpace;
extern NSString *const kCISamplerFilterLinear;
extern NSString *const kCISamplerFilterMode;
extern NSString *const kCISamplerFilterNearest;
extern NSString *const kCISamplerWrapBlack;
extern NSString *const kCISamplerWrapClamp;
extern NSString *const kCISamplerWrapMode;
