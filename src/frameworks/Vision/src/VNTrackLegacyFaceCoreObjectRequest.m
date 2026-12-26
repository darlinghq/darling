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

// VNTrackLegacyFaceCoreObjectRequest is not in Apple's public headers, so it has no header here.
// Inheritance and protocol conformance observed black-box on macOS via clean-room probe p-vision:
// VNTrackLegacyFaceCoreObjectRequest -> VNTrackObjectRequest -> VNTrackingRequest
//   -> VNImageBasedRequest -> VNRequest -> NSObject (NSCopying=YES, NSSecureCoding=NO).
#import <Vision/VNTrackObjectRequest.h>

@interface VNTrackLegacyFaceCoreObjectRequest : VNTrackObjectRequest
@end

@implementation VNTrackLegacyFaceCoreObjectRequest
@end
