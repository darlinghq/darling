// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"
#define STUB(name) EXPORT void *name(void) { NSLog(@"VirtualGarage: %s is a stub", #name); return NULL; }

// Settings. Their contents are not known, here they are two empty pointers.
#define SETTING(name) EXPORT const void *const name[2] = { NULL, NULL };

SETTING(VirtualGarageConfig_EnableAutomaticVehicleUnpairing)
SETTING(VirtualGarageConfig_EVRoutingAllowSteppingRoutes)
SETTING(VirtualGarageConfig_EVRoutingEnableAutomaticVehicleDeselection)
SETTING(VirtualGarageConfig_EVRoutingEnableIAP2Onboarding)
SETTING(VirtualGarageConfig_EVRoutingForceShowLastSyncDate)
SETTING(VirtualGarageConfig_EVRoutingIntentsRequestTimeout)
SETTING(VirtualGarageConfig_EVRoutingOEMAppPullInterval)
SETTING(VirtualGarageConfig_EVRoutingStreamUpdatesDuringNav)
SETTING(VirtualGarageConfig_EVRoutingSynchronousVehicleStateUpdate)
SETTING(VirtualGarageConfig_EVRoutingUseCarDisplaySimIdentifier)
SETTING(VirtualGarageConfig_EVRoutingUseMapsSyncLiveUpdates)

// The types of charging connectors are the bits from 1 to 256.
EXPORT NSArray *VGChargingConnectorTypeOptionsList(void)
{
	static NSArray *list;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ list = [@[ @1, @2, @4, @8, @16, @32, @64, @128, @256 ] retain]; });
	return list;
}

EXPORT NSUInteger VGChargingConnectorTypeOptionsPacked(id<NSFastEnumeration> types)
{
	NSUInteger packed = 0;
	for (NSNumber *type in types) packed |= [type unsignedIntegerValue];
	return packed;
}

EXPORT NSArray *VGChargingConnectorTypeOptionsUnpacked(NSUInteger packed)
{
	NSMutableArray *types = [NSMutableArray array];
	for (NSNumber *type in VGChargingConnectorTypeOptionsList())
		if (packed & [type unsignedIntegerValue]) [types addObject:type];
	return types;
}

// The number of one type in GeoServices, 0 for anything else
EXPORT int32_t GEOEvChargingConnectorTypeFromVGConnectorType(NSUInteger type)
{
	switch (type) {
		case 1: return 2;
		case 2: return 4;
		case 4: return 5;
		case 8: return 1;
		case 16: return 6;
		case 32: return 7;
		case 64: return 10;
		case 128: return 8;
		case 256: return 9;
		default: return 0;
	}
}

// macOS gives YES. Darling has no service for vehicles.
EXPORT BOOL IsEVRoutingSupported(void)
{
	return NO;
}

@interface VGChargingNetworkStorage : NSObject
@end

// An empty message for nil. How a network is stored is not known.
EXPORT VGChargingNetworkStorage *VGChargingNetworkStorageFromVGChargingNetwork(id network)
{
	if (!network) return [[[VGChargingNetworkStorage alloc] init] autorelease];
	NSLog(@"VirtualGarage: %s is a stub", __func__);
	return nil;
}

// Stubs: there is no service that they could start or stop.
STUB(startHostingVirtualGarageServiceWithPersister)
STUB(stopHostingVirtualGarageService)
