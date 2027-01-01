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
/* Collaboration sharing: the restriction an application puts on a mode. */
#import <UIKit/UIKit.h>

UIActivityType const UIActivityTypeAddToHomeScreen = @"com.apple.UIKit.activity.AddToHomeScreen";
UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyShareRecipients = @"shareRecipients";
UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyCollaborationModeRestrictions =
	@"collaborationModeRestrictions";

@implementation UIActivityCollaborationModeRestriction

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)mode alertTitle:(NSString *)title
                        alertMessage:(NSString *)message alertDismissButtonTitle:(NSString *)dismiss
  alertRecoverySuggestionButtonTitle:(NSString *)suggestion alertRecoverySuggestionButtonLaunchURL:(NSURL *)url
{
	if ((self = [super init])) {
		_disabledMode = mode;
		_alertTitle = [title copy];
		_alertMessage = [message copy];
		_alertDismissButtonTitle = [dismiss copy];
		_alertRecoverySuggestionButtonTitle = [suggestion copy];
		_alertRecoverySuggestionButtonLaunchURL = [url copy];
	}
	return self;
}

- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)mode alertTitle:(NSString *)title
                        alertMessage:(NSString *)message alertDismissButtonTitle:(NSString *)dismiss
{
	return [self initWithDisabledMode:mode alertTitle:title alertMessage:message alertDismissButtonTitle:dismiss
		alertRecoverySuggestionButtonTitle:nil alertRecoverySuggestionButtonLaunchURL:nil];
}

- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)mode alertTitle:(NSString *)title
                        alertMessage:(NSString *)message
{
	return [self initWithDisabledMode:mode alertTitle:title alertMessage:message alertDismissButtonTitle:nil];
}

- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)mode
{
	return [self initWithDisabledMode:mode alertTitle:nil alertMessage:nil];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	Class string = [NSString class];
	return [self initWithDisabledMode:[coder decodeIntegerForKey:@"disabledMode"]
		alertTitle:[coder decodeObjectOfClass:string forKey:@"alertTitle"]
		alertMessage:[coder decodeObjectOfClass:string forKey:@"alertMessage"]
		alertDismissButtonTitle:[coder decodeObjectOfClass:string forKey:@"alertDismissButtonTitle"]
		alertRecoverySuggestionButtonTitle:[coder decodeObjectOfClass:string forKey:@"suggestionTitle"]
		alertRecoverySuggestionButtonLaunchURL:[coder decodeObjectOfClass:[NSURL class] forKey:@"suggestionURL"]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_disabledMode forKey:@"disabledMode"];
	[coder encodeObject:_alertTitle forKey:@"alertTitle"];
	[coder encodeObject:_alertMessage forKey:@"alertMessage"];
	[coder encodeObject:_alertDismissButtonTitle forKey:@"alertDismissButtonTitle"];
	[coder encodeObject:_alertRecoverySuggestionButtonTitle forKey:@"suggestionTitle"];
	[coder encodeObject:_alertRecoverySuggestionButtonLaunchURL forKey:@"suggestionURL"];
}

- (id)copyWithZone:(NSZone *)zone { return self; }

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p disabledMode=%ld title=%@>", [self class], self, (long)_disabledMode,
		_alertTitle];
}

@end
