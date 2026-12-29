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

#ifndef _PASSKIT_H_
#define _PASSKIT_H_

#import <UIKit/UIKit.h>
#import <Contacts/Contacts.h>

NS_ASSUME_NONNULL_BEGIN

@class PKPass, PKPaymentAuthorizationController, PKAddPassesViewController;

FOUNDATION_EXPORT NSString * const PKPassKitErrorDomain;
FOUNDATION_EXPORT NSString * const PKPaymentErrorDomain;
FOUNDATION_EXPORT NSString * const PKPassLibraryDidChangeNotification;
FOUNDATION_EXPORT NSString * const PKPaymentErrorContactFieldUserInfoKey;
FOUNDATION_EXPORT NSString * const PKPaymentErrorPostalAddressUserInfoKey;

typedef NS_ENUM(NSInteger, PKPassKitErrorCode) {
	PKUnknownError = -1,
	PKInvalidDataError = 1,
	PKUnsupportedVersionError,
	PKInvalidSignature,
	PKNotEntitledError,
};

typedef NS_ENUM(NSInteger, PKPaymentErrorCode) {
	PKPaymentUnknownError = -1,
	PKPaymentShippingContactInvalidError = 1,
	PKPaymentBillingContactInvalidError,
	PKPaymentShippingAddressUnserviceableError,
	PKPaymentCouponCodeInvalidError,
	PKPaymentCouponCodeExpiredError,
};

typedef NSString *PKContactField NS_STRING_ENUM;
FOUNDATION_EXPORT PKContactField const PKContactFieldPostalAddress;
FOUNDATION_EXPORT PKContactField const PKContactFieldEmailAddress;
FOUNDATION_EXPORT PKContactField const PKContactFieldPhoneNumber;
FOUNDATION_EXPORT PKContactField const PKContactFieldName;
FOUNDATION_EXPORT PKContactField const PKContactFieldPhoneticName;

typedef NSString *PKPaymentNetwork NS_EXTENSIBLE_STRING_ENUM;
FOUNDATION_EXPORT PKPaymentNetwork const PKPaymentNetworkAmex;
FOUNDATION_EXPORT PKPaymentNetwork const PKPaymentNetworkChinaUnionPay;
FOUNDATION_EXPORT PKPaymentNetwork const PKPaymentNetworkDiscover;
FOUNDATION_EXPORT PKPaymentNetwork const PKPaymentNetworkJCB;
FOUNDATION_EXPORT PKPaymentNetwork const PKPaymentNetworkMasterCard;
FOUNDATION_EXPORT PKPaymentNetwork const PKPaymentNetworkMaestro;
FOUNDATION_EXPORT PKPaymentNetwork const PKPaymentNetworkVisa;

typedef NS_OPTIONS(NSUInteger, PKMerchantCapability) {
	PKMerchantCapability3DS = 1UL << 0,
	PKMerchantCapabilityEMV = 1UL << 1,
	PKMerchantCapabilityCredit = 1UL << 2,
	PKMerchantCapabilityDebit = 1UL << 3,
	PKMerchantCapabilityInstantFundsOut = 1UL << 7,
};

typedef NS_ENUM(NSInteger, PKPaymentSummaryItemType) {
	PKPaymentSummaryItemTypeFinal,
	PKPaymentSummaryItemTypePending,
};

typedef NS_ENUM(NSInteger, PKPaymentAuthorizationStatus) {
	PKPaymentAuthorizationStatusSuccess,
	PKPaymentAuthorizationStatusFailure,
	PKPaymentAuthorizationStatusInvalidBillingPostalAddress,
	PKPaymentAuthorizationStatusInvalidShippingPostalAddress,
	PKPaymentAuthorizationStatusInvalidShippingContact,
	PKPaymentAuthorizationStatusPINRequired,
	PKPaymentAuthorizationStatusPINIncorrect,
	PKPaymentAuthorizationStatusPINLockout,
};

typedef NS_ENUM(NSUInteger, PKShippingType) {
	PKShippingTypeShipping,
	PKShippingTypeDelivery,
	PKShippingTypeStorePickup,
	PKShippingTypeServicePickup,
};

@interface PKObject : NSObject
@end

@interface PKPass : PKObject
- (nullable instancetype)initWithData:(NSData *)data error:(NSError **)error;
@property (nonatomic, copy, readonly) NSString *serialNumber;
@property (nonatomic, copy, readonly) NSString *passTypeIdentifier;
@property (nonatomic, copy, readonly) NSString *localizedName;
@property (nonatomic, copy, readonly, nullable) NSURL *passURL;
@end

@interface PKPassLibrary : NSObject
+ (BOOL)isPassLibraryAvailable;
- (NSArray<PKPass *> *)passes;
- (BOOL)containsPass:(PKPass *)pass;
- (nullable PKPass *)passWithPassTypeIdentifier:(NSString *)identifier serialNumber:(NSString *)serialNumber;
@end

