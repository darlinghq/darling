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
#ifndef UIKIT_UITEXTINPUTTRAITS_H
#define UIKIT_UITEXTINPUTTRAITS_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UITextAutocapitalizationType) {
	UITextAutocapitalizationTypeNone,
	UITextAutocapitalizationTypeWords,
	UITextAutocapitalizationTypeSentences,
	UITextAutocapitalizationTypeAllCharacters,
};

typedef NS_ENUM(NSInteger, UITextAutocorrectionType) {
	UITextAutocorrectionTypeDefault,
	UITextAutocorrectionTypeNo,
	UITextAutocorrectionTypeYes,
};

typedef NS_ENUM(NSInteger, UITextSpellCheckingType) {
	UITextSpellCheckingTypeDefault,
	UITextSpellCheckingTypeNo,
	UITextSpellCheckingTypeYes,
};

typedef NS_ENUM(NSInteger, UITextSmartQuotesType) {
	UITextSmartQuotesTypeDefault,
	UITextSmartQuotesTypeNo,
	UITextSmartQuotesTypeYes,
};

typedef NS_ENUM(NSInteger, UITextSmartDashesType) {
	UITextSmartDashesTypeDefault,
	UITextSmartDashesTypeNo,
	UITextSmartDashesTypeYes,
};

typedef NS_ENUM(NSInteger, UITextSmartInsertDeleteType) {
	UITextSmartInsertDeleteTypeDefault,
	UITextSmartInsertDeleteTypeNo,
	UITextSmartInsertDeleteTypeYes,
};

typedef NS_ENUM(NSInteger, UIKeyboardType) {
	UIKeyboardTypeDefault,
	UIKeyboardTypeASCIICapable,
	UIKeyboardTypeNumbersAndPunctuation,
	UIKeyboardTypeURL,
	UIKeyboardTypeNumberPad,
	UIKeyboardTypePhonePad,
	UIKeyboardTypeNamePhonePad,
	UIKeyboardTypeEmailAddress,
	UIKeyboardTypeDecimalPad,
	UIKeyboardTypeTwitter,
	UIKeyboardTypeWebSearch,
	UIKeyboardTypeASCIICapableNumberPad,
	UIKeyboardTypeAlphabet = UIKeyboardTypeASCIICapable,
};

typedef NS_ENUM(NSInteger, UIKeyboardAppearance) {
	UIKeyboardAppearanceDefault,
	UIKeyboardAppearanceDark,
	UIKeyboardAppearanceLight,
	UIKeyboardAppearanceAlert = UIKeyboardAppearanceDark,
};

typedef NS_ENUM(NSInteger, UIReturnKeyType) {
	UIReturnKeyDefault,
	UIReturnKeyGo,
	UIReturnKeyGoogle,
	UIReturnKeyJoin,
	UIReturnKeyNext,
	UIReturnKeyRoute,
	UIReturnKeySearch,
	UIReturnKeySend,
	UIReturnKeyYahoo,
	UIReturnKeyDone,
	UIReturnKeyEmergencyCall,
	UIReturnKeyContinue,
};

typedef NS_ENUM(NSInteger, UITextInlinePredictionType) {
	UITextInlinePredictionTypeDefault,
	UITextInlinePredictionTypeNo,
	UITextInlinePredictionTypeYes,
};

typedef NS_ENUM(NSInteger, UITextMathExpressionCompletionType) {
	UITextMathExpressionCompletionTypeDefault,
	UITextMathExpressionCompletionTypeNo,
	UITextMathExpressionCompletionTypeYes,
};

typedef NS_ENUM(NSInteger, UIWritingToolsBehavior) {
	UIWritingToolsBehaviorNone = -1,
	UIWritingToolsBehaviorDefault,
	UIWritingToolsBehaviorComplete,
	UIWritingToolsBehaviorLimited,
};

typedef NS_OPTIONS(NSUInteger, UIWritingToolsResultOptions) {
	UIWritingToolsResultDefault = 0,
	UIWritingToolsResultPlainText = 1 << 0,
	UIWritingToolsResultRichText = 1 << 1,
	UIWritingToolsResultList = 1 << 2,
	UIWritingToolsResultTable = 1 << 3,
};

