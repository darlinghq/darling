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

#import <Foundation/Foundation.h>
#import <Security/Security.h>

typedef NS_ENUM(NSInteger, SFTrustChoice) {
    SFTrustChoiceDefault,
    SFTrustChoiceAlways,
    SFTrustChoiceNever,
    SFTrustChoiceMixed, // not one setting for exactly these policies; only shown, never saved
};

// What the current user has decided about the certificate for these policies. A decision for more than one of them, such as for every
// use or for every host, gives SFTrustChoiceMixed.
SFTrustChoice SFReadTrustChoice(SecCertificateRef certificate, NSArray *policies);

// Changes the settings for these policies only, and keeps all others.
OSStatus SFSaveTrustChoice(SecCertificateRef certificate, NSArray *policies, SFTrustChoice choice);
