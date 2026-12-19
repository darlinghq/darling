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

#import <DiskArbitration/DiskArbitration.h>
#import <Foundation/NSObject.h>

@class NSDictionary;

@interface DMManager : NSObject
{
@private
    DASessionRef _defaultSession;
}

- (void)setDefaultDASession:(DASessionRef)session;
- (DASessionRef)defaultDASession;
- (DADiskRef)copyRootDisk:(int *)error CF_RETURNS_RETAINED;
- (DADiskRef)copyWholeDiskForDisk:(DADiskRef)disk error:(int *)error CF_RETURNS_RETAINED;
- (void)done;

- (BOOL)unmountDisk:(DADiskRef)disk entireDisk:(BOOL)entireDisk force:(BOOL)force;
- (BOOL)unmountDisk:(DADiskRef)disk entireDisk:(BOOL)entireDisk force:(BOOL)force errorDict:(NSDictionary **)error;
- (BOOL)unmountDisk:(DADiskRef)disk entireDisk:(BOOL)entireDisk force:(BOOL)force timeout:(double)timeout errorDict:(NSDictionary **)error;

- (BOOL)ejectDisk:(DADiskRef)disk;
- (BOOL)ejectDisk:(DADiskRef)disk errorDict:(NSDictionary **)error;

@end
