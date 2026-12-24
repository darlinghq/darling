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
/* The document browser's custom actions and transition. */
#import "UIKitPrivate.h"

@implementation UIDocumentBrowserAction {
	void (^_handler)(NSArray<NSURL *> *);
}

- (instancetype)initWithIdentifier:(NSString *)identifier localizedTitle:(NSString *)localizedTitle
                      availability:(UIDocumentBrowserActionAvailability)availability
                           handler:(void (^)(NSArray<NSURL *> *))handler
{
	if ((self = [super init])) {
		_identifier = [identifier copy];
		_localizedTitle = [localizedTitle copy];
		_availability = availability;
		_handler = [handler copy];
		_supportedContentTypes = [NSArray arrayWithObject:@"public.item"];
	}
	return self;
}

- (void)_performWithURLs:(NSArray<NSURL *> *)urls
{
	_handler(urls);
}

@end

@implementation UIDocumentBrowserTransitionController

- (instancetype)_init
{
	return [super init];
}

- (NSTimeInterval)transitionDuration:(id<UIViewControllerContextTransitioning>)context
{
	return 0.25;
}

- (void)animateTransition:(id<UIViewControllerContextTransitioning>)context
{
	UIView *container = [context containerView];
	UIView *to = [context viewForKey:UITransitionContextToViewKey];
	UIView *from = [context viewForKey:UITransitionContextFromViewKey];
	UIView *target = _targetView;
	if (to != nil)
		[container addSubview:to];
	UIView *moving = to != nil ? to : from;
	CGRect full = [moving frame];
	if (target != nil)
		[moving setFrame:to != nil ? [container convertRect:[target bounds] fromView:target] : full];
	[moving setAlpha:to != nil ? 0 : 1];
	[UIView animateWithDuration:[self transitionDuration:context] animations:^{
		[moving setAlpha:to != nil ? 1 : 0];
		if (target != nil)
			[moving setFrame:to != nil ? full : [container convertRect:[target bounds] fromView:target]];
	} completion:^(BOOL finished) {
		[context completeTransition:![context transitionWasCancelled]];
	}];
}

@end
