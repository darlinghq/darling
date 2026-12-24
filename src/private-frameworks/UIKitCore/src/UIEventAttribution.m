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


#import <UIKit/UIKit.h>

@implementation UIEventAttribution {
	uint8_t _sourceIdentifier;
	NSURL *_destinationURL;
	NSString *_sourceDescription, *_purchaser;
}

- (instancetype)initWithSourceIdentifier:(uint8_t)sourceIdentifier destinationURL:(NSURL *)destinationURL
                       sourceDescription:(NSString *)sourceDescription purchaser:(NSString *)purchaser
{
	if ((self = [super init])) {
		_sourceIdentifier = sourceIdentifier;
		_destinationURL = [destinationURL copy];
		_sourceDescription = [sourceDescription copy];
		_purchaser = [purchaser copy];
	}
	return self;
}

- (uint8_t)sourceIdentifier { return _sourceIdentifier; }
- (NSURL *)destinationURL { return _destinationURL; }
- (NSURL *)reportEndpoint { return nil; }
- (NSString *)sourceDescription { return _sourceDescription; }
- (NSString *)purchaser { return _purchaser; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UIEventAttributionView
@end

@implementation UIScreenshotService
@end
