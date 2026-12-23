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

#import <Vision/VNImageBasedRequest.h>
#import <Vision/VNInstanceMaskObservation.h>

NS_ASSUME_NONNULL_BEGIN

// VNGenerateForegroundInstanceMaskRequestRevision1 is not declared yet. The class
// reports revision 1, which it inherits from VNImageBasedRequest.
API_AVAILABLE(macos(14.0))
@interface VNGenerateForegroundInstanceMaskRequest : VNImageBasedRequest

@property (nonatomic, copy, readonly, nullable) NSArray<VNInstanceMaskObservation *> *results;

@end

NS_ASSUME_NONNULL_END
