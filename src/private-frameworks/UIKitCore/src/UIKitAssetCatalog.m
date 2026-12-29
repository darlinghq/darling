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

/* Named colors and images from a bundle's compiled asset catalog (Assets.car),
 * read by CoreUI's CUICatalog, which UIKit is built on as on macOS. */

#import "UIKitAssetCatalog.h"
#import "UIImageExtrasPrivate.h"
#import <CoreUI/CUICatalog.h>
#import <CoreUI/CUINamedColor.h>
#import <CoreUI/CUINamedImage.h>
#import <CoreUI/CUINamedVectorPDFImage.h>
#import <objc/runtime.h>
#include <string.h>

static CUICatalog *catalogOfBundle(NSBundle *bundle)
{
	return [CUICatalog defaultUICatalogForBundle:bundle ?: [NSBundle mainBundle]];
}

/* The appearances to ask the catalog for, in turn: its appearance for the
 * style, if it has one, then the default appearance (CoreUI does not fall back
 * from one to the other).  The value for any appearance serves the dark style
 * when there is no dark one.  Catalogs made for UIKit name their appearances
 * UIAppearance..., those made for AppKit NSAppearanceName...; a Mac Catalyst
 * application can be given either. */
static NSArray<NSString *> *appearancesForStyle(CUICatalog *catalog, BOOL dark)
{
	NSArray *listed = [catalog appearanceNames];
	NSArray *names = dark ? @[ @"UIAppearanceDark", @"NSAppearanceNameDarkAqua" ]
	                      : @[ @"UIAppearanceLight", @"NSAppearanceNameAqua" ];
	for (NSString *name in names)
		if ([listed containsObject:name])
			return @[ name, @"" ];
	/* A name the catalog does not list asks for the default appearance. */
	return @[ @"" ];
}

static BOOL isDark(UITraitCollection *traits)
{
	return [traits userInterfaceStyle] == UIUserInterfaceStyleDark;
}

static CGFloat scaleOfTraits(UITraitCollection *traits)
{
	CGFloat scale = [traits displayScale];
	if (scale <= 0)
		scale = [[UIScreen mainScreen] scale];
	return scale > 0 ? scale : 1;
}

#pragma mark - Colors

/* A system color name stored with a catalog color (systemPinkColor, labelColor,
 * ...) gives that UIColor class method's color.  The name comes from the file,
 * so only a getter that takes no argument and returns an object is called. */
static UIColor *systemColorNamed(NSString *name)
{
	if (![name hasSuffix:@"Color"])
		return nil;
	Method method = class_getClassMethod([UIColor class], NSSelectorFromString(name));
	if (method == NULL || method_getNumberOfArguments(method) != 2)
		return nil;
	char returnType[8] = { 0 };
	method_getReturnType(method, returnType, sizeof(returnType));
	if (strcmp(returnType, "@") != 0)
		return nil;
	id color = ((id (*)(Class, SEL))method_getImplementation(method))([UIColor class], method_getName(method));
	return [color isKindOfClass:[UIColor class]] ? color : nil;
}

static UIColor *colorOfNamedColor(CUINamedColor *named)
{
	NSString *system = [named systemColorName];
	UIColor *color = system != nil ? systemColorNamed(system) : nil;
	if (color != nil)
		return color;
	CGColorRef cgColor = [named cgColor];
	return cgColor != NULL ? [UIColor colorWithCGColor:cgColor] : nil;
}

static CUINamedColor *namedColor(CUICatalog *catalog, NSString *name, BOOL dark)
{
	for (NSString *appearance in appearancesForStyle(catalog, dark)) {
		CUINamedColor *color = [catalog colorWithName:name displayGamut:0 deviceIdiom:0 appearanceName:appearance];
		if (color != nil)
			return color;
	}
	return nil;
}

UIColor *_UIKitCatalogColor(NSString *name, NSBundle *bundle)
{
	if ([name length] == 0)
		return nil;
	CUICatalog *catalog = catalogOfBundle(bundle);
	CUINamedColor *light = namedColor(catalog, name, NO);
	if (light == nil)
		return nil;
	CUINamedColor *dark = namedColor(catalog, name, YES);
	UIColor *lightColor = colorOfNamedColor(light);
	if (dark == nil || [[dark appearance] isEqualToString:[light appearance]] || lightColor == nil)
		return lightColor;
	/* A color with a dark value is dynamic: it follows the style of the traits
	 * it is resolved with, whatever traits it was looked up for. */
	UIColor *darkColor = colorOfNamedColor(dark) ?: lightColor;
	return [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) {
		return isDark(traits) ? darkColor : lightColor;
	}];
}

#pragma mark - Images

