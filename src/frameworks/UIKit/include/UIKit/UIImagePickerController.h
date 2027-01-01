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
#ifndef UIKIT_UIIMAGEPICKERCONTROLLER_H
#define UIKIT_UIIMAGEPICKERCONTROLLER_H

#import <UIKit/UINavigationController.h>
#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

@class UIImagePickerController;

typedef NS_ENUM(NSInteger, UIImagePickerControllerSourceType) {
	UIImagePickerControllerSourceTypePhotoLibrary,
	UIImagePickerControllerSourceTypeCamera,
	UIImagePickerControllerSourceTypeSavedPhotosAlbum,
};

typedef NS_ENUM(NSInteger, UIImagePickerControllerQualityType) {
	UIImagePickerControllerQualityTypeHigh,
	UIImagePickerControllerQualityTypeMedium,
	UIImagePickerControllerQualityTypeLow,
	UIImagePickerControllerQualityType640x480,
	UIImagePickerControllerQualityTypeIFrame1280x720,
	UIImagePickerControllerQualityTypeIFrame960x540,
};

typedef NS_ENUM(NSInteger, UIImagePickerControllerCameraCaptureMode) {
	UIImagePickerControllerCameraCaptureModePhoto,
	UIImagePickerControllerCameraCaptureModeVideo,
};

typedef NS_ENUM(NSInteger, UIImagePickerControllerCameraDevice) {
	UIImagePickerControllerCameraDeviceRear,
	UIImagePickerControllerCameraDeviceFront,
};

typedef NS_ENUM(NSInteger, UIImagePickerControllerCameraFlashMode) {
	UIImagePickerControllerCameraFlashModeOff = -1,
	UIImagePickerControllerCameraFlashModeAuto = 0,
	UIImagePickerControllerCameraFlashModeOn = 1,
};

typedef NS_ENUM(NSInteger, UIImagePickerControllerImageURLExportPreset) {
	UIImagePickerControllerImageURLExportPresetCompatible,
	UIImagePickerControllerImageURLExportPresetCurrent,
};

typedef NSString * UIImagePickerControllerInfoKey NS_TYPED_ENUM;

UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerMediaType;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerOriginalImage;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerEditedImage;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerCropRect;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerMediaURL;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerImageURL;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerReferenceURL;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerMediaMetadata;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerLivePhoto;
UIKIT_EXTERN UIImagePickerControllerInfoKey const UIImagePickerControllerPHAsset;

@protocol UIImagePickerControllerDelegate <NSObject>
@optional
- (void)imagePickerController:(UIImagePickerController *)picker didFinishPickingMediaWithInfo:(NSDictionary<UIImagePickerControllerInfoKey, id> *)info;
- (void)imagePickerControllerDidCancel:(UIImagePickerController *)picker;
@end

@interface UIImagePickerController : UINavigationController
+ (BOOL)isSourceTypeAvailable:(UIImagePickerControllerSourceType)sourceType;
+ (nullable NSArray<NSString *> *)availableMediaTypesForSourceType:(UIImagePickerControllerSourceType)sourceType;
+ (BOOL)isCameraDeviceAvailable:(UIImagePickerControllerCameraDevice)cameraDevice;
+ (BOOL)isFlashAvailableForCameraDevice:(UIImagePickerControllerCameraDevice)cameraDevice;
+ (nullable NSArray<NSNumber *> *)availableCaptureModesForCameraDevice:(UIImagePickerControllerCameraDevice)cameraDevice;
@property (nonatomic) UIImagePickerControllerSourceType sourceType;
@property (nonatomic, copy) NSArray<NSString *> *mediaTypes;
@property (nonatomic) BOOL allowsEditing;
/* The deprecated name of allowsEditing. */
@property (nonatomic) BOOL allowsImageEditing;
/* Video and camera settings: there is no camera, so they are only kept. */
@property (nonatomic) NSTimeInterval videoMaximumDuration;
@property (nonatomic) UIImagePickerControllerQualityType videoQuality;
@property (nullable, nonatomic, copy) NSString *videoExportPreset;
@property (nonatomic) UIImagePickerControllerCameraCaptureMode cameraCaptureMode;
@property (nonatomic) UIImagePickerControllerCameraDevice cameraDevice;
@property (nonatomic) UIImagePickerControllerCameraFlashMode cameraFlashMode;
@property (nonatomic) BOOL showsCameraControls;
@property (nullable, nonatomic, strong) __kindof UIView *cameraOverlayView;
@property (nonatomic) CGAffineTransform cameraViewTransform;
@property (nonatomic) UIImagePickerControllerImageURLExportPreset imageExportPreset;
- (void)takePicture;
- (BOOL)startVideoCapture;
- (void)stopVideoCapture;
@end

UIKIT_EXTERN void UIImageWriteToSavedPhotosAlbum(UIImage *image, id _Nullable completionTarget, SEL _Nullable completionSelector, void * _Nullable contextInfo);
UIKIT_EXTERN BOOL UIVideoAtPathIsCompatibleWithSavedPhotosAlbum(NSString *videoPath);
UIKIT_EXTERN void UISaveVideoAtPathToSavedPhotosAlbum(NSString *videoPath, id _Nullable completionTarget, SEL _Nullable completionSelector, void * _Nullable contextInfo);

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIIMAGEPICKERCONTROLLER_H */
