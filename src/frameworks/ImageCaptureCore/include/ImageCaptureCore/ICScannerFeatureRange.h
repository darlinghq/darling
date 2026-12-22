/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#ifndef _ICScannerFeatureRange_H_
#define _ICScannerFeatureRange_H_

#import <ImageCaptureCore/ICScannerFeature.h>

@interface ICScannerFeatureRange : ICScannerFeature {
@private
	CGFloat _currentValue, _defaultValue, _minValue, _maxValue, _stepSize;
}

@property(nonatomic) CGFloat currentValue;
@property(readonly) CGFloat defaultValue;
@property(readonly) CGFloat minValue;
@property(readonly) CGFloat maxValue;
@property(readonly) CGFloat stepSize;

@end

#endif