typedef NSString *UITextContentType NS_TYPED_ENUM;
UIKIT_EXTERN UITextContentType const UITextContentTypeName;
UIKIT_EXTERN UITextContentType const UITextContentTypeCellularEID;
UIKIT_EXTERN UITextContentType const UITextContentTypeCellularIMEI;
UIKIT_EXTERN UITextContentType const UITextContentTypeNamePrefix;
UIKIT_EXTERN UITextContentType const UITextContentTypeGivenName;
UIKIT_EXTERN UITextContentType const UITextContentTypeMiddleName;
UIKIT_EXTERN UITextContentType const UITextContentTypeFamilyName;
UIKIT_EXTERN UITextContentType const UITextContentTypeNameSuffix;
UIKIT_EXTERN UITextContentType const UITextContentTypeNickname;
UIKIT_EXTERN UITextContentType const UITextContentTypeJobTitle;
UIKIT_EXTERN UITextContentType const UITextContentTypeOrganizationName;
UIKIT_EXTERN UITextContentType const UITextContentTypeLocation;
UIKIT_EXTERN UITextContentType const UITextContentTypeFullStreetAddress;
UIKIT_EXTERN UITextContentType const UITextContentTypeStreetAddressLine1;
UIKIT_EXTERN UITextContentType const UITextContentTypeStreetAddressLine2;
UIKIT_EXTERN UITextContentType const UITextContentTypeAddressCity;
UIKIT_EXTERN UITextContentType const UITextContentTypeAddressState;
UIKIT_EXTERN UITextContentType const UITextContentTypeAddressCityAndState;
UIKIT_EXTERN UITextContentType const UITextContentTypeSublocality;
UIKIT_EXTERN UITextContentType const UITextContentTypeCountryName;
UIKIT_EXTERN UITextContentType const UITextContentTypePostalCode;
UIKIT_EXTERN UITextContentType const UITextContentTypeTelephoneNumber;
UIKIT_EXTERN UITextContentType const UITextContentTypeEmailAddress;
UIKIT_EXTERN UITextContentType const UITextContentTypeURL;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardNumber;
UIKIT_EXTERN UITextContentType const UITextContentTypeUsername;
UIKIT_EXTERN UITextContentType const UITextContentTypePassword;
UIKIT_EXTERN UITextContentType const UITextContentTypeNewPassword;
UIKIT_EXTERN UITextContentType const UITextContentTypeOneTimeCode;
UIKIT_EXTERN UITextContentType const UITextContentTypeShipmentTrackingNumber;
UIKIT_EXTERN UITextContentType const UITextContentTypeFlightNumber;
UIKIT_EXTERN UITextContentType const UITextContentTypeDateTime;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardExpiration;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardExpirationMonth;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardExpirationYear;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardSecurityCode;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardType;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardName;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardGivenName;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardMiddleName;
UIKIT_EXTERN UITextContentType const UITextContentTypeCreditCardFamilyName;
UIKIT_EXTERN UITextContentType const UITextContentTypeBirthdate;
UIKIT_EXTERN UITextContentType const UITextContentTypeBirthdateDay;
UIKIT_EXTERN UITextContentType const UITextContentTypeBirthdateMonth;
UIKIT_EXTERN UITextContentType const UITextContentTypeBirthdateYear;

@class UITextInputPasswordRules;

@protocol UITextInputTraits <NSObject>
@optional
@property (nonatomic) UITextAutocapitalizationType autocapitalizationType;
@property (nonatomic) UITextAutocorrectionType autocorrectionType;
@property (nonatomic) UITextSpellCheckingType spellCheckingType;
@property (nonatomic) UITextSmartQuotesType smartQuotesType;
@property (nonatomic) UITextSmartDashesType smartDashesType;
@property (nonatomic) UITextSmartInsertDeleteType smartInsertDeleteType;
@property (nonatomic) UIKeyboardType keyboardType;
@property (nonatomic) UIKeyboardAppearance keyboardAppearance;
@property (nonatomic) UIReturnKeyType returnKeyType;
@property (nonatomic) BOOL enablesReturnKeyAutomatically;
@property (nonatomic, getter=isSecureTextEntry) BOOL secureTextEntry;
@property (null_unspecified, nonatomic, copy) UITextContentType textContentType;
@property (nonatomic) UITextInlinePredictionType inlinePredictionType;
@property (nonatomic) UITextMathExpressionCompletionType mathExpressionCompletionType;
@property (nullable, nonatomic, copy) UITextInputPasswordRules *passwordRules;
@property UIWritingToolsBehavior writingToolsBehavior;
@property UIWritingToolsResultOptions allowedWritingToolsResultOptions;
@property (nonatomic) BOOL allowsNumberPadPopover;
@end

NS_ASSUME_NONNULL_END

#endif
