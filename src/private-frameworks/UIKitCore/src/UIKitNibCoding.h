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
 * Decoding UIKit objects from Interface Builder archives (and keyed archives
 * written by encodeWithCoder:).  The keys and their defaults were read off
 * ibtool output for our own sources (tests/fixtures/uikit-nib/README.md):
 * a key is written only when the value differs from the default, so an
 * absent key leaves the default the object's initializer set.
 */
#ifndef UIKITCORE_UIKITNIBCODING_H
#define UIKITCORE_UIKITNIBCODING_H

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

/* Called at the end of each class's own initWithCoder:, after the class has
 * set its defaults, with the values of that class only. */
void UINibDecodeView(UIView *view, NSCoder *coder);
void UINibEncodeView(UIView *view, NSCoder *coder);
void UINibDecodeControl(UIControl *control, NSCoder *coder);
void UINibDecodeButton(UIButton *button, NSCoder *coder);
void UINibDecodeLabel(UILabel *label, NSCoder *coder);
void UINibDecodeSwitch(UISwitch *control, NSCoder *coder);
void UINibDecodeSlider(UISlider *control, NSCoder *coder);
void UINibDecodeStepper(UIStepper *control, NSCoder *coder);
void UINibDecodeSegmentedControl(UISegmentedControl *control, NSCoder *coder);
void UINibDecodeTextField(UITextField *field, NSCoder *coder);
void UINibDecodeTextView(UITextView *view, NSCoder *coder);
void UINibDecodeProgressView(UIProgressView *view, NSCoder *coder);
void UINibDecodeActivityIndicatorView(UIActivityIndicatorView *view, NSCoder *coder);
void UINibDecodeStackView(UIStackView *view, NSCoder *coder);
void UINibDecodeScrollView(UIScrollView *view, NSCoder *coder);
void UINibDecodePageControl(UIPageControl *control, NSCoder *coder);
void UINibDecodeDatePicker(UIDatePicker *picker, NSCoder *coder);
void UINibDecodePickerView(UIPickerView *picker, NSCoder *coder);
void UINibDecodeSearchBar(UISearchBar *bar, NSCoder *coder);
void UINibDecodeVisualEffectView(UIVisualEffectView *view, NSCoder *coder);
void UINibDecodeWindow(UIWindow *window, NSCoder *coder);
void UINibDecodeTableView(UITableView *table, NSCoder *coder);
/* The cell's own subviews: the archived content view and labels. */
void UINibDecodeTableViewCell(UITableViewCell *cell, NSCoder *coder);
void UINibDecodeCollectionView(UICollectionView *view, NSCoder *coder);
void UINibDecodeCollectionViewCell(UICollectionViewCell *cell, NSCoder *coder);
void UINibDecodeFlowLayout(UICollectionViewFlowLayout *layout, NSCoder *coder);
void UINibDecodeGestureRecognizer(UIGestureRecognizer *recognizer, NSCoder *coder);
void UINibDecodeTableViewController(UITableViewController *controller, NSCoder *coder);
void UINibDecodeCollectionViewController(UICollectionViewController *controller, NSCoder *coder);
void UINibDecodeNavigationController(UINavigationController *controller, NSCoder *coder);
void UINibDecodeSplitViewController(UISplitViewController *controller, NSCoder *coder);
void UINibDecodeTabBarController(UITabBarController *controller, NSCoder *coder);
void UINibDecodePageViewController(UIPageViewController *controller, NSCoder *coder);

/* The archived content view of a cell, and the archived text, detail text
 * and image views (nil when the cell has none). */
UIView *_Nullable UINibCellArchivedView(NSCoder *coder, NSString *key);

/* A layout guide archived as a view's safe area or margins guide decodes as
 * that view's own guide; nil for any other guide. */
UILayoutGuide *_Nullable UINibSystemLayoutGuideReplacement(NSCoder *coder);

/* Archive values to the run-time NSTextAlignment (archives use the iOS
 * numbering: left 0, centre 1, right 2, justified 3, natural 4). */
NSTextAlignment UINibTextAlignment(NSInteger archived);
NSInteger UINibArchivedTextAlignment(NSTextAlignment alignment);

/* The first top-level object of a cell's or header's nib that is a kind of
 * cls (UINib.m); raises when the nib has none. */
id UINibInstantiateReusableView(UINib *nib, Class cls);
/* The objects the placeholders of a prototype nib stand for. */
void UINibSetPrototypeExternalObjects(UINib *nib, NSDictionary *objects);
/* Performs the segue Interface Builder attached to the selection of a
 * prototype cell, if any. */
void UINibPerformSelectionSegue(UIView *cell);

/* Copies what a decoded navigation item holds into a controller's own. */
void UINibCopyNavigationItem(UINavigationItem *from, UINavigationItem *to);
/* The private class names of view archives. */
void UINibRegisterViewArchiveClasses(NSCoder *coder);
/* The view controller values every controller archives. */
void UIViewControllerDecodeNibValuesCommon(UIViewController *controller, NSCoder *coder);
void UIViewControllerEncodeNibValuesCommon(UIViewController *controller, NSCoder *coder);

NS_ASSUME_NONNULL_END

#endif
