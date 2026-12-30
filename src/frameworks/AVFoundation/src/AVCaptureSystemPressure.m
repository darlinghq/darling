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

#import <AVFoundation/AVCaptureSystemPressure.h>

AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelNominal = @"AVCaptureSystemPressureLevelNominal";
AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelFair = @"AVCaptureSystemPressureLevelFair";
AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelSerious = @"AVCaptureSystemPressureLevelSerious";
AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelCritical = @"AVCaptureSystemPressureLevelCritical";
AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelShutdown = @"AVCaptureSystemPressureLevelShutdown";

@implementation AVCaptureSystemPressureState

- (AVCaptureSystemPressureLevel)level
{
	return AVCaptureSystemPressureLevelNominal;
}

- (AVCaptureSystemPressureFactors)factors
{
	return AVCaptureSystemPressureFactorNone;
}

@end
