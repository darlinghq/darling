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

#import <Foundation/Foundation.h>
#import <CoreMIDI/MIDIServices.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, MIDINetworkConnectionPolicy) {
    MIDINetworkConnectionPolicy_NoOne = 0,
    MIDINetworkConnectionPolicy_HostsInContactList = 1,
    MIDINetworkConnectionPolicy_Anyone = 2,
};

@class MIDINetworkConnection, MIDINetworkHost;

@interface MIDINetworkSession : NSObject

+ (MIDINetworkSession *)defaultSession;

@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic, readonly) NSUInteger networkPort;
@property (nonatomic, readonly) NSString *networkName;
@property (nonatomic, readonly) NSString *localName;
@property (nonatomic) MIDINetworkConnectionPolicy connectionPolicy;

- (NSSet<MIDINetworkHost *> *)contacts;
- (BOOL)addContact:(MIDINetworkHost *)contact;
- (BOOL)removeContact:(MIDINetworkHost *)contact;
- (NSSet<MIDINetworkConnection *> *)connections;
- (BOOL)addConnection:(MIDINetworkConnection *)connection;
- (BOOL)removeConnection:(MIDINetworkConnection *)connection;
- (MIDIEndpointRef)sourceEndpoint;
- (MIDIEndpointRef)destinationEndpoint;

@end

NS_ASSUME_NONNULL_END
