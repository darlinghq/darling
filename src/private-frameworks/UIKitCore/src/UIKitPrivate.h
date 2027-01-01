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

/* Private QuartzCore surface used for materials. */
@interface CALayer (UIKitBackdropLayer)
@property (nonatomic) BOOL darlingFillsSuperlayerBounds;
@end

typedef NS_ENUM(NSInteger, UIKitBackdropMaterial) {
	UIKitBackdropPopover = -4,
	UIKitBackdropGlass,
	UIKitBackdropClearGlass,
	UIKitBackdropBarGlass,
};

extern UIColor *_UIKitConfigureBackdrop(CALayer *_Nullable __strong *_Nullable layer, NSInteger material,
                                        UITraitCollection *traits, UIColor *_Nullable tint)
    __attribute__((visibility("hidden")));

@interface UIView (UIKitCorePrivate)
/* The view controller whose root view this is (it is the next responder). */
@property (nonatomic, weak, nullable, setter=_setViewController:) UIViewController *_viewController;
/* Called on every view of a subtree when its window changes. */
- (void)_propagateWillMoveToWindow:(nullable UIWindow *)window;
- (void)_propagateDidMoveToWindow;
/* Gives the focus to a view of this tree that asked for it outside a visible window.  For a tree that has just come into
 * a window and a window that has just been shown. */
- (void)_grantAwaitedFocus;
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
- (void)_setHostTopInset:(CGFloat)inset;
- (CGFloat)_outsideTitlebarHeight;
@end

@interface UIWindowScene (UIKitCorePrivate) <UIMHHostWindowClient>
- (void)_addWindow:(UIWindow *)window;
- (void)_removeWindow:(UIWindow *)window;
- (void)_windowDidChangeVisibility:(UIWindow *)window;
- (void)_makeKeyWindow:(UIWindow *)window;
@property (nonatomic, readonly, nullable) UIMHHostWindow *_hostWindow;
- (void)_hostWasCreated;
/* A scroll view began or ceased to show scrolled content under the toolbar. */
- (void)_scrollView:(UIScrollView *)scrollView isScrolledUnderToolbar:(BOOL)scrolled;
@end

@interface UIOpenURLContext (UIKitCorePrivate)
- (instancetype)_initWithURL:(NSURL *)url;
@end

@interface UISceneOpenURLOptions (UIKitCorePrivate)
- (instancetype)_initEmpty;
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
- (void)_setURLContexts:(nullable NSSet *)contexts userActivities:(nullable NSSet *)activities;
@end

@interface UIApplication (UIKitCorePrivate)
/* The scene that receives windows created without one (initWithFrame:). */
@property (nonatomic, readonly, nullable) UIWindowScene *_defaultWindowScene;
- (void)_sceneDidConnect:(UIScene *)scene;
- (UIScene *)_connectSceneWithRole:(UISceneSessionRole)role userActivities:(nullable NSSet *)activities
                       URLContexts:(nullable NSSet *)contexts activate:(BOOL)activate;
- (void)_destroySceneSession:(UISceneSession *)session;
- (void)_openURLs:(NSArray<NSURL *> *)urls;
@end

@interface UITouch (UIKitCorePrivate)
- (instancetype)_initWithWindow:(UIWindow *)window view:(nullable UIView *)view location:(CGPoint)location
                      timestamp:(NSTimeInterval)timestamp tapCount:(NSUInteger)tapCount;
- (void)_updatePhase:(UITouchPhase)phase location:(CGPoint)location timestamp:(NSTimeInterval)timestamp;
/* Where the touch began, in its window. */
- (CGPoint)_startLocation;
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
FOUNDATION_EXPORT void _UIKitScrollContentByKey(UIWindow *window, UIKeyboardHIDUsage usage) __attribute__((visibility("hidden")));
FOUNDATION_EXPORT void _UIKitDispatchScroll(UIView * _Nullable view, UIMHScrollEvent *event) __attribute__((visibility("hidden")));
/* A transition's coordinator and the context handed to animators
 * (UITransitionCoordinator.m). */
@interface _UITransition : NSObject <UIViewControllerTransitionCoordinator, UIViewControllerContextTransitioning>
- (instancetype)initWithContainer:(UIView *)container from:(nullable UIViewController *)from
                               to:(nullable UIViewController *)to style:(UIModalPresentationStyle)style
                         animated:(BOOL)animated;
- (void)setView:(nullable UIView *)view forKey:(UITransitionContextViewKey)key initialFrame:(CGRect)initial finalFrame:(CGRect)final;
/* Runs the transition: with the animator when there is one, else with the
 * animations block; alongside animations run with either.  completion is
 * called once. */
- (void)runWithAnimator:(nullable id<UIViewControllerAnimatedTransitioning>)animator
               duration:(NSTimeInterval)duration animations:(nullable void (^)(void))animations
             completion:(void (^)(BOOL completed))completion;
/* With an interaction controller, it starts the transition instead of the
 * animator. */
- (void)setInteractor:(nullable id<UIViewControllerInteractiveTransitioning>)interactor;
- (nullable id<UIViewImplicitlyAnimating>)_interactiveAnimator;
/* Calls the coordinator's completion blocks. */
- (void)finishCoordinating;
@end

@interface UIPresentationController (UIKitCorePrivate)
- (void)_dismissByUser;
- (void)_setPresentingViewController:(UIViewController *)presenting;
- (void)_presentingViewDidLayOut;
- (void)_presentAnimated:(BOOL)animated source:(UIViewController *)source completion:(nullable void (^)(void))completion;
- (void)_dismissAnimated:(BOOL)animated completion:(nullable void (^)(void))completion;
/* The user asked to dismiss, by clicking outside. */
- (void)_userDismiss;
/* The area dimmed behind the presented view; nil when nothing is dimmed. */
- (nullable UIColor *)_dimmingColor;
@property (nonatomic, readonly, nullable) _UITransition *_transition;
@end

