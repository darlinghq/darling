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
 * UIImagePickerController under Mac Catalyst: photos are picked from files and
 * there is no camera.  The application dismisses the picker from its delegate.
 */
#import "UIKitPanelPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <objc/message.h>

UIImagePickerControllerInfoKey const UIImagePickerControllerMediaType = @"UIImagePickerControllerMediaType";
UIImagePickerControllerInfoKey const UIImagePickerControllerOriginalImage = @"UIImagePickerControllerOriginalImage";
UIImagePickerControllerInfoKey const UIImagePickerControllerEditedImage = @"UIImagePickerControllerEditedImage";
UIImagePickerControllerInfoKey const UIImagePickerControllerCropRect = @"UIImagePickerControllerCropRect";
UIImagePickerControllerInfoKey const UIImagePickerControllerMediaURL = @"UIImagePickerControllerMediaURL";
UIImagePickerControllerInfoKey const UIImagePickerControllerImageURL = @"UIImagePickerControllerImageURL";
UIImagePickerControllerInfoKey const UIImagePickerControllerReferenceURL = @"UIImagePickerControllerReferenceURL";
UIImagePickerControllerInfoKey const UIImagePickerControllerMediaMetadata = @"UIImagePickerControllerMediaMetadata";
UIImagePickerControllerInfoKey const UIImagePickerControllerLivePhoto = @"UIImagePickerControllerLivePhoto";
UIImagePickerControllerInfoKey const UIImagePickerControllerPHAsset = @"UIImagePickerControllerPHAsset";

static NSString *const imageType = @"public.image";
static NSString *const movieType = @"public.movie";

@interface UIImagePickerController () <_UIPanelController>
@end

@implementation UIImagePickerController {
	UIImagePickerControllerSourceType _sourceType;
	NSArray<NSString *> *_mediaTypes;
	BOOL _allowsEditing;
	BOOL _showsCameraControls;
	UIView *_cameraOverlayView;
	CGAffineTransform _cameraViewTransform;
	UIImagePickerControllerImageURLExportPreset _exportPreset;
	NSUInteger _generation;
}

+ (BOOL)isSourceTypeAvailable:(UIImagePickerControllerSourceType)sourceType
{
	return sourceType == UIImagePickerControllerSourceTypePhotoLibrary
	       || sourceType == UIImagePickerControllerSourceTypeSavedPhotosAlbum;
}

+ (NSArray<NSString *> *)availableMediaTypesForSourceType:(UIImagePickerControllerSourceType)sourceType
{
	if (![self isSourceTypeAvailable:sourceType])
		return nil;
	return [NSArray arrayWithObjects:imageType, movieType, nil];
}

+ (BOOL)isCameraDeviceAvailable:(UIImagePickerControllerCameraDevice)cameraDevice { return NO; }
+ (BOOL)isFlashAvailableForCameraDevice:(UIImagePickerControllerCameraDevice)cameraDevice { return NO; }
+ (NSArray<NSNumber *> *)availableCaptureModesForCameraDevice:(UIImagePickerControllerCameraDevice)cameraDevice
{
	return nil;
}

- (instancetype)_initControllerWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super _initControllerWithNibName:nibName bundle:bundle])) {
		_sourceType = UIImagePickerControllerSourceTypePhotoLibrary;
		_mediaTypes = [NSArray arrayWithObject:imageType];
		_showsCameraControls = YES;
		_cameraViewTransform = CGAffineTransformIdentity;
		_videoMaximumDuration = 600;
		_videoQuality = UIImagePickerControllerQualityTypeMedium;
		_cameraFlashMode = UIImagePickerControllerCameraFlashModeAuto;
	}
	return self;
}

- (UIImagePickerControllerSourceType)sourceType { return _sourceType; }

- (void)setSourceType:(UIImagePickerControllerSourceType)sourceType
{
	if (![[self class] isSourceTypeAvailable:sourceType])
		[NSException raise:NSInvalidArgumentException format:@"Source type %ld not available", (long)sourceType];
	_sourceType = sourceType;
}

