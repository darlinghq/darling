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
/* UIActivity and UIActivityItemProvider. */
#import "UIKitPrivate.h"
#import "ShareSheetPrivate.h"

UIActivityType const UIActivityTypePostToFacebook = @"com.apple.UIKit.activity.PostToFacebook";
UIActivityType const UIActivityTypePostToTwitter = @"com.apple.UIKit.activity.PostToTwitter";
UIActivityType const UIActivityTypePostToWeibo = @"com.apple.UIKit.activity.PostToWeibo";
UIActivityType const UIActivityTypeMessage = @"com.apple.UIKit.activity.Message";
UIActivityType const UIActivityTypeMail = @"com.apple.UIKit.activity.Mail";
UIActivityType const UIActivityTypePrint = @"com.apple.UIKit.activity.Print";
UIActivityType const UIActivityTypeCopyToPasteboard = @"com.apple.UIKit.activity.CopyToPasteboard";
UIActivityType const UIActivityTypeAssignToContact = @"com.apple.UIKit.activity.AssignToContact";
UIActivityType const UIActivityTypeSaveToCameraRoll = @"com.apple.UIKit.activity.SaveToCameraRoll";
UIActivityType const UIActivityTypeAddToReadingList = @"com.apple.UIKit.activity.AddToReadingList";
UIActivityType const UIActivityTypePostToFlickr = @"com.apple.UIKit.activity.PostToFlickr";
UIActivityType const UIActivityTypePostToVimeo = @"com.apple.UIKit.activity.PostToVimeo";
UIActivityType const UIActivityTypePostToTencentWeibo = @"com.apple.UIKit.activity.TencentWeibo";
UIActivityType const UIActivityTypeAirDrop = @"com.apple.UIKit.activity.AirDrop";
UIActivityType const UIActivityTypeOpenInIBooks = @"com.apple.UIKit.activity.OpenInIBooks";
UIActivityType const UIActivityTypeMarkupAsPDF = @"com.apple.UIKit.activity.MarkupAsPDF";
UIActivityType const UIActivityTypeSharePlay = @"com.apple.UIKit.activity.SharePlay";
UIActivityType const UIActivityTypeCollaborationInviteWithLink = @"com.apple.UIKit.activity.CollaborationInviteWithLink";
UIActivityType const UIActivityTypeCollaborationCopyLink = @"com.apple.UIKit.activity.CollaborationCopyLink";
UIActivityType const UIActivityTypeCloudSharing = @"com.apple.UIKit.activity.CloudSharing";
UIActivityType const UIActivityTypeCreateReminder = @"com.apple.reminders.sharingextension";
UIActivityType const UIActivityTypeSaveToFiles = @"com.apple.DocumentManagerUICore.SaveToFiles";
UIActivityType const UIActivityTypeSaveToNotes = @"com.apple.mobilenotes.SharingExtension";
UIActivityType const UIActivityTypeUserDefaults = @"com.apple.UIKit.activity.UserDefaults";

@implementation UIActivity {
	void (^_finished)(BOOL);
}

+ (UIActivityCategory)activityCategory { return UIActivityCategoryAction; }
- (UIActivityType)activityType { return nil; }
- (NSString *)activityTitle { return nil; }
- (UIImage *)activityImage { return nil; }
- (BOOL)canPerformWithActivityItems:(NSArray *)activityItems { return NO; }
- (void)prepareWithActivityItems:(NSArray *)activityItems {}
- (UIViewController *)activityViewController { return nil; }

- (void)performActivity
{
	[self activityDidFinish:YES];
}

- (void)_setFinishedHandler:(void (^)(BOOL completed))handler
{
	_finished = [handler copy];
}

- (void)activityDidFinish:(BOOL)completed
{
	void (^finished)(BOOL) = _finished;
	_finished = nil;
	if (finished != nil)
		finished(completed);
}

@end

@implementation UIActivityItemProvider {
	id _placeholder;
	UIActivityType _activityType;
}

- (instancetype)initWithPlaceholderItem:(id)placeholderItem
{
	if ((self = [super init]))
		_placeholder = placeholderItem;
	return self;
}

- (id)placeholderItem { return _placeholder; }
- (UIActivityType)activityType { return _activityType; }
- (void)_setActivityType:(UIActivityType)type { _activityType = [type copy]; }
- (id)item { return _placeholder; }

- (id)activityViewControllerPlaceholderItem:(UIActivityViewController *)activityViewController
{
	return _placeholder;
}

- (id)activityViewController:(UIActivityViewController *)activityViewController itemForActivityType:(UIActivityType)type
{
	[self _setActivityType:type];
	return [self item];
}

@end
