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
 * Nib and storyboard loading inside UIKitCore: what UINib, UIStoryboard and
 * the classes that decode Interface Builder archives share.  Not public API.
 */
#ifndef UIKITCORE_UINIBLOADINGPRIVATE_H
#define UIKITCORE_UINIBLOADINGPRIVATE_H

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

/* Placeholder identifiers ibtool writes for the File's Owner, the first
 * responder and the storyboard a scene belongs to. */
extern NSString *const UINibFilesOwnerIdentifier;
extern NSString *const UINibFirstResponderIdentifier;
extern NSString *const UINibStoryboardPlaceholderIdentifier;

/* What placeholders resolve to while one nib is being instantiated.  Nested
 * instantiations (a nib loaded from initWithCoder: or awakeFromNib) each push
 * their own context. */
@interface UINibInstantiationContext : NSObject
@property (nonatomic, weak, nullable) id owner;
@property (nonatomic, copy, nullable) NSDictionary<NSString *, id> *externalObjects;
@property (nonatomic, weak, nullable) UIStoryboard *storyboard;
/* The bundle of the nib, for the resources (images) it names. */
@property (nonatomic, strong, nullable) NSBundle *bundle;
/* Called (once) instead of initWithCoder: for the scene's view controller;
 * valid only during the instantiation (the caller's block does not escape). */
@property (nonatomic, unsafe_unretained, nullable) UIStoryboardViewControllerCreator creator;
@property (nonatomic, copy, nullable) NSString *creatorIdentifier;
@property (nonatomic, weak, nullable) UIViewController *createdController;
+ (nullable UINibInstantiationContext *)current;
@end

/* The object a placeholder of the current context stands for; nil for an
 * unknown identifier.  The first responder resolves to UINibFirstResponder()
 * and a nil File's Owner to UINibMissingOwner(): archived collections cannot
 * hold nil. */
id _Nullable UINibResolvePlaceholder(NSString *identifier);
/* The objects standing for the first responder and for a nil owner. */
id UINibFirstResponder(void);
id UINibMissingOwner(void);
/* object, or nil for either stand-in. */
id _Nullable UINibConnectableObject(id _Nullable object);

/* Decoder classes for the private class names of Interface Builder archives. */
void UINibRegisterArchiveClasses(NSCoder *decoder);
/* The storyboard part of it: segue templates and view controller placeholders. */
void UINibRegisterStoryboardArchiveClasses(NSCoder *decoder);

/* The File's Owner of a storyboard scene nib: the nib connects the scene's
 * controller to it. */
@interface UIStoryboardSceneOwner : NSObject
@property (nonatomic, strong, nullable) UIViewController *sceneViewController;
@end

@interface UIViewController (UINibLoadingPrivate)
- (void)_setStoryboard:(nullable UIStoryboard *)storyboard;
@property (nonatomic, copy, setter=_setStoryboardIdentifier:, nullable) NSString *_storyboardIdentifier;
/* The segue templates of the controller's storyboard scene. */
@property (nonatomic, copy, setter=_setStoryboardSegueTemplates:, nullable) NSArray *_storyboardSegueTemplates;
/* The view nib of a storyboard scene, with the objects outside the view
 * (the controller among them) its placeholders stand for. */
@property (nonatomic, strong, setter=_setStoryboardViewNib:, nullable) UINib *_storyboardViewNib;
@property (nonatomic, copy, setter=_setExternalObjectsForViewLoading:, nullable) NSDictionary *_externalObjectsForViewLoading;
/* Loads the controller's view from its nib; NO when it has none. */
- (BOOL)_loadViewFromNib;
@end

/* The archived values of a view controller (UIViewController+Storyboard.m). */
NSString *_Nullable UIViewControllerNibNameFromCoder(NSCoder *coder);
NSBundle *_Nullable UIViewControllerNibBundleFromCoder(NSCoder *coder);
/* Applies the size class variations an interface file has for view's views. */
void _UIKitApplyNibTraitVariations(UIView *view, UITraitCollection *traits) __attribute__((visibility("hidden")));

void UIViewControllerDecodeNibValues(UIViewController *controller, NSCoder *coder);
void UIViewControllerEncodeNibValues(UIViewController *controller, NSCoder *coder);

@interface UINib (UINibLoadingPrivate)
- (instancetype)_initWithData:(nullable NSData *)data bundle:(nullable NSBundle *)bundle name:(nullable NSString *)name;
- (NSArray *)_instantiateWithContext:(UINibInstantiationContext *)context;
@end

@interface UIStoryboard (UINibLoadingPrivate)
@property (nonatomic, readonly) NSBundle *_bundle;
@property (nonatomic, readonly, copy) NSString *_name;
/* The storyboard a reference names, nil for the storyboard itself. */
- (UIStoryboard *)_storyboardNamed:(nullable NSString *)name;
- (__kindof UIViewController *)_instantiateViewControllerWithIdentifier:(NSString *)identifier
                                                                creator:(nullable UIStoryboardViewControllerCreator)creator;
@end

NS_ASSUME_NONNULL_END

#endif
