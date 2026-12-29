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

#ifndef _AS_AUTHORIZATION_PUBLIC_KEY_CREDENTIAL_LARGE_BLOB_REGISTRATION_INPUT_H_
#define _AS_AUTHORIZATION_PUBLIC_KEY_CREDENTIAL_LARGE_BLOB_REGISTRATION_INPUT_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirement) {
	ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementRequired = 0,
	ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirementPreferred = 1,
};

@interface ASAuthorizationPublicKeyCredentialLargeBlobRegistrationInput : NSObject {
	ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirement _supportRequirement;
}

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)initWithSupportRequirement:(ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirement)requirement;

@property (nonatomic) ASAuthorizationPublicKeyCredentialLargeBlobSupportRequirement supportRequirement;

@end

NS_ASSUME_NONNULL_END

#endif
