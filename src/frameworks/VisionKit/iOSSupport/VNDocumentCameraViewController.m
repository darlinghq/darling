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

// The Mac Catalyst document camera. There is no camera to scan with: isSupported answers NO, which the
// documentation asks apps to check first, and a presented scanner reports that the user cancelled.

NS_ASSUME_NONNULL_BEGIN

@class VNDocumentCameraViewController, VNDocumentCameraScan;

@protocol VNDocumentCameraViewControllerDelegate <NSObject>
@optional
- (void)documentCameraViewController:(VNDocumentCameraViewController *)controller didFinishWithScan:(VNDocumentCameraScan *)scan;
- (void)documentCameraViewControllerDidCancel:(VNDocumentCameraViewController *)controller;
- (void)documentCameraViewController:(VNDocumentCameraViewController *)controller didFailWithError:(NSError *)error;
@end

@interface VNDocumentCameraScan : NSObject
@property (nonatomic, readonly) NSUInteger pageCount;
@property (nonatomic, strong, readonly) NSString *title;
- (UIImage *)imageOfPageAtIndex:(NSUInteger)index;
@end

@interface VNDocumentCameraViewController : UIViewController
@property (class, nonatomic, readonly, getter=isSupported) BOOL supported;
@property (nonatomic, weak, nullable) id<VNDocumentCameraViewControllerDelegate> delegate;
@end

NS_ASSUME_NONNULL_END

@implementation VNDocumentCameraScan

- (UIImage *)imageOfPageAtIndex:(NSUInteger)index
{
	[NSException raise: NSRangeException format: @"page index %lu beyond page count 0", (unsigned long) index];
	return nil;
}

@end

@implementation VNDocumentCameraViewController

+ (BOOL)isSupported
{
	return NO;
}

- (void)viewDidAppear:(BOOL)animated
{
	[super viewDidAppear: animated];
	dispatch_async(dispatch_get_main_queue(), ^{
		id<VNDocumentCameraViewControllerDelegate> delegate = self.delegate;
		if ([delegate respondsToSelector: @selector(documentCameraViewControllerDidCancel:)])
			[delegate documentCameraViewControllerDidCancel: self];
	});
}

@end
