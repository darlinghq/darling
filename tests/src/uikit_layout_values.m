/*
 * Copyright (C) 2026 Darling Developers
 *
 * Contract: the NSCollectionLayoutDimension, NSCollectionLayoutSize,
 * NSCollectionLayoutSpacing and NSCollectionLayoutEdgeSpacing value classes
 * from UIKit's public documentation.  The classes are looked up at run time so
 * the failure without UIKit installed is a missing class, not a link error.
 */
#import <UIKit/UIKit.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/message.h>
#include <stdio.h>

#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

int main(void)
{
    @autoreleasepool {
        /* UIKit is an iOSSupport framework, so it is not linked by default. */
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
            printf("FAIL: dlopen: %s\n", dlerror());
            return 1;
        }
        Class dimension = NSClassFromString(@"NSCollectionLayoutDimension");
        Class size = NSClassFromString(@"NSCollectionLayoutSize");
        Class spacing = NSClassFromString(@"NSCollectionLayoutSpacing");
        Class edges = NSClassFromString(@"NSCollectionLayoutEdgeSpacing");
        Class fontClass = NSClassFromString(@"UIFont");
        CHECK(dimension && size && spacing && edges && fontClass);
        NSCollectionLayoutDimension *width = [dimension fractionalWidthDimension:0.25];
        NSCollectionLayoutDimension *height = [dimension absoluteDimension:44];
        CHECK(width.dimension == 0.25 && width.isFractionalWidth);
        CHECK(!width.isFractionalHeight && !width.isAbsolute && !width.isEstimated);
        CHECK(height.dimension == 44 && height.isAbsolute);
        NSCollectionLayoutDimension *estimated = [dimension estimatedDimension:120];
        CHECK(estimated.isEstimated && estimated.dimension == 120);
        NSCollectionLayoutDimension *fractionalHeight = [dimension fractionalHeightDimension:0.5];
        CHECK(fractionalHeight.isFractionalHeight && fractionalHeight.dimension == 0.5);
        NSCollectionLayoutSize *layoutSize = [size sizeWithWidthDimension:width heightDimension:height];
        CHECK(layoutSize.widthDimension.dimension == 0.25 && layoutSize.heightDimension.dimension == 44);
        NSCollectionLayoutSpacing *fixed = [spacing fixedSpacing:8];
        NSCollectionLayoutSpacing *flexible = [spacing flexibleSpacing:3];
        CHECK(fixed.isFixedSpacing && !fixed.isFlexibleSpacing && fixed.spacing == 8);
        CHECK(flexible.isFlexibleSpacing && !flexible.isFixedSpacing && flexible.spacing == 3);
        NSCollectionLayoutEdgeSpacing *edge = [edges spacingForLeading:fixed top:nil trailing:flexible bottom:nil];
        CHECK(edge.leading.spacing == 8 && edge.top == nil && edge.trailing.spacing == 3 && edge.bottom == nil);
        NSCollectionLayoutEdgeSpacing *copy = [edge copy];
        CHECK(copy.leading.spacing == 8 && copy.trailing.isFlexibleSpacing);
        NSCollectionLayoutSize *sizeCopy = [layoutSize copy];
        CHECK(sizeCopy.heightDimension.dimension == 44);

        CHECK(((NSCollectionLayoutDimension *)[dimension absoluteDimension:0]).dimension == 0);
        CHECK(((NSCollectionLayoutSpacing *)[spacing fixedSpacing:-4]).spacing == -4);

        UIFont *(*makeFont)(id, SEL, CGFloat) = (UIFont *(*)(id, SEL, CGFloat))objc_msgSend;
        UIFont *(*makeNamedFont)(id, SEL, NSString *, CGFloat) =
            (UIFont *(*)(id, SEL, NSString *, CGFloat))objc_msgSend;
        UIFont *sysFont = makeFont(fontClass, @selector(systemFontOfSize:), 17);
        UIFont *boldFont = makeFont(fontClass, @selector(boldSystemFontOfSize:), 28);
        CHECK(sysFont != nil && [sysFont isKindOfClass:fontClass] &&
              fabs(sysFont.pointSize - 17.0) < 0.001 && sysFont.fontName != nil);
        CHECK(boldFont != nil && [boldFont isKindOfClass:fontClass] &&
              fabs(boldFont.pointSize - 28.0) < 0.001 && boldFont.fontName != nil);
        UIFont *namedFont = makeNamedFont(fontClass, @selector(fontWithName:size:), @"Courier", 14);
        UIFont *nilNameFont = makeNamedFont(fontClass, @selector(fontWithName:size:), nil, 14);
        CHECK(namedFont != nil && [namedFont isKindOfClass:fontClass] &&
              fabs(namedFont.pointSize - 14.0) < 0.001 &&
              [namedFont.fontName length] > 0 &&
              ![namedFont.fontName isEqualToString:sysFont.fontName]);
        CHECK(nilNameFont == nil);
        CHECK(isfinite(sysFont.ascender) && isfinite(sysFont.descender));

        Class labelClass = NSClassFromString(@"UILabel");
        CHECK(labelClass != Nil);
        UILabel *label = [[labelClass alloc] initWithFrame:CGRectMake(0, 0, 200, 40)];
        label.text = @"Hi";
        label.font = boldFont;
        CGSize fitBold = [label sizeThatFits:CGSizeMake(200, 40)];
        CHECK(fitBold.width > 0 && fitBold.height > 0);
        label.font = namedFont;
        CGSize fitNamed = [label sizeThatFits:CGSizeMake(200, 40)];
        CHECK(fitNamed.width > 0 && fitNamed.height > 0);
        label.font = nil;
        CGSize fitNil = [label sizeThatFits:CGSizeMake(200, 40)];
        CHECK(fitNil.width > 0 && fitNil.height > 0);
        CHECK(fitBold.height > fitNil.height);
#if !__has_feature(objc_arc)
        [label release];
        [copy release];
        [sizeCopy release];
#endif

        puts("PASS: UIKit layout value factories, types, ownership, copies and UIFont");
    }
    return 0;
}
