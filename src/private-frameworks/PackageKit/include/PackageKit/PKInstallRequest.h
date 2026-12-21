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

@class PKPackageSpecifier;

// What to install and where: the packages (PKPackageSpecifier objects) and the destination.
@interface PKInstallRequest : NSObject {
    NSArray *_packages;
    id _destination;
    NSInteger _minimumRequiredTrustLevel;
}

+ (instancetype)requestWithPackages:(NSArray<PKPackageSpecifier *> *)packages destination:(id)destination;

@property (nonatomic, readonly, copy) NSArray<PKPackageSpecifier *> *packages;
// The destination as it was given: an NSURL or an NSString path of the target volume or directory.
@property (nonatomic, readonly, strong) id destination;
// The file system path of the destination.
@property (nonatomic, readonly, copy) NSString *destinationPath;

// The lowest signature trust the packages must have. Darling does not check package signatures.
@property (nonatomic) NSInteger minimumRequiredTrustLevel;

// Obtains the right to install. A caller that runs as the administrator of the prefix has it; there is
// no authorization prompt to show.
- (BOOL)authorizeForRight:(NSString *)right allowingInteraction:(BOOL)allowInteraction;

// Checks the signatures of the packages against minimumRequiredTrustLevel. Darling does not check package
// signatures, so every package is trusted.
- (BOOL)evaluateTrustReturningError:(NSError **)error;

// Checks that the packages can be read and the destination exists.
- (BOOL)performPreflightCheckReturningError:(NSError **)error;

@end