/* The view a bar shows for a bar button item; nil for spaces. */
@interface UIBarButtonItem (UIKitCorePrivate)
- (nullable UIView *)_makeView;
- (nullable UIView *)_view;
- (CGFloat)_spaceWidth;
- (BOOL)_isFlexibleSpace;
@end

/* A bar is told when an item it shows changes. */
@protocol _UIBarItemOwner <NSObject>
- (void)_itemsChanged;
@end

@interface UIBarItem (UIKitCorePrivate)
- (void)_setOwner:(nullable id<_UIBarItemOwner>)owner;
@end

@interface UINavigationItem (UIKitCorePrivate)
- (void)_setOwner:(nullable id<_UIBarItemOwner>)owner;
@end

@interface UINavigationController (UIKitCoreBarClasses)
- (void)_setBarClass:(nullable Class)barClass toolbarClass:(nullable Class)toolbarClass;
@end

@interface UIAlertController (UIKitCoreLegacyAlert)
- (void)_setTextFields:(nullable NSArray *)fields;
@end

/* What initWithNibName:bundle: does. UIKit's own subclasses override this one, and their other initializers call it:
 * on macOS those do not reach initWithNibName:bundle: of an application's subclass, which may refuse the call. */
@interface UIViewController (UIKitCoreInitializer)
- (instancetype)_initControllerWithNibName:(nullable NSString *)nibName bundle:(nullable NSBundle *)bundle;
@end

@interface UIViewController (UIKitCoreTraitOverrides)
- (nullable UITraitCollection *)_parentOverrideTraits;
@end

@interface UIViewController (UIKitCoreContainers)
- (void)_titleChanged;
- (nullable _UITransition *)_containerTransition;
@end

@interface UIViewController (UIKitCorePresentation)
/* Ends a presentation: forgets the relation between the two controllers. */
- (void)_didEndPresentation;
- (void)_presentationContextDidLayOut;
- (BOOL)_isDismissing;
- (void)_setDismissing:(BOOL)dismissing;
- (void)_setPresenting:(BOOL)presenting;
/* For controllers that always bring their own presentation controller. */
- (nullable UIPresentationController *)_builtInPresentationController;
@end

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

/* Core Animation's presentation layers, declared here so that UIKitCore builds
 * against QuartzCore headers without them. */
@interface CALayer (UIKitCorePresentation)
- (nullable instancetype)presentationLayer;
- (instancetype)modelLayer;
@end

/* A property a recorded animation block changed. */
@interface _UIAnimationTrack : NSObject
@property (nonatomic, strong) UIView *view;
@property (nonatomic, strong) CALayer *layer;
@property (nonatomic, copy) NSString *key;
@property (nonatomic, strong, nullable) id fromValue;
@property (nonatomic, strong, nullable) id toValue;
@property (nonatomic) CGFloat delayFactor;
@end

/* Runs the block with the changes recorded rather than animated. */
FOUNDATION_EXPORT void _UIViewRecordAnimations(NSMutableArray<_UIAnimationTrack *> *tracks,
                                               void (^animations)(void)) __attribute__((visibility("hidden")));
/* Runs the block and collects the block animations it asks for instead of
 * running them. */
FOUNDATION_EXPORT void _UIViewCaptureAnimations(void (^block)(void), NSMutableArray *blocks,
                                                NSMutableArray *completions) __attribute__((visibility("hidden")));

/* The responder that is first responder, if any. */
FOUNDATION_EXPORT UIResponder * _Nullable _UIKitCurrentFirstResponder(void) __attribute__((visibility("hidden")));

/* The HID usage for a Mac virtual key code; 0 when there is none. */
FOUNDATION_EXPORT UIKeyboardHIDUsage _UIKitHIDUsageForMacKeyCode(unsigned short keyCode) __attribute__((visibility("hidden")));

/* Moves the focus from a single-line text input (UIFocus+Movement.m). */
FOUNDATION_EXPORT BOOL _UIKitFocusTab(BOOL backwards) __attribute__((visibility("hidden")));

/* State preservation (UIStateRestoration+Saving.m). */
FOUNDATION_EXPORT void _UIKitSaveState(BOOL usesScenes) __attribute__((visibility("hidden")));
FOUNDATION_EXPORT void _UIKitRestoreApplicationState(void) __attribute__((visibility("hidden")));
FOUNDATION_EXPORT void _UIKitRestoreSceneSession(UISceneSession *session) __attribute__((visibility("hidden")));
FOUNDATION_EXPORT NSUInteger _UIKitPendingSceneCount(UISceneSessionRole role) __attribute__((visibility("hidden")));
FOUNDATION_EXPORT void _UIKitExtendStateRestoration(NSInteger by) __attribute__((visibility("hidden")));

NS_ASSUME_NONNULL_END

/* Whether the application is made for the Mac idiom (UIDeviceFamily 6). */
extern BOOL _UIKitHasMacIdiom(void) __attribute__((visibility("hidden")));

/* Whether the process is an iOS program (device or Simulator) and not a Mac Catalyst one.  Where the two platforms differ, the
 * iOS behaviour goes behind this and the Catalyst one, which can be measured on a Mac, is the other branch. */
extern BOOL _UIKitIsIOS(void) __attribute__((visibility("hidden")));
/* The view a button press goes to, with the passthroughViews of popovers honoured. */
extern UIView *_UIKitViewForPress(UIWindow *window, CGPoint location) __attribute__((visibility("hidden")));

#endif /* UIKITCORE_UIKITPRIVATE_H */