- (NSArray<NSString *> *)mediaTypes { return _mediaTypes; }
- (void)setMediaTypes:(NSArray<NSString *> *)types { _mediaTypes = [types copy]; }
- (BOOL)allowsEditing { return _allowsEditing; }
- (void)setAllowsEditing:(BOOL)allows { _allowsEditing = allows; }
- (BOOL)allowsImageEditing { return _allowsEditing; }
- (void)setAllowsImageEditing:(BOOL)allows { _allowsEditing = allows; }
- (BOOL)showsCameraControls { return _showsCameraControls; }
- (void)setShowsCameraControls:(BOOL)shows { _showsCameraControls = shows; }
- (UIView *)cameraOverlayView { return _cameraOverlayView; }
- (void)setCameraOverlayView:(UIView *)view { _cameraOverlayView = view; }
- (CGAffineTransform)cameraViewTransform { return _cameraViewTransform; }
- (void)setCameraViewTransform:(CGAffineTransform)transform { _cameraViewTransform = transform; }
- (UIImagePickerControllerImageURLExportPreset)imageExportPreset { return _exportPreset; }
- (void)setImageExportPreset:(UIImagePickerControllerImageURLExportPreset)preset { _exportPreset = preset; }

- (void)takePicture {}
- (BOOL)startVideoCapture { return NO; }
- (void)stopVideoCapture {}

- (UIPresentationController *)_builtInPresentationController
{
	return [[_UIPanelPresentationController alloc] _initWithPanelController:self];
}

- (void)_runPanel
{
	NSMutableArray *extensions = [NSMutableArray array];
	for (NSString *identifier in _mediaTypes) {
		if ([identifier isEqualToString:imageType])
			[extensions addObjectsFromArray:[NSArray arrayWithObjects:
				@"png", @"jpg", @"jpeg", @"gif", @"tif", @"tiff", @"bmp", @"heic", @"webp", nil]];
		else if ([identifier isEqualToString:movieType])
			[extensions addObjectsFromArray:[NSArray arrayWithObjects:@"mov", @"mp4", @"m4v", nil]];
	}
	NSUInteger generation = ++_generation;
	NSString *pictures = [NSHomeDirectory() stringByAppendingPathComponent:@"Pictures"];
	[UIMHPanels chooseFilesWithExtensions:extensions directories:NO multiple:NO
	                            directory:[NSURL fileURLWithPath:pictures isDirectory:YES] showHidden:NO
	                           completion:^(NSArray<NSURL *> *urls) {
		if (generation == self->_generation)
			[self _finishWithURL:[urls firstObject]];
	}];
}

- (void)_cancelPanel
{
	_generation++;
}

