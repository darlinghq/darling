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

/* Both interactions attach to their view and keep their configuration; Darling
 * does not yet drive them from pointer drags, so their handlers do not run. */

@implementation UIBandSelectionInteraction {
	__weak UIView *_view;
	void (^_selectionHandler)(UIBandSelectionInteraction *);
}

- (instancetype)initWithSelectionHandler:(void (^)(UIBandSelectionInteraction *))selectionHandler
{
	if ((self = [super init])) {
		_selectionHandler = [selectionHandler copy];
		_enabled = YES;
	}
	return self;
}

- (UIBandSelectionInteractionState)state { return UIBandSelectionInteractionStatePossible; }
- (CGRect)selectionRect { return CGRectNull; }
- (UIKeyModifierFlags)initialModifierFlags { return 0; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end

@implementation UISpringLoadedInteraction {
	__weak UIView *_view;
	id<UISpringLoadedInteractionBehavior> _behavior;
	id<UISpringLoadedInteractionEffect> _effect;
	void (^_handler)(UISpringLoadedInteraction *, id<UISpringLoadedInteractionContext>);
}

- (instancetype)initWithInteractionBehavior:(id<UISpringLoadedInteractionBehavior>)behavior
                          interactionEffect:(id<UISpringLoadedInteractionEffect>)effect
                          activationHandler:(void (^)(UISpringLoadedInteraction *, id<UISpringLoadedInteractionContext>))handler
{
	if ((self = [super init])) {
		_behavior = behavior;
		_effect = effect;
		_handler = [handler copy];
	}
	return self;
}

- (instancetype)initWithActivationHandler:(void (^)(UISpringLoadedInteraction *, id<UISpringLoadedInteractionContext>))handler
{
	return [self initWithInteractionBehavior:nil interactionEffect:nil activationHandler:handler];
}

- (id<UISpringLoadedInteractionBehavior>)interactionBehavior { return _behavior; }
- (id<UISpringLoadedInteractionEffect>)interactionEffect { return _effect; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end
