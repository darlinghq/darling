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

#import <CloudKit/CKAllowedSharingOptions.h>

// GUESS: the archive format is not documented; these keys are Darling's own.
static NSString * const PermissionOptionsKey = @"AllowedParticipantPermissionOptions";
static NSString * const AccessOptionsKey = @"AllowedParticipantAccessOptions";
static NSString * const AccessRequestsKey = @"AllowsAccessRequests";
static NSString * const InviteOthersKey = @"AllowsParticipantsToInviteOthers";

static NSNumber *decodeNumber(NSCoder *coder, NSString *key)
{
    id value = [coder decodeObjectOfClass:[NSNumber class] forKey:key];
    return [value isKindOfClass:[NSNumber class]] ? value : nil;
}

@implementation CKAllowedSharingOptions

@synthesize allowedParticipantPermissionOptions = _allowedParticipantPermissionOptions;
@synthesize allowedParticipantAccessOptions = _allowedParticipantAccessOptions;
@synthesize allowsAccessRequests = _allowsAccessRequests;
@synthesize allowsParticipantsToInviteOthers = _allowsParticipantsToInviteOthers;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

// GUESS: the object is mutable, so every caller gets its own.
+ (CKAllowedSharingOptions *)standardOptions
{
    return [[self alloc] initWithAllowedParticipantPermissionOptions:CKSharingParticipantPermissionOptionAny
                                     allowedParticipantAccessOptions:CKSharingParticipantAccessOptionAny];
}

- (instancetype)initWithAllowedParticipantPermissionOptions:(CKSharingParticipantPermissionOption)allowedParticipantPermissionOptions
                            allowedParticipantAccessOptions:(CKSharingParticipantAccessOption)allowedParticipantAccessOptions
{
    if ((self = [super init])) {
        _allowedParticipantPermissionOptions = allowedParticipantPermissionOptions;
        _allowedParticipantAccessOptions = allowedParticipantAccessOptions;
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    NSNumber *permission = decodeNumber(coder, PermissionOptionsKey);
    NSNumber *access = decodeNumber(coder, AccessOptionsKey);
    NSNumber *requests = decodeNumber(coder, AccessRequestsKey);
    NSNumber *invite = decodeNumber(coder, InviteOthersKey);
    if (permission == nil || access == nil || requests == nil || invite == nil) {
        return nil;
    }
    if ((self = [self initWithAllowedParticipantPermissionOptions:permission.unsignedIntegerValue
                                  allowedParticipantAccessOptions:access.unsignedIntegerValue])) {
        _allowsAccessRequests = requests.boolValue;
        _allowsParticipantsToInviteOthers = invite.boolValue;
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:@(self.allowedParticipantPermissionOptions) forKey:PermissionOptionsKey];
    [coder encodeObject:@(self.allowedParticipantAccessOptions) forKey:AccessOptionsKey];
    [coder encodeObject:@(self.allowsAccessRequests) forKey:AccessRequestsKey];
    [coder encodeObject:@(self.allowsParticipantsToInviteOthers) forKey:InviteOthersKey];
}

- (id)copyWithZone:(NSZone *)zone
{
    CKAllowedSharingOptions *copy = [[[self class] allocWithZone:zone]
        initWithAllowedParticipantPermissionOptions:self.allowedParticipantPermissionOptions
                    allowedParticipantAccessOptions:self.allowedParticipantAccessOptions];
    copy.allowsAccessRequests = self.allowsAccessRequests;
    copy.allowsParticipantsToInviteOthers = self.allowsParticipantsToInviteOthers;
    return copy;
}

@end
