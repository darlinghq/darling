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
#import <ImageIO/ImageIO.h>

@implementation UIImageReaderConfiguration

- (id)copyWithZone:(NSZone *)zone
{
	UIImageReaderConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.prefersHighDynamicRange = _prefersHighDynamicRange;
	copy.preparesImagesForDisplay = _preparesImagesForDisplay;
	copy.preferredThumbnailSize = _preferredThumbnailSize;
	copy.pixelsPerInch = _pixelsPerInch;
	return copy;
}

@end

@implementation UIImageReader {
	UIImageReaderConfiguration *_configuration;
}

+ (instancetype)readerWithConfiguration:(UIImageReaderConfiguration *)configuration
{
	UIImageReader *reader = [[self alloc] init];
	reader->_configuration = [configuration copy];
	return reader;
}

+ (UIImageReader *)defaultReader
{
	static UIImageReader *reader;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		reader = [self readerWithConfiguration:[[UIImageReaderConfiguration alloc] init]];
	});
	return reader;
}

- (UIImageReaderConfiguration *)configuration { return [_configuration copy]; }

- (UIImage *)_imageFromSource:(CGImageSourceRef)source
{
	if (source == NULL)
		return nil;
	CGSize size = _configuration.preferredThumbnailSize;
	CGImageRef image;
	if (size.width > 0 && size.height > 0) {
		NSDictionary *options = @{
			(__bridge id)kCGImageSourceCreateThumbnailFromImageAlways : @YES,
			(__bridge id)kCGImageSourceCreateThumbnailWithTransform : @YES,
			(__bridge id)kCGImageSourceThumbnailMaxPixelSize : @(MAX(size.width, size.height)),
		};
		image = CGImageSourceCreateThumbnailAtIndex(source, 0, (__bridge CFDictionaryRef)options);
	} else {
		image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
	}
	CFRelease(source);
	if (image == NULL)
		return nil;
	UIImage *result = [UIImage imageWithCGImage:image];
	CGImageRelease(image);
	return result;
}

- (UIImage *)imageWithData:(NSData *)data
{
	return [self _imageFromSource:CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL)];
}

- (UIImage *)imageWithContentsOfFileURL:(NSURL *)url
{
	return [self _imageFromSource:CGImageSourceCreateWithURL((__bridge CFURLRef)url, NULL)];
}

/* The completion handler runs on a background queue. */
- (void)imageWithData:(NSData *)data completion:(void (^)(UIImage *))completion
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		completion([self imageWithData:data]);
	});
}

- (void)imageWithContentsOfFileURL:(NSURL *)url completion:(void (^)(UIImage *))completion
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		completion([self imageWithContentsOfFileURL:url]);
	});
}

@end
