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

#import <IconServices/ISIconFactory.h>
#import <IconServices/ISBundleIcon.h>
#import <IconServices/ISTagIcon.h>

@implementation ISIconFactory

- (id)initWithBundleURL:(NSURL *)url type:(NSString *)type
{
	[self release];
	return (id)[[ISBundleIcon alloc] initWithBundleURL:url type:type];
}

- (id)initWithURL:(NSURL *)url
{
	[self release];
	if (url != nil && [url isFileURL]) {
		BOOL isDirectory = NO;
		NSString *path = [url path];
		if (path != nil && [[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDirectory] && isDirectory) {
			return (id)[[ISBundleIcon alloc] initWithBundleURL:url type:nil];
		}
	}
	NSString *tag = (url != nil) ? [url pathExtension] : nil;
	return (id)[[ISTagIcon alloc] initWithTag:tag];
}

@end
