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

#import <CoreTelephony/CTTelephonyNetworkInfo.h>

// The values are the names of the constants, as macOS 26.7.3 reports for all of them (black-box observation).
NSString *const CTServiceRadioAccessTechnologyDidChangeNotification = @"CTServiceRadioAccessTechnologyDidChangeNotification";
NSString *const CTRadioAccessTechnologyDidChangeNotification = @"CTRadioAccessTechnologyDidChangeNotification";

// Private. Test: tests/src/app_string_constants_6.m
NSString *const kCTCellularDataUsagePolicy = @"kCTCellularDataUsagePolicy";

NSString *const CTRadioAccessTechnologyGPRS = @"CTRadioAccessTechnologyGPRS";
NSString *const CTRadioAccessTechnologyEdge = @"CTRadioAccessTechnologyEdge";
NSString *const CTRadioAccessTechnologyWCDMA = @"CTRadioAccessTechnologyWCDMA";
NSString *const CTRadioAccessTechnologyHSDPA = @"CTRadioAccessTechnologyHSDPA";
NSString *const CTRadioAccessTechnologyHSUPA = @"CTRadioAccessTechnologyHSUPA";
NSString *const CTRadioAccessTechnologyCDMA1x = @"CTRadioAccessTechnologyCDMA1x";
NSString *const CTRadioAccessTechnologyCDMAEVDORev0 = @"CTRadioAccessTechnologyCDMAEVDORev0";
NSString *const CTRadioAccessTechnologyCDMAEVDORevA = @"CTRadioAccessTechnologyCDMAEVDORevA";
NSString *const CTRadioAccessTechnologyCDMAEVDORevB = @"CTRadioAccessTechnologyCDMAEVDORevB";
NSString *const CTRadioAccessTechnologyeHRPD = @"CTRadioAccessTechnologyeHRPD";
NSString *const CTRadioAccessTechnologyLTE = @"CTRadioAccessTechnologyLTE";
NSString *const CTRadioAccessTechnologyNRNSA = @"CTRadioAccessTechnologyNRNSA";
NSString *const CTRadioAccessTechnologyNR = @"CTRadioAccessTechnologyNR";

// A Mac has no cellular service: there are no providers and no radio access technology, which the documentation
// gives as nil. The update notifiers are kept but never called.
@implementation CTTelephonyNetworkInfo

// Not retained. The delegate is never called, as the data service never changes.
- (id<CTTelephonyNetworkInfoDelegate>)delegate
{
	return _delegate;
}

- (void)setDelegate:(id<CTTelephonyNetworkInfoDelegate>)delegate
{
	_delegate = delegate;
}

- (void)dealloc
{
	[_serviceNotifier release];
	[_providerNotifier release];
	[super dealloc];
}

- (NSString *)dataServiceIdentifier { return nil; }
- (NSDictionary *)serviceSubscriberCellularProviders { return nil; }
- (NSDictionary *)serviceCurrentRadioAccessTechnology { return nil; }
- (CTCarrier *)subscriberCellularProvider { return nil; }
- (NSString *)currentRadioAccessTechnology { return nil; }

- (void (^)(NSString *))serviceSubscriberCellularProvidersDidUpdateNotifier
{
	return _serviceNotifier;
}

- (void)setServiceSubscriberCellularProvidersDidUpdateNotifier:(void (^)(NSString *))notifier
{
	notifier = [notifier copy];
	[_serviceNotifier release];
	_serviceNotifier = notifier;
}

- (void (^)(CTCarrier *))subscriberCellularProviderDidUpdateNotifier
{
	return _providerNotifier;
}

- (void)setSubscriberCellularProviderDidUpdateNotifier:(void (^)(CTCarrier *))notifier
{
	notifier = [notifier copy];
	[_providerNotifier release];
	_providerNotifier = notifier;
}

@end
