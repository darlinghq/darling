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

// The parts with an interface; the other classes and the constants are in PassKitCore, as on macOS. Passes cannot be added
// and payments cannot be made, which canMakePayments reports as the documentation asks apps to check first.

@implementation PKAddPassesViewController

+ (BOOL)canAddPasses
{
	return NO;
}

// The documentation gives nil for passes that cannot be added.
- (instancetype)initWithPass:(PKPass *)pass
{
	return nil;
}

- (instancetype)initWithPasses:(NSArray<PKPass *> *)passes
{
	return nil;
}

@end

@implementation PKPaymentRequest

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_supportedNetworks = @[];
	_paymentSummaryItems = @[];
	_requiredBillingContactFields = [NSSet set];
	_requiredShippingContactFields = [NSSet set];
	return self;
}

@end

@implementation PKPaymentAuthorizationResult

- (instancetype)initWithStatus:(PKPaymentAuthorizationStatus)status errors:(NSArray<NSError *> *)errors
{
	if (!(self = [super init]))
		return nil;
	_status = status;
	_errors = [errors copy] ?: @[];
	return self;
}

- (void)setErrors:(NSArray<NSError *> *)errors
{
	_errors = [errors copy] ?: @[];
}

@end

@implementation PKPaymentMerchantSession {
	NSDictionary *_dictionary;
}

- (instancetype)initWithDictionary:(NSDictionary *)dictionary
{
	if (!(self = [super init]))
		return nil;
	_dictionary = [dictionary copy];
	return self;
}

@end

@implementation PKPaymentRequestUpdate

- (instancetype)initWithPaymentSummaryItems:(NSArray<PKPaymentSummaryItem *> *)paymentSummaryItems
{
	if (!(self = [super init]))
		return nil;
	_paymentSummaryItems = [paymentSummaryItems copy];
	_status = PKPaymentAuthorizationStatusSuccess;
	return self;
}

@end

@implementation PKPaymentRequestShippingContactUpdate

- (instancetype)initWithErrors:(NSArray<NSError *> *)errors paymentSummaryItems:(NSArray<PKPaymentSummaryItem *> *)paymentSummaryItems shippingMethods:(NSArray<PKShippingMethod *> *)shippingMethods
{
	if (!(self = [super initWithPaymentSummaryItems: paymentSummaryItems]))
		return nil;
	_errors = [errors copy] ?: @[];
	_shippingMethods = [shippingMethods copy];
	return self;
}

- (void)setErrors:(NSArray<NSError *> *)errors
{
	_errors = [errors copy] ?: @[];
}

@end

@implementation PKPaymentRequestShippingMethodUpdate
@end

@implementation PKPaymentRequestMerchantSessionUpdate

- (instancetype)initWithStatus:(PKPaymentAuthorizationStatus)status merchantSession:(PKPaymentMerchantSession *)session
{
	if (!(self = [super init]))
		return nil;
	_status = status;
	_session = session;
	return self;
}

@end

@implementation PKPaymentAuthorizationController

+ (BOOL)canMakePayments
{
	return NO;
}

+ (BOOL)canMakePaymentsUsingNetworks:(NSArray<PKPaymentNetwork> *)supportedNetworks
{
	return NO;
}

+ (BOOL)canMakePaymentsUsingNetworks:(NSArray<PKPaymentNetwork> *)supportedNetworks capabilities:(PKMerchantCapability)capabilties
{
	return NO;
}

- (instancetype)initWithPaymentRequest:(PKPaymentRequest *)request
{
	return [super init];
}

// Presenting fails: the completion is told the sheet was not shown.
- (void)presentWithCompletion:(void (^)(BOOL))completion
{
	if (completion)
		dispatch_async(dispatch_get_main_queue(), ^{
			completion(NO);
		});
}

- (void)dismissWithCompletion:(void (^)(void))completion
{
	if (completion)
		dispatch_async(dispatch_get_main_queue(), completion);
}

@end
