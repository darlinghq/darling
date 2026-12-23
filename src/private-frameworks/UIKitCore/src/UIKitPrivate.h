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
 * UIKitCore's internal interfaces between its own classes.  Nothing here is
 * public UIKit API, and nothing here exposes AppKit: the native side is reached
 * through UIKitMacHelper only.
 */

#ifndef UIKITCORE_UIKITPRIVATE_H
#define UIKITCORE_UIKITPRIVATE_H

#import <UIKit/UIKit.h>
#import <UIKitMacHelper/UIKitMacHelper.h>
#import <QuartzCore/QuartzCore.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIView (UIKitCorePrivate)
/* The view controller whose root view this is (it is the next responder). */
@property (nonatomic, weak, nullable, setter=_setViewController:) UIViewController *_viewController;
/* Called on every view of a subtree when its window changes. */
- (void)_propagateWillMoveToWindow:(nullable UIWindow *)window;
- (void)_propagateDidMoveToWindow;
@end

@interface UICubicTimingParameters (UIKitCorePrivate)
- (CAMediaTimingFunction *)_timingFunction;
@end

@interface UISpringTimingParameters (UIKitCorePrivate)
- (void)_configureSpring:(CASpringAnimation *)spring duration:(NSTimeInterval)duration;
@end

@interface UIViewController (UIKitCorePrivate)
/* Sends the appearance callbacks to the controller and to its children. */
- (void)_beginAppearance:(BOOL)appearing animated:(BOOL)animated;
- (void)_endAppearance:(BOOL)appearing animated:(BOOL)animated;
- (void)_setParentViewController:(nullable UIViewController *)parent;
@end

@interface UIWindow (UIKitCorePrivate)
- (void)_hostDidResize:(CGSize)size;
@end

@interface UIWindowScene (UIKitCorePrivate) <UIMHHostWindowClient>
- (void)_addWindow:(UIWindow *)window;
- (void)_removeWindow:(UIWindow *)window;
- (void)_windowDidChangeVisibility:(UIWindow *)window;
- (void)_makeKeyWindow:(UIWindow *)window;
@property (nonatomic, readonly, nullable) UIMHHostWindow *_hostWindow;
@end

@interface UIScene (UIKitCorePrivate)
- (void)_setActivationState:(UISceneActivationState)state;
@end

@interface UISceneSession (UIKitCorePrivate)
- (instancetype)_initWithRole:(UISceneSessionRole)role configuration:(UISceneConfiguration *)configuration;
- (void)_setScene:(nullable UIScene *)scene;
@end

@interface UISceneConnectionOptions (UIKitCorePrivate)
- (instancetype)_initEmpty;
@end

@interface UIApplication (UIKitCorePrivate)
/* The scene that receives windows created without one (initWithFrame:). */
@property (nonatomic, readonly, nullable) UIWindowScene *_defaultWindowScene;
- (void)_sceneDidConnect:(UIScene *)scene;
@end

@interface UITouch (UIKitCorePrivate)
- (instancetype)_initWithWindow:(UIWindow *)window view:(nullable UIView *)view location:(CGPoint)location
                      timestamp:(NSTimeInterval)timestamp tapCount:(NSUInteger)tapCount;
- (void)_updatePhase:(UITouchPhase)phase location:(CGPoint)location timestamp:(NSTimeInterval)timestamp;
@end

@interface UIEvent (UIKitCorePrivate)
- (instancetype)_initWithType:(UIEventType)type timestamp:(NSTimeInterval)timestamp
                modifierFlags:(UIKeyModifierFlags)flags buttonMask:(UIEventButtonMask)mask;
- (void)_setTouches:(NSSet<UITouch *> *)touches;
@end

@interface UIPressesEvent (UIKitCorePrivate)
- (void)_setPresses:(NSSet<UIPress *> *)presses;
@end

@interface UIPress (UIKitCorePrivate)
- (instancetype)_initWithKey:(nullable UIKey *)key type:(UIPressType)type phase:(UIPressPhase)phase
                      window:(nullable UIWindow *)window responder:(nullable UIResponder *)responder
                   timestamp:(NSTimeInterval)timestamp;
@end

@interface UIKey (UIKitCorePrivate)
- (instancetype)_initWithCharacters:(NSString *)characters charactersIgnoringModifiers:(NSString *)ignoring
                      modifierFlags:(UIKeyModifierFlags)flags keyCode:(UIKeyboardHIDUsage)keyCode;
@end

/* Implemented by Darling's own text views. */
@interface NSObject (UIKitCoreTextCommands)
- (void)_performTextCommand:(NSString *)command;
@end
/* Scrolls the innermost scroll view at or above view that can move in the
 * event's direction. */
FOUNDATION_EXPORT void _UIKitDispatchScroll(UIView * _Nullable view, UIMHScrollEvent *event) __attribute__((visibility("hidden")));
/* View animation blocks (UIViewAnimation.m). */
FOUNDATION_EXPORT id<CAAction> _UIViewAnimationAction(UIView *view, CALayer *layer, NSString *key) __attribute__((visibility("hidden")));
FOUNDATION_EXPORT void _UIViewWillSetAnimatableProperty(UIView *view, NSString *key) __attribute__((visibility("hidden")));
/* Runs animations with an explicit timing function or spring, as the public
 * block methods do. */
FOUNDATION_EXPORT void _UIViewRunAnimations(NSTimeInterval duration, NSTimeInterval delay,
                                            CAMediaTimingFunction * _Nullable timing,
                                            UISpringTimingParameters * _Nullable spring,
                                            void (^ _Nullable animations)(void),
                                            void (^ _Nullable completion)(BOOL finished)) __attribute__((visibility("hidden")));

/* The responder that is first responder, if any. */
FOUNDATION_EXPORT UIResponder * _Nullable _UIKitCurrentFirstResponder(void) __attribute__((visibility("hidden")));

/* The HID usage for a Mac virtual key code; 0 when there is none. */
FOUNDATION_EXPORT UIKeyboardHIDUsage _UIKitHIDUsageForMacKeyCode(unsigned short keyCode) __attribute__((visibility("hidden")));

NS_ASSUME_NONNULL_END

#endif /* UIKITCORE_UIKITPRIVATE_H */
