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

#ifndef _ICDevice_H_
#define _ICDevice_H_

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@class ICDevice;

typedef NSString* ICDeviceTransport;

extern const ICDeviceTransport ICTransportTypeMassStorage;
extern const ICDeviceTransport ICTransportTypeUSB;
extern const ICDeviceTransport ICTransportTypeBluetooth;
extern const ICDeviceTransport ICTransportTypeTCPIP;

typedef NSString* ICDeviceStatus;

// Keys of the status dictionary that -device:didReceiveStatusInformation: receives.
extern const ICDeviceStatus ICStatusNotificationKey;
extern const ICDeviceStatus ICLocalizedStatusNotificationKey;

typedef NS_ENUM(NSUInteger, ICDeviceType) {
	ICDeviceTypeCamera = 0x00000001,
	ICDeviceTypeScanner = 0x00000002,
};

typedef NS_ENUM(NSUInteger, ICDeviceLocationType) {
	ICDeviceLocationTypeLocal = 0x00000100,
	ICDeviceLocationTypeShared = 0x00000200,
	ICDeviceLocationTypeBonjour = 0x00000400,
	ICDeviceLocationTypeBluetooth = 0x00000800,
};

typedef NS_ENUM(NSUInteger, ICDeviceTypeMask) {
	ICDeviceTypeMaskCamera = 0x00000001,
	ICDeviceTypeMaskScanner = 0x00000002,
};

typedef NS_ENUM(NSUInteger, ICDeviceLocationTypeMask) {
	ICDeviceLocationTypeMaskLocal = 0x00000100,
	ICDeviceLocationTypeMaskShared = 0x00000200,
	ICDeviceLocationTypeMaskBonjour = 0x00000400,
	ICDeviceLocationTypeMaskBluetooth = 0x00000800,
	ICDeviceLocationTypeMaskRemote = 0x0000fe00,
};

extern NSString* const ICErrorDomain;

typedef NS_ENUM(NSInteger, ICReturnCode) {
	ICReturnSuccess = 0,
	ICReturnInvalidParam = -9922,
	ICReturnCommunicationTimedOut = -9923,
	ICReturnScanOperationCanceled = -9924,
	ICReturnScannerInUseByLocalUser = -9925,
	ICReturnScannerInUseByRemoteUser = -9926,
	ICReturnDeviceFailedToOpenSession = -9927,
	ICReturnDeviceFailedToCloseSession = -9928,
	ICReturnScannerFailedToSelectFunctionalUnit = -9929,
	ICReturnScannerFailedToCompleteOverviewScan = -9930,
	ICReturnScannerFailedToCompleteScan = -9931,
	ICReturnSessionNotOpened = -9958,
};

@protocol ICDeviceDelegate <NSObject>
@required
- (void)didRemoveDevice:(ICDevice *)device;
- (void)device:(ICDevice *)device didOpenSessionWithError:(NSError *)error;
- (void)device:(ICDevice *)device didCloseSessionWithError:(NSError *)error;
@optional
- (void)deviceDidBecomeReady:(ICDevice *)device;
- (void)deviceDidChangeName:(ICDevice *)device;
- (void)deviceDidChangeSharingState:(ICDevice *)device;
- (void)device:(ICDevice *)device didReceiveStatusInformation:(NSDictionary<ICDeviceStatus, id> *)status;
- (void)device:(ICDevice *)device didEncounterError:(NSError *)error;
@end

@interface ICDevice : NSObject {
@protected
	id<ICDeviceDelegate> _delegate;
	ICDeviceType _type;
	NSString *_name;
	NSString *_UUIDString;
	ICDeviceTransport _transportType;
	NSString *_locationDescription;
	NSMutableDictionary *_userData;
	BOOL _hasOpenSession;
}

@property(assign) id<ICDeviceDelegate> delegate;
// A combination of an ICDeviceType and an ICDeviceLocationType.
@property(readonly) ICDeviceType type;
@property(readonly, copy) NSString *name;
@property(readonly, copy) NSString *UUIDString;
@property(readonly, copy) NSString *persistentIDString;
@property(readonly, copy) ICDeviceTransport transportType;
@property(readonly, copy) NSString *locationDescription;
@property(readonly, copy) NSString *serialNumberString;
@property(readonly, copy) NSArray<NSString *> *capabilities;
@property(readonly) NSMutableDictionary *userData;
@property(readonly) BOOL hasOpenSession;
@property(readonly, getter=isRemote) BOOL remote;

- (void)requestOpenSession;
- (void)requestCloseSession;

@end

#endif
