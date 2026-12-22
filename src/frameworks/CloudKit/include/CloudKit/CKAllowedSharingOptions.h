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

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// GUESS: the documentation gives no numbers for either set of options; one bit per case, "Any" being both.
// Not to be merged before they are confirmed on macOS.
typedef NS_OPTIONS(NSUInteger, CKSharingParticipantPermissionOption) {
    CKSharingParticipantPermissionOptionReadOnly = 1 << 0,
    CKSharingParticipantPermissionOptionReadWrite = 1 << 1,
    CKSharingParticipantPermissionOptionAny = CKSharingParticipantPermissionOptionReadOnly | CKSharingParticipantPermissionOptionReadWrite,
};

typedef NS_OPTIONS(NSUInteger, CKSharingParticipantAccessOption) {
    CKSharingParticipantAccessOptionAnyoneWithLink = 1 << 0,
    CKSharingParticipantAccessOptionSpecifiedRecipientsOnly = 1 << 1,
    CKSharingParticipantAccessOptionAny = CKSharingParticipantAccessOptionAnyoneWithLink | CKSharingParticipantAccessOptionSpecifiedRecipientsOnly,
};

// The choices an app offers to the system share sheet. Darling has no system sharing UI, so nothing reads them;
// the object only holds what the app sets.
@interface CKAllowedSharingOptions : NSObject <NSSecureCoding, NSCopying> {
@private
    CKSharingParticipantPermissionOption _allowedParticipantPermissionOptions;
    CKSharingParticipantAccessOption _allowedParticipantAccessOptions;
    BOOL _allowsAccessRequests;
    BOOL _allowsParticipantsToInviteOthers;
}

- (instancetype)initWithAllowedParticipantPermissionOptions:(CKSharingParticipantPermissionOption)allowedParticipantPermissionOptions
                            allowedParticipantAccessOptions:(CKSharingParticipantAccessOption)allowedParticipantAccessOptions;

// Any permission and any access.
@property (class, nonatomic, strong, readonly) CKAllowedSharingOptions *standardOptions;

@property (assign) CKSharingParticipantPermissionOption allowedParticipantPermissionOptions;
@property (assign) CKSharingParticipantAccessOption allowedParticipantAccessOptions;
@property (assign) BOOL allowsAccessRequests;
@property (assign) BOOL allowsParticipantsToInviteOthers;

@end

NS_ASSUME_NONNULL_END
