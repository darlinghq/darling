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

#import <AdServices/AdServices.h>

// GUESS: the documentation does not give the string value of the domain.
NSErrorDomain const AAAttributionErrorDomain = @"com.apple.ads.attribution";

@implementation AAAttribution

// No attribution service is reachable, so no token can be generated: the call fails with the documented
// "platform not supported" error.
+ (NSString *)attributionTokenWithError:(NSError **)error
{
	if (error)
		*error = [NSError errorWithDomain: AAAttributionErrorDomain code: AAAttributionErrorCodePlatformNotSupported userInfo: nil];
	return nil;
}

@end
