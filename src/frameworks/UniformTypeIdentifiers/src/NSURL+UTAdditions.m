/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <UniformTypeIdentifiers/NSURL+UTAdditions.h>
#import <UniformTypeIdentifiers/UTCoreTypes.h>
#import <UniformTypeIdentifiers/UTType.h>
#import "UTFilenameExtension.h"

@implementation NSURL (UTAdditions)

- (NSURL *)URLByAppendingPathComponent:(NSString *)partialName conformingToType:(UTType *)contentType
{
	NSString *extension = [partialName length] ? UTExtensionToAppend([partialName pathExtension], contentType) : nil;
	if (extension)
		partialName = [NSString stringWithFormat: @"%@.%@", partialName, extension];
	return [self URLByAppendingPathComponent: partialName isDirectory: [contentType conformsToType: UTTypeDirectory]];
}

- (NSURL *)URLByAppendingPathExtensionForType:(UTType *)contentType
{
	NSString *extension = UTExtensionToAppend([self pathExtension], contentType);
	return extension ? [self URLByAppendingPathExtension: extension] : self;
}

@end
