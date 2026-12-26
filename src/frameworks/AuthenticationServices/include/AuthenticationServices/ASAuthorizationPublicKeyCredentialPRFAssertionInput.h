/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#ifndef _AS_AUTHORIZATION_PUBLIC_KEY_CREDENTIAL_PRF_ASSERTION_INPUT_H_
#define _AS_AUTHORIZATION_PUBLIC_KEY_CREDENTIAL_PRF_ASSERTION_INPUT_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@class ASAuthorizationPublicKeyCredentialPRFAssertionInputValues;

@interface ASAuthorizationPublicKeyCredentialPRFAssertionInput : NSObject {
	ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *_inputValues;
	NSDictionary<NSData *, ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *> *_perCredentialInputValues;
}

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)initWithInputValues:(nullable ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *)inputValues
           perCredentialInputValues:(nullable NSDictionary<NSData *, ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *> *)perCredentialInputValues;

@property (nonatomic, nullable, readonly) ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *inputValues;
@property (nonatomic, copy, nullable, readonly) NSDictionary<NSData *, ASAuthorizationPublicKeyCredentialPRFAssertionInputValues *> *perCredentialInputValues;

@end

NS_ASSUME_NONNULL_END

#endif
