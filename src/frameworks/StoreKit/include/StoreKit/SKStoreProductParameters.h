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

// The keys of the parameter dictionary that describes an App Store product (SKStoreProductViewController and ad
// network attribution).

#ifndef _StoreKit_SKStoreProductParameters_H_
#define _StoreKit_SKStoreProductParameters_H_

#import <Foundation/Foundation.h>

FOUNDATION_EXPORT NSString *const SKStoreProductParameterITunesItemIdentifier;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterProductIdentifier;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterCustomProductPageIdentifier;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAffiliateToken;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterCampaignToken;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterProviderToken;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdvertisingPartnerToken;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkAttributionSignature;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkCampaignIdentifier;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkIdentifier;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkNonce;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkSourceAppStoreIdentifier;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkSourceIdentifier;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkTimestamp;
FOUNDATION_EXPORT NSString *const SKStoreProductParameterAdNetworkVersion;

#endif
