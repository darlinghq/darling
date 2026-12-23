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

#ifndef _ICScannerDevice_H_
#define _ICScannerDevice_H_

#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ICDevice.h>
#import <ImageCaptureCore/ICScannerFunctionalUnit.h>
#import <ImageCaptureCore/ICScannerBandData.h>

@class ICScannerDevice;

// Values of the status string of the scanner status notifications (ICStatusNotificationKey).
extern NSString* const ICScannerStatusWarmingUp;
extern NSString* const ICScannerStatusWarmUpDone;

typedef NS_ENUM(NSUInteger, ICScannerTransferMode) {
	ICScannerTransferModeFileBased = 0,
	ICScannerTransferModeMemoryBased = 1,
};

@protocol ICScannerDeviceDelegate <ICDeviceDelegate>
@optional
- (void)scannerDeviceDidBecomeAvailable:(ICScannerDevice *)scanner;
- (void)scannerDevice:(ICScannerDevice *)scanner didSelectFunctionalUnit:(ICScannerFunctionalUnit *)functionalUnit error:(NSError *)error;
- (void)scannerDevice:(ICScannerDevice *)scanner didScanToURL:(NSURL *)url;
- (void)scannerDevice:(ICScannerDevice *)scanner didScanToBandData:(ICScannerBandData *)data;
- (void)scannerDevice:(ICScannerDevice *)scanner didCompleteOverviewScanWithError:(NSError *)error;
- (void)scannerDevice:(ICScannerDevice *)scanner didCompleteScanWithError:(NSError *)error;
@end

@interface ICScannerDevice : ICDevice {
@private
	ICScannerTransferMode _transferMode;
	NSURL *_downloadsDirectory;
	NSString *_documentName;
	NSString *_documentUTI;
	UInt32 _maxMemoryBandSize;
	NSString *_SANEName;
	NSArray *_units;
	ICScannerFunctionalUnit *_selectedFunctionalUnit;
	int _sessionState;
	int32_t _handle;
	volatile int32_t _cancelled;
	BOOL _busy;
}

@property(readonly) NSArray<NSNumber *> *availableFunctionalUnitTypes;
@property(readonly) ICScannerFunctionalUnit *selectedFunctionalUnit;
@property ICScannerTransferMode transferMode;
@property(copy) NSURL *downloadsDirectory;
@property(copy) NSString *documentName;
@property(copy) NSString *documentUTI;
@property UInt32 maxMemoryBandSize;

- (void)requestSelectFunctionalUnit:(ICScannerFunctionalUnitType)type;
- (void)requestOverviewScan;
- (void)requestScan;
- (void)cancelScan;

@end

#endif