@protocol PKAddPassesViewControllerDelegate <NSObject>
@optional
- (void)addPassesViewControllerDidFinish:(PKAddPassesViewController *)controller;
@end

@interface PKAddPassesViewController : UIViewController
+ (BOOL)canAddPasses;
- (nullable instancetype)initWithPass:(PKPass *)pass;
- (nullable instancetype)initWithPasses:(NSArray<PKPass *> *)passes;
@property (nonatomic, weak, nullable) id<PKAddPassesViewControllerDelegate> delegate;
@end

@interface PKPaymentSummaryItem : NSObject
@property (nonatomic, copy) NSString *label;
@property (nonatomic, copy) NSDecimalNumber *amount;
@property (nonatomic, assign) PKPaymentSummaryItemType type;
+ (instancetype)summaryItemWithLabel:(NSString *)label amount:(NSDecimalNumber *)amount;
+ (instancetype)summaryItemWithLabel:(NSString *)label amount:(NSDecimalNumber *)amount type:(PKPaymentSummaryItemType)type;
@end


@interface PKShippingMethod : PKPaymentSummaryItem
@property (nonatomic, copy, nullable) NSString *identifier;
@property (nonatomic, copy, nullable) NSString *detail;
@end

@interface PKRecurringPaymentSummaryItem : PKPaymentSummaryItem
@property (nonatomic, copy, nullable) NSDate *startDate;
@property (nonatomic, assign) NSCalendarUnit intervalUnit;
@property (nonatomic, assign) NSInteger intervalCount;
@property (nonatomic, copy, nullable) NSDate *endDate;
@end

@interface PKRecurringPaymentRequest : NSObject
@property (nonatomic, copy) NSString *paymentDescription;
@property (nonatomic, strong) PKRecurringPaymentSummaryItem *regularBilling;
@property (nonatomic, strong) NSURL *managementURL;
@property (nonatomic, copy, nullable) NSString *billingAgreement;
- (instancetype)initWithPaymentDescription:(NSString *)paymentDescription regularBilling:(PKRecurringPaymentSummaryItem *)regularBilling managementURL:(NSURL *)managementURL;
@end

@interface PKPaymentRequest : NSObject
@property (nonatomic, copy) NSString *merchantIdentifier;
@property (nonatomic, copy) NSString *countryCode;
@property (nonatomic, copy) NSArray<PKPaymentNetwork> *supportedNetworks;
@property (nonatomic, assign) PKMerchantCapability merchantCapabilities;
@property (nonatomic, copy) NSArray<PKPaymentSummaryItem *> *paymentSummaryItems;
@property (nonatomic, copy) NSString *currencyCode;
@property (nonatomic, strong) NSSet<PKContactField> *requiredBillingContactFields;
@property (nonatomic, strong) NSSet<PKContactField> *requiredShippingContactFields;
@property (nonatomic, copy, nullable) NSArray<PKShippingMethod *> *shippingMethods;
@property (nonatomic, assign) PKShippingType shippingType;
@property (nonatomic, copy, nullable) NSData *applicationData;
@property (nonatomic, copy, nullable) NSSet<NSString *> *supportedCountries;
@property (nonatomic, strong, nullable) PKRecurringPaymentRequest *recurringPaymentRequest;
@end

@interface PKPaymentAuthorizationResult : NSObject
@property (nonatomic, assign) PKPaymentAuthorizationStatus status;
@property (nonatomic, copy, null_resettable) NSArray<NSError *> *errors;
- (instancetype)initWithStatus:(PKPaymentAuthorizationStatus)status errors:(nullable NSArray<NSError *> *)errors;
@end

@interface PKPaymentMerchantSession : NSObject
- (instancetype)initWithDictionary:(NSDictionary *)dictionary;
@end

@interface PKPaymentRequestUpdate : NSObject
@property (nonatomic, assign) PKPaymentAuthorizationStatus status;
@property (nonatomic, copy) NSArray<PKPaymentSummaryItem *> *paymentSummaryItems;
- (instancetype)initWithPaymentSummaryItems:(NSArray<PKPaymentSummaryItem *> *)paymentSummaryItems;
@end

@interface PKPaymentRequestShippingContactUpdate : PKPaymentRequestUpdate
@property (nonatomic, copy, null_resettable) NSArray<NSError *> *errors;
@property (nonatomic, copy) NSArray<PKShippingMethod *> *shippingMethods;
- (instancetype)initWithErrors:(nullable NSArray<NSError *> *)errors paymentSummaryItems:(NSArray<PKPaymentSummaryItem *> *)paymentSummaryItems shippingMethods:(NSArray<PKShippingMethod *> *)shippingMethods;
@end

@interface PKPaymentRequestShippingMethodUpdate : PKPaymentRequestUpdate
@end

