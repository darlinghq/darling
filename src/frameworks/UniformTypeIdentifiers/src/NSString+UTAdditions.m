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

#import <UniformTypeIdentifiers/NSString+UTAdditions.h>
#import <UniformTypeIdentifiers/UTType.h>
#include <CoreServices/CoreServices.h>
#import "UTFilenameExtension.h"

// Not in the public LaunchServices headers; CoreServices exports it (also on macOS).
extern CFArrayRef UTTypeCopyParentIdentifiers(CFStringRef uti);

// The preferred extension of the type, or else of its nearest supertype that has one.
static NSString *UTInheritedExtension(NSString *identifier)
{
	NSMutableArray *queue = [NSMutableArray arrayWithObject: identifier];
	for (NSUInteger i = 0; i < [queue count]; i++) {
		CFStringRef current = (CFStringRef) [queue objectAtIndex: i];
		NSString *extension = [(NSString *) UTTypeCopyPreferredTagWithClass(current, kUTTagClassFilenameExtension) autorelease];
		if (extension)
			return extension;
		// Sorted as in the Swift overlay, so that both take the same supertype's extension.
		NSArray *parents = [(NSArray *) UTTypeCopyParentIdentifiers(current) autorelease];
		for (NSString *parent in [parents sortedArrayUsingSelector: @selector(compare:)])
			if (![queue containsObject: parent])
				[queue addObject: parent];
	}
	return nil;
}

NSString *UTExtensionToAppend(NSString *existing, UTType *type)
{
	NSString *inherited = UTInheritedExtension([type identifier]);
	if (!inherited || [existing isEqualToString: inherited])
		return nil;
	NSArray *own = [(NSArray *) UTTypeCopyAllTagsWithClass((CFStringRef) [type identifier], kUTTagClassFilenameExtension) autorelease];
	for (NSString *tag in own)
		if ([tag caseInsensitiveCompare: existing] == NSOrderedSame)
			return nil;
	// A lookup with a supertype can return a dynamic type that only claims to conform, so require a declared one.
	UTType *current = [existing length] ? [UTType typeWithFilenameExtension: existing conformingToType: type] : nil;
	if ([current isDeclared] && [current conformsToType: type])
		return nil;
	return inherited;
}

@implementation NSString (UTAdditions)

- (NSString *)stringByAppendingPathComponent:(NSString *)partialName conformingToType:(UTType *)contentType
{
	NSString *extension = [partialName length] ? UTExtensionToAppend([partialName pathExtension], contentType) : nil;
	if (extension)
		partialName = [NSString stringWithFormat: @"%@.%@", partialName, extension];
	return [self stringByAppendingPathComponent: partialName];
}

- (NSString *)stringByAppendingPathExtensionForType:(UTType *)contentType
{
	NSString *extension = UTExtensionToAppend([self pathExtension], contentType);
	NSString *result = extension ? [self stringByAppendingPathExtension: extension] : nil;
	return result ? result : [[self copy] autorelease];
}

@end
