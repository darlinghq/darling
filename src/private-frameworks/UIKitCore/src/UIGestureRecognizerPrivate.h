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

#ifndef UIKITCORE_UIGESTURERECOGNIZERPRIVATE_H
#define UIKITCORE_UIGESTURERECOGNIZERPRIVATE_H

#import "UIKitPrivate.h"
#import <UIKit/UIGestureRecognizerSubclass.h>

/* The touches of an event, sent to the recognizers of the views they began in
 * and then to the views. */
FOUNDATION_EXPORT void _UIKitGestureSendTouchEvent(UIWindow *window, UIEvent *event)
	__attribute__((visibility("hidden")));
/* The pointer moved with no button held (view nil when it left the window). */
FOUNDATION_EXPORT void _UIKitHoverMoved(UIWindow * _Nullable window, UIView * _Nullable view, CGPoint location,
                                        NSTimeInterval timestamp) __attribute__((visibility("hidden")));
/* A trackpad magnification or rotation.  phase is a UITouchPhase. */
FOUNDATION_EXPORT void _UIKitNativeTransform(UIView *view, BOOL rotation, CGFloat delta, CGPoint location,
                                             UITouchPhase phase) __attribute__((visibility("hidden")));

@interface UITouch (UIKitCoreGestures)
/* Changes the phase only, to describe a delayed delivery. */
- (void)_setPhase:(UITouchPhase)phase;
@end

@interface UIGestureRecognizer (UIKitCorePrivate)
@property (nonatomic, readonly) NSMutableArray<UITouch *> *_touches;
@property (nonatomic, weak, nullable, setter=_setView:) UIView *_view;
- (CGPoint)_windowLocation;
- (nullable UIWindow *)_window;
- (void)_setWindowLocation:(CGPoint)location window:(nullable UIWindow *)window;
- (BOOL)_acceptsButtonMask:(UIEventButtonMask)mask;
/* A timer on the main run loop, cancelled by -reset. */
- (void)_startTimer:(NSTimeInterval)interval handler:(void (^)(void))handler;
- (void)_cancelTimer;
/* Back to Possible, ready for the next sequence. */
- (void)_finishSequence;
@end

#endif