@interface PKPaymentRequestMerchantSessionUpdate : NSObject
@property (nonatomic, assign) PKPaymentAuthorizationStatus status;
@property (nonatomic, strong, nullable) PKPaymentMerchantSession *session;
- (instancetype)initWithStatus:(PKPaymentAuthorizationStatus)status merchantSession:(nullable PKPaymentMerchantSession *)session;
@end

@protocol PKPaymentAuthorizationControllerDelegate <NSObject>
- (void)paymentAuthorizationControllerDidFinish:(PKPaymentAuthorizationController *)controller;
@end

@interface PKPaymentAuthorizationController : NSObject
+ (BOOL)canMakePayments;
+ (BOOL)canMakePaymentsUsingNetworks:(NSArray<PKPaymentNetwork> *)supportedNetworks;
+ (BOOL)canMakePaymentsUsingNetworks:(NSArray<PKPaymentNetwork> *)supportedNetworks capabilities:(PKMerchantCapability)capabilties;
@property (nonatomic, weak, nullable) id<PKPaymentAuthorizationControllerDelegate> delegate;
- (instancetype)initWithPaymentRequest:(PKPaymentRequest *)request;
- (void)presentWithCompletion:(nullable void (^)(BOOL success))completion;
- (void)dismissWithCompletion:(nullable void (^)(void))completion;
@end

typedef NS_ENUM(NSInteger, PKPaymentButtonStyle) {
	PKPaymentButtonStyleWhite = 0,
	PKPaymentButtonStyleWhiteOutline,
	PKPaymentButtonStyleBlack,
	PKPaymentButtonStyleAutomatic,
};

typedef NS_ENUM(NSInteger, PKPaymentButtonType) {
	PKPaymentButtonTypePlain = 0,
	PKPaymentButtonTypeBuy,
	PKPaymentButtonTypeSetUp,
	PKPaymentButtonTypeInStore,
	PKPaymentButtonTypeDonate,
	PKPaymentButtonTypeCheckout,
	PKPaymentButtonTypeBook,
	PKPaymentButtonTypeSubscribe,
};

@interface PKPaymentButton : UIButton
+ (instancetype)buttonWithType:(PKPaymentButtonType)buttonType style:(PKPaymentButtonStyle)buttonStyle;
- (instancetype)initWithPaymentButtonType:(PKPaymentButtonType)type paymentButtonStyle:(PKPaymentButtonStyle)style;
@property (nonatomic, assign) CGFloat cornerRadius;
@end

@interface PKContact : NSObject
@property (nonatomic, strong, nullable) NSPersonNameComponents *name;
@property (nonatomic, strong, nullable) CNPostalAddress *postalAddress;
@property (nonatomic, strong, nullable) NSString *emailAddress;
@property (nonatomic, strong, nullable) CNPhoneNumber *phoneNumber;
@end

@interface PKPaymentMethod : NSObject
@property (nonatomic, copy, readonly, nullable) NSString *displayName;
@property (nonatomic, copy, readonly, nullable) PKPaymentNetwork network;
@end

@interface PKPaymentToken : NSObject
@property (nonatomic, strong, readonly) PKPaymentMethod *paymentMethod;
@property (nonatomic, copy, readonly) NSString *transactionIdentifier;
@property (nonatomic, copy, readonly) NSData *paymentData;
@end

@interface PKPayment : NSObject
@property (nonatomic, strong, readonly) PKPaymentToken *token;
@property (nonatomic, strong, readonly, nullable) PKContact *billingContact;
@property (nonatomic, strong, readonly, nullable) PKContact *shippingContact;
@property (nonatomic, strong, readonly, nullable) PKShippingMethod *shippingMethod;
@end

@class PKPaymentAuthorizationViewController;

@protocol PKPaymentAuthorizationViewControllerDelegate <NSObject>
@optional
- (void)paymentAuthorizationViewController:(PKPaymentAuthorizationViewController *)controller didAuthorizePayment:(PKPayment *)payment completion:(void (^)(PKPaymentAuthorizationStatus status))completion;
- (void)paymentAuthorizationViewController:(PKPaymentAuthorizationViewController *)controller didAuthorizePayment:(PKPayment *)payment handler:(void (^)(PKPaymentAuthorizationResult *result))completion;
@required
- (void)paymentAuthorizationViewControllerDidFinish:(PKPaymentAuthorizationViewController *)controller;
@end

@interface PKPaymentAuthorizationViewController : UIViewController
+ (BOOL)canMakePayments;
+ (BOOL)canMakePaymentsUsingNetworks:(NSArray<PKPaymentNetwork> *)supportedNetworks;
+ (BOOL)canMakePaymentsUsingNetworks:(NSArray<PKPaymentNetwork> *)supportedNetworks capabilities:(PKMerchantCapability)capabilties;
@property (nonatomic, weak, nullable) id<PKPaymentAuthorizationViewControllerDelegate> delegate;
- (nullable instancetype)initWithPaymentRequest:(PKPaymentRequest *)request;
@end

NS_ASSUME_NONNULL_END

#endif
