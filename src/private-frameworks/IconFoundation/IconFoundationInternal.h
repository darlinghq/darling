// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

@interface IFImage : NSObject {
	NSData *_data;
	NSUUID *_uuid;
	id _catalog;
	CGSize _pixelSize;
	CGFloat _scale;
	BOOL _placeholder;
	BOOL _largest;
}
@property(nonatomic, copy) NSData *data;
@property(nonatomic, readonly) NSData *bitmapData;
@property(nonatomic, readonly) NSUUID *uuid;
@property(nonatomic, strong) id catalog;
@property(nonatomic, readonly) CGSize pixelSize;
@property(nonatomic, readonly) CGFloat dimension;
@property(nonatomic, readonly) BOOL placeholder;
@property(nonatomic) BOOL largest;
- (instancetype)initWithCGImage:(CGImageRef)image scale:(CGFloat)scale;
- (instancetype)initWithCGImage:(CGImageRef)image scale:(CGFloat)scale minimumSize:(CGSize)minimumSize placeholder:(BOOL)placeholder;
- (instancetype)initWithData:(NSData *)data uuid:(NSUUID *)uuid;
- (instancetype)initWithContentsOfURL:(NSURL *)url;
- (instancetype)initWithContentsOfURL:(NSURL *)url scale:(CGFloat)scale;
- (CGFloat)darlingImageScale;
@end