/* The pixels of the first page of a PDF, drawn at the scale. */
static CGImageRef createRasterOfPDF(CGPDFDocumentRef document, CGFloat scale, CGSize *size)
{
	CGPDFPageRef page = document != NULL ? CGPDFDocumentGetPage(document, 1) : NULL;
	if (page == NULL)
		return NULL;
	CGRect box = CGPDFPageGetBoxRect(page, kCGPDFMediaBox);
	size_t width = (size_t)ceil(box.size.width * scale), height = (size_t)ceil(box.size.height * scale);
	if (width == 0 || height == 0 || width > 16384 || height > 16384)
		return NULL;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (context == NULL)
		return NULL;
	CGContextScaleCTM(context, scale, scale);
	CGContextTranslateCTM(context, -box.origin.x, -box.origin.y);
	CGContextDrawPDFPage(context, page);
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	*size = box.size;
	return image;
}

@interface _UIKitCatalogImageAsset : UIImageAsset
- (instancetype)initWithName:(NSString *)name catalog:(CUICatalog *)catalog;
@end

/* The image of the asset for the style and scale, without its asset. */
static UIImage *catalogImage(CUICatalog *catalog, NSString *name, BOOL dark, CGFloat scale)
{
	NSArray *appearances = appearancesForStyle(catalog, dark);
	UIImage *image = nil;
	BOOL template = NO;
	for (NSString *appearance in appearances) {
		CUINamedImage *named = [catalog imageWithName:name scaleFactor:scale deviceIdiom:0 appearanceName:appearance];
		if (named == nil || [named image] == NULL)
			continue;
		image = [UIImage imageWithCGImage:[named image] scale:[named scale] orientation:UIImageOrientationUp];
		template = [named isTemplate];
		if ([named hasSliceInformation]) {
			CUIEdgeInsets insets = [named edgeInsets];
			image = [image resizableImageWithCapInsets:UIEdgeInsetsMake(insets.top, insets.left, insets.bottom, insets.right)
			                              resizingMode:[named resizingMode] == CUIImageResizingModeTile
			                                               ? UIImageResizingModeTile : UIImageResizingModeStretch];
		}
		break;
	}
	if (image == nil) {
		/* A set that has only its vector data is drawn at the scale. */
		for (NSString *appearance in appearances) {
			CUINamedVectorImage *vector = [catalog namedVectorImageWithName:name scaleFactor:scale displayGamut:0
			                                                layoutDirection:0 appearanceName:appearance];
			CGSize size;
			CGImageRef pixels = vector != nil ? createRasterOfPDF([vector pdfDocument], scale, &size) : NULL;
			if (pixels == NULL)
				continue;
			image = [UIImage imageWithCGImage:pixels scale:scale orientation:UIImageOrientationUp];
			CGImageRelease(pixels);
			template = [vector isTemplate];
			break;
		}
	}
	if (image != nil && template)
		image = [image imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
	return image;
}

static const char catalogAssetKey;

static UIImage *withAsset(UIImage *image, _UIKitCatalogImageAsset *asset)
{
	/* The image keeps its asset; the asset makes its images on demand and
	 * does not keep them, so there is no cycle. */
	if (image != nil)
		objc_setAssociatedObject(image, &catalogAssetKey, asset, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

UIImageAsset *_UIKitCatalogImageAssetOf(UIImage *image)
{
	return objc_getAssociatedObject(image, &catalogAssetKey);
}

UIImage *_UIKitImageKeepingCatalogAsset(UIImage *image, UIImage *source)
{
	id asset = objc_getAssociatedObject(source, &catalogAssetKey);
	if (asset != nil && image != nil && image != source)
		objc_setAssociatedObject(image, &catalogAssetKey, asset, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return image;
}

@implementation _UIKitCatalogImageAsset {
	NSString *_name;
	CUICatalog *_catalog;
}

- (instancetype)initWithName:(NSString *)name catalog:(CUICatalog *)catalog
{
	if ((self = [super init])) {
		_name = [name copy];
		_catalog = catalog;
	}
	return self;
}

- (UIImage *)imageWithTraitCollection:(UITraitCollection *)traits
{
	/* An image an application registers itself wins over the catalog's. */
	UIImage *registered = [super imageWithTraitCollection:traits];
	if (registered != nil)
		return registered;
	traits = traits ?: [UITraitCollection currentTraitCollection];
	return withAsset(catalogImage(_catalog, _name, isDark(traits), scaleOfTraits(traits)), self);
}

@end

UIImage *_UIKitCatalogImage(NSString *name, NSBundle *bundle, UITraitCollection *traits)
{
	if ([name length] == 0)
		return nil;
	CUICatalog *catalog = catalogOfBundle(bundle);
	if (catalog == nil)
		return nil;
	traits = traits ?: [UITraitCollection currentTraitCollection];
	UIImage *image = catalogImage(catalog, name, isDark(traits), scaleOfTraits(traits));
	if (image == nil)
		return nil;
	return withAsset(image, [[_UIKitCatalogImageAsset alloc] initWithName:name catalog:catalog]);
}
