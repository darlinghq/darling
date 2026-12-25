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
/*
 * The system controllers for services that are not available here: cloud
 * sharing, the dictionary and the video editor.
 */
#import "UIKitPrivate.h"

/* There is no iCloud: a share cannot be created or stopped. */
@implementation UICloudSharingController {
	id _share;
}

- (instancetype)initWithShare:(id)share container:(id)container
{
	if ((self = [super initWithNibName:nil bundle:nil]))
		_share = share;
	return self;
}

- (id)share { return _share; }

- (instancetype)initWithPreparationHandler:(void (^)(UICloudSharingController *,
                                            void (^)(id, id, NSError *)))preparationHandler
{
	return [super initWithNibName:nil bundle:nil];
}

- (UIActivityItemsConfiguration *)activityItemSource { return nil; }

- (void)viewDidAppear:(BOOL)animated
{
	[super viewDidAppear:animated];
	id<UICloudSharingControllerDelegate> delegate = _delegate;
	NSError *error = [NSError errorWithDomain:@"CKErrorDomain" code:9 /* not authenticated */
		userInfo:[NSDictionary dictionaryWithObject:@"iCloud is not available." forKey:NSLocalizedDescriptionKey]];
	[self dismissViewControllerAnimated:NO completion:^{
		[delegate cloudSharingController:self failedToSaveShareWithError:error];
	}];
}

@end

/* No dictionaries are installed. */
@implementation UIReferenceLibraryViewController

+ (BOOL)dictionaryHasDefinitionForTerm:(NSString *)term { return NO; }

- (instancetype)initWithTerm:(NSString *)term
{
	return [super initWithNibName:nil bundle:nil];
}

- (void)loadView
{
	UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 400, 300)];
	[view setBackgroundColor:[UIColor whiteColor]];
	UILabel *label = [[UILabel alloc] initWithFrame:[view bounds]];
	[label setText:@"No definition found."];
	[label setTextAlignment:NSTextAlignmentCenter];
	[label setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[view addSubview:label];
	[self setView:view];
}

@end

/* Video editing is not available under Mac Catalyst. */
@implementation UIVideoEditorController

+ (BOOL)canEditVideoAtPath:(NSString *)path { return NO; }

@end
