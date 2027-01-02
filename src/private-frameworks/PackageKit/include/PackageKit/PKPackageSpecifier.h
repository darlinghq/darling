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

// Names one package of an install request: the URL or path of the package file.
@interface PKPackageSpecifier : NSObject {
    id _package;
    NSString *_prefixPath;
}

- (instancetype)initWithPackage:(id)package;

// The package as it was given: a PKPackage, an NSURL or an NSString path.
@property (nonatomic, readonly, strong) id package;
// The file system path of the package, or nil when it is not a local file.
@property (nonatomic, readonly, copy) NSString *packagePath;

// Where a relocatable package is to be installed, when it is not at its default location. The install
// request records it; the installer engine installs at the location the package names.
@property (nonatomic, copy) NSString *prefixPath;

@end
