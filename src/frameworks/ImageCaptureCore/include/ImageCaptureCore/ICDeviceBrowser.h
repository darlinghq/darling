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

#ifndef _ICDeviceBrowser_H_
#define _ICDeviceBrowser_H_

#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ICDevice.h>

@class ICDeviceBrowser;

@protocol ICDeviceBrowserDelegate <NSObject>
@required
- (void)deviceBrowser:(ICDeviceBrowser *)browser didAddDevice:(ICDevice *)device moreComing:(BOOL)moreComing;
- (void)deviceBrowser:(ICDeviceBrowser *)browser didRemoveDevice:(ICDevice *)device moreGoing:(BOOL)moreGoing;
@optional
- (void)deviceBrowser:(ICDeviceBrowser *)browser deviceDidChangeName:(ICDevice *)device;
- (void)deviceBrowser:(ICDeviceBrowser *)browser deviceDidChangeSharingState:(ICDevice *)device;
- (void)deviceBrowser:(ICDeviceBrowser *)browser requestsSelectDevice:(ICDevice *)device;
- (void)deviceBrowserDidEnumerateLocalDevices:(ICDeviceBrowser *)browser;
@end

@interface ICDeviceBrowser : NSObject {
@private
	id<ICDeviceBrowserDelegate> _delegate;
	ICDeviceTypeMask _browsedDeviceTypeMask;
	NSMutableArray *_devices;
	NSUInteger _generation;
	BOOL _browsing;
	BOOL _acquired;     // only used on the queue of the scanner backend
}

@property(assign) id<ICDeviceBrowserDelegate> delegate;
@property ICDeviceTypeMask browsedDeviceTypeMask;
@property(readonly, getter=isBrowsing) BOOL browsing;
@property(readonly, getter=isSuspended) BOOL suspended;
@property(readonly) NSArray<ICDevice *> *devices;

- (void)start;
- (void)stop;

@end

#endif
