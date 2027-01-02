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

#ifndef _ICScannerBandData_H_
#define _ICScannerBandData_H_

#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ICScannerFunctionalUnit.h>

@interface ICScannerBandData : NSObject {
@private
	NSUInteger _fullImageWidth, _fullImageHeight, _bitsPerPixel, _bitsPerComponent, _numComponents;
	NSUInteger _bytesPerRow, _dataStartRow, _dataNumRows;
	ICScannerPixelDataType _pixelDataType;
	NSData *_dataBuffer;
}

@property(readonly) NSUInteger fullImageWidth;
@property(readonly) NSUInteger fullImageHeight;
@property(readonly) NSUInteger bitsPerPixel;
@property(readonly) NSUInteger bitsPerComponent;
@property(readonly) NSUInteger numComponents;
@property(readonly, getter=isBigEndian) BOOL bigEndian;
@property(readonly) ICScannerPixelDataType pixelDataType;
@property(readonly, copy) NSString *colorSyncProfilePath;
@property(readonly) NSUInteger bytesPerRow;
@property(readonly) NSUInteger dataStartRow;
@property(readonly) NSUInteger dataNumRows;
@property(readonly) NSUInteger dataSize;
@property(readonly, copy) NSData *dataBuffer;

@end

#endif