- (void)_finishWithURL:(NSURL *)url
{
	id<UIImagePickerControllerDelegate> delegate = (id)[self delegate];
	if (url == nil) {
		if ([delegate respondsToSelector:@selector(imagePickerControllerDidCancel:)])
			[delegate imagePickerControllerDidCancel:self];
		else
			_UIKitDismissPanelController(self, nil);
		return;
	}
	NSMutableDictionary *info = [NSMutableDictionary dictionary];
	/* The application gets its own copy of the file. */
	NSString *directory = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
	NSString *path = [directory stringByAppendingPathComponent:[url lastPathComponent]];
	NSURL *copy = url;
	if ([[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES
	                                               attributes:nil error:NULL]
	    && [[NSFileManager defaultManager] copyItemAtPath:[url path] toPath:path error:NULL])
		copy = [NSURL fileURLWithPath:path];
	UIImage *image = [UIImage imageWithContentsOfFile:[url path]];
	if (image != nil) {
		[info setObject:imageType forKey:UIImagePickerControllerMediaType];
		[info setObject:image forKey:UIImagePickerControllerOriginalImage];
		[info setObject:copy forKey:UIImagePickerControllerImageURL];
		/* There is no editing interface: the edited image is the original. */
		if (_allowsEditing) {
			[info setObject:image forKey:UIImagePickerControllerEditedImage];
			CGRect crop = CGRectMake(0, 0, [image size].width * [image scale], [image size].height * [image scale]);
			[info setObject:[NSValue value:&crop withObjCType:@encode(CGRect)] forKey:UIImagePickerControllerCropRect];
		}
	} else {
		[info setObject:movieType forKey:UIImagePickerControllerMediaType];
		[info setObject:copy forKey:UIImagePickerControllerMediaURL];
	}
	if ([delegate respondsToSelector:@selector(imagePickerController:didFinishPickingMediaWithInfo:)])
		[delegate imagePickerController:self didFinishPickingMediaWithInfo:info];
	else
		_UIKitDismissPanelController(self, nil);
}

@end

#pragma mark - Saving to the photo albums

/* Darling has no Photos library: what Catalyst adds to it is written to the
 * user's Pictures or Movies folder. */
static NSURL *albumURL(NSString *folder, NSString *extension)
{
	NSString *directory = [NSHomeDirectory() stringByAppendingPathComponent:folder];
	[[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES
	                                           attributes:nil error:NULL];
	NSString *name = [NSString stringWithFormat:@"Saved %@.%@", [[NSUUID UUID] UUIDString], extension];
	return [NSURL fileURLWithPath:[directory stringByAppendingPathComponent:name]];
}

static void reportSaved(id target, SEL selector, id subject, NSError *error, void *context)
{
	if (target == nil || selector == NULL)
		return;
	dispatch_async(dispatch_get_main_queue(), ^{
		((void (*)(id, SEL, id, NSError *, void *))objc_msgSend)(target, selector, subject, error, context);
	});
}

void UIImageWriteToSavedPhotosAlbum(UIImage *image, id completionTarget, SEL completionSelector, void *contextInfo)
{
	NSError *error = nil;
	NSData *data = image != nil ? UIImagePNGRepresentation(image) : nil;
	if (data == nil)
		error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileWriteUnknownError userInfo:nil];
	else
		[data writeToURL:albumURL(@"Pictures", @"png") options:NSDataWritingAtomic error:&error];
	reportSaved(completionTarget, completionSelector, image, error, contextInfo);
}

/* Not in the public headers; WebKit's UIKitSPI.h declares it.  The data is saved as it is, so its format and metadata
 * stay.  Data that ImageIO does not read, or whose type has no known file extension (AVIF), gives an error.  That the
 * completion gets the data first follows the functions beside it; it was not measured. */
void UIImageDataWriteToSavedPhotosAlbum(NSData *imageData, id completionTarget, SEL completionSelector, void *contextInfo)
{
	NSError *error = nil;
	CGImageSourceRef source = imageData != nil ? CGImageSourceCreateWithData((__bridge CFDataRef)imageData, NULL) : NULL;
	NSString *type = source != NULL ? (__bridge NSString *)CGImageSourceGetType(source) : nil;
	NSString *extension = type != nil ? [[UTType typeWithIdentifier:type] preferredFilenameExtension] : nil;
	if (extension == nil)
		error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileWriteUnknownError userInfo:nil];
	else
		[imageData writeToURL:albumURL(@"Pictures", extension) options:NSDataWritingAtomic error:&error];
	if (source != NULL)
		CFRelease(source);
	reportSaved(completionTarget, completionSelector, imageData, error, contextInfo);
}

BOOL UIVideoAtPathIsCompatibleWithSavedPhotosAlbum(NSString *videoPath)
{
	NSString *extension = [[videoPath pathExtension] lowercaseString];
	return [[NSArray arrayWithObjects:@"mov", @"mp4", @"m4v", nil] containsObject:extension]
	       && [[NSFileManager defaultManager] fileExistsAtPath:videoPath];
}

void UISaveVideoAtPathToSavedPhotosAlbum(NSString *videoPath, id completionTarget, SEL completionSelector,
                                         void *contextInfo)
{
	NSError *error = nil;
	if (!UIVideoAtPathIsCompatibleWithSavedPhotosAlbum(videoPath))
		error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileWriteUnknownError userInfo:nil];
	else
		[[NSFileManager defaultManager] copyItemAtURL:[NSURL fileURLWithPath:videoPath]
		                                        toURL:albumURL(@"Movies", [videoPath pathExtension]) error:&error];
	reportSaved(completionTarget, completionSelector, videoPath, error, contextInfo);
}
