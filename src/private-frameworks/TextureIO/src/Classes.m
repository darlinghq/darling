// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Answers every message it does not implement with a zero result and reports it to libdarlingstubs.
#define STUBGEN_CLASS_IMPL(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	@end

@interface TXRArrayElement : NSObject {
	id _faces;
}
@end
STUBGEN_CLASS_IMPL(TXRArrayElement)
@interface TXRAssetCatalogConfig : NSObject {
	id _baseFileAttributes;
	id _displayColorSpace;
	id _fileAttributesList;
	id _graphicsFeatureSet;
	id _idiom;
	id _memory;
	id _mipmapOption;
	id _pixelFormat;
	id _scaleFactor;
	id _texture;
}
@end
STUBGEN_CLASS_IMPL(TXRAssetCatalogConfig)
@interface TXRAssetCatalogFileAttributes : NSObject {
	id _colorSpace;
	id _exifOrientation;
	id _fileFormat;
}
@end
STUBGEN_CLASS_IMPL(TXRAssetCatalogFileAttributes)
@interface TXRAssetCatalogMipFileAttributes : NSObject {
	id _face;
	id _level;
}
@end
STUBGEN_CLASS_IMPL(TXRAssetCatalogMipFileAttributes)
@interface TXRAssetCatalogSet : NSObject {
	id _configs;
	id _cubemap;
	id _interpretation;
	id _name;
	id _origin;
}
@end
STUBGEN_CLASS_IMPL(TXRAssetCatalogSet)
@interface TXRDataConverter : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXRDataConverter)
@interface TXRDataScaler : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXRDataScaler)
@interface TXRDefaultBufferAllocator : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXRDefaultBufferAllocator)
@interface TXRImage : NSObject {
	id _buffer;
	id _bytesPerImage;
	id _bytesPerRow;
	id _offset;
}
@end
STUBGEN_CLASS_IMPL(TXRImage)
@interface TXRImageIndependent : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXRImageIndependent)
@interface TXRImageInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXRImageInfo)
@interface TXRMipmapLevel : NSObject {
	id _elements;
}
@end
STUBGEN_CLASS_IMPL(TXRMipmapLevel)
@interface TXROptions : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXROptions)
@interface TXRPixelFormatInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXRPixelFormatInfo)
@interface TXRTexture : NSObject {
	id _alphaInfo;
	id _bufferAllocator;
	id _cubemap;
	id _dimensions;
	id _mipmapLevels;
	id _pixelFormat;
}
@end
STUBGEN_CLASS_IMPL(TXRTexture)
@interface TXRTextureInfo : NSObject {
}
@end
STUBGEN_CLASS_IMPL(TXRTextureInfo)
