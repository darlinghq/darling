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

#import <PassKit/PassKit.h>

// There is no Wallet and no Apple Pay: the pass library is unavailable and empty, and passes cannot be created (a pass's
// signature cannot be checked). The request and summary model classes keep what they are given.

NSString * const PKPassKitErrorDomain = @"PKPassKitErrorDomain";
NSString * const PKPaymentErrorDomain = @"PKPaymentErrorDomain";

PKPaymentNetwork const PKPaymentNetworkAmex = @"AmEx";
PKPaymentNetwork const PKPaymentNetworkChinaUnionPay = @"ChinaUnionPay";
PKPaymentNetwork const PKPaymentNetworkDiscover = @"Discover";
PKPaymentNetwork const PKPaymentNetworkJCB = @"JCB";
PKPaymentNetwork const PKPaymentNetworkMasterCard = @"MasterCard";
PKPaymentNetwork const PKPaymentNetworkVisa = @"Visa";

NSString * const PKPaymentErrorContactFieldUserInfoKey = @"PKPaymentErrorContactField";
NSString * const PKPaymentErrorPostalAddressUserInfoKey = @"PKPaymentErrorPostalAddress";
PKContactField const PKContactFieldPostalAddress = @"post";
PKContactField const PKContactFieldEmailAddress = @"email";
PKContactField const PKContactFieldPhoneNumber = @"phone";
PKContactField const PKContactFieldName = @"name";
PKContactField const PKContactFieldPhoneticName = @"phoneticName";

// Never posted: the pass library does not change.
NSString * const PKPassLibraryDidChangeNotification = @"PKPassLibraryDidChangeNotification";

@implementation PKObject
@end

@implementation PKPass

- (instancetype)initWithData:(NSData *)data error:(NSError **)error
{
	if (error)
		*error = [NSError errorWithDomain: PKPassKitErrorDomain code: PKInvalidSignature userInfo: nil];
	return nil;
}

@end

@implementation PKPassLibrary

+ (BOOL)isPassLibraryAvailable
{
	return NO;
}

- (NSArray<PKPass *> *)passes
{
	return @[];
}

- (BOOL)containsPass:(PKPass *)pass
{
	return NO;
}

- (PKPass *)passWithPassTypeIdentifier:(NSString *)identifier serialNumber:(NSString *)serialNumber
{
	return nil;
}

@end

@implementation PKPaymentSummaryItem

+ (instancetype)summaryItemWithLabel:(NSString *)label amount:(NSDecimalNumber *)amount
{
	return [self summaryItemWithLabel: label amount: amount type: PKPaymentSummaryItemTypeFinal];
}

+ (instancetype)summaryItemWithLabel:(NSString *)label amount:(NSDecimalNumber *)amount type:(PKPaymentSummaryItemType)type
{
	PKPaymentSummaryItem *item = [self new];
	item.label = label;
	item.amount = amount;
	item.type = type;
	return item;
}

@end

@implementation PKShippingMethod
@end

@implementation PKRecurringPaymentSummaryItem

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	// The documented default interval is one month.
	_intervalUnit = NSCalendarUnitMonth;
	_intervalCount = 1;
	return self;
}

@end

@implementation PKRecurringPaymentRequest

- (instancetype)initWithPaymentDescription:(NSString *)paymentDescription regularBilling:(PKRecurringPaymentSummaryItem *)regularBilling managementURL:(NSURL *)managementURL
{
	if (!(self = [super init]))
		return nil;
	_paymentDescription = [paymentDescription copy];
	_regularBilling = regularBilling;
	_managementURL = managementURL;
	return self;
}

@end
