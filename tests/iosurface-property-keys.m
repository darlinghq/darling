// Regression test for Objective-C IOSurfacePropertyKey* string constants and
// -[IOSurface initWithProperties:] single-plane and multi-plane property lookup.
// Compile as a Darwin Objective-C executable linked against Foundation,
// CoreFoundation, and IOSurface, then run inside Darling.
#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <IOSurface/IOSurfaceObjC.h>
#include <stdint.h>
#include <stdio.h>

#define CHECK(expr) do { \
	if (!(expr)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); \
		return 1; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		struct {
			const char *name;
			IOSurfacePropertyKey objcKey;
			CFStringRef cfKey;
		} keyPairs[] = {
			{ "AllocSize", IOSurfacePropertyKeyAllocSize, kIOSurfaceAllocSize },
			{ "Width", IOSurfacePropertyKeyWidth, kIOSurfaceWidth },
			{ "Height", IOSurfacePropertyKeyHeight, kIOSurfaceHeight },
			{ "BytesPerRow", IOSurfacePropertyKeyBytesPerRow, kIOSurfaceBytesPerRow },
			{ "BytesPerElement", IOSurfacePropertyKeyBytesPerElement, kIOSurfaceBytesPerElement },
			{ "ElementWidth", IOSurfacePropertyKeyElementWidth, kIOSurfaceElementWidth },
			{ "ElementHeight", IOSurfacePropertyKeyElementHeight, kIOSurfaceElementHeight },
			{ "Offset", IOSurfacePropertyKeyOffset, kIOSurfaceOffset },
			{ "PlaneInfo", IOSurfacePropertyKeyPlaneInfo, kIOSurfacePlaneInfo },
			{ "PlaneWidth", IOSurfacePropertyKeyPlaneWidth, kIOSurfacePlaneWidth },
			{ "PlaneHeight", IOSurfacePropertyKeyPlaneHeight, kIOSurfacePlaneHeight },
			{ "PlaneBytesPerRow", IOSurfacePropertyKeyPlaneBytesPerRow, kIOSurfacePlaneBytesPerRow },
			{ "PlaneOffset", IOSurfacePropertyKeyPlaneOffset, kIOSurfacePlaneOffset },
			{ "PlaneSize", IOSurfacePropertyKeyPlaneSize, kIOSurfacePlaneSize },
			{ "PlaneBase", IOSurfacePropertyKeyPlaneBase, kIOSurfacePlaneBase },
			{ "PlaneBytesPerElement", IOSurfacePropertyKeyPlaneBytesPerElement, kIOSurfacePlaneBytesPerElement },
			{ "PlaneElementWidth", IOSurfacePropertyKeyPlaneElementWidth, kIOSurfacePlaneElementWidth },
			{ "PlaneElementHeight", IOSurfacePropertyKeyPlaneElementHeight, kIOSurfacePlaneElementHeight },
			{ "CacheMode", IOSurfacePropertyKeyCacheMode, kIOSurfaceCacheMode },
			{ "PixelFormat", IOSurfacePropertyKeyPixelFormat, kIOSurfacePixelFormat },
			{ "PixelSizeCastingAllowed", IOSurfacePropertyKeyPixelSizeCastingAllowed, kIOSurfacePixelSizeCastingAllowed },
			{ "AllocSizeKey (deprecated)", IOSurfacePropertyAllocSizeKey, kIOSurfaceAllocSize },
		};

		int failures = 0;
		size_t count = sizeof(keyPairs) / sizeof(keyPairs[0]);
		for (size_t i = 0; i < count; i++) {
			IOSurfacePropertyKey objcKey = keyPairs[i].objcKey;
			NSString *cfKey = (NSString *)keyPairs[i].cfKey;
			if (!objcKey || !cfKey || ![objcKey isKindOfClass:[NSString class]]) {
				fprintf(stderr, "FAIL: %s is nil or not an NSString\n", keyPairs[i].name);
				failures++;
				continue;
			}
			if (![objcKey isEqualToString:cfKey]) {
				fprintf(stderr, "FAIL: IOSurfacePropertyKey%s = '%s', expected '%s'\n",
					keyPairs[i].name, [objcKey UTF8String], [cfKey UTF8String]);
				failures++;
				continue;
			}
			NSDictionary *byObjC = @{ objcKey: @(i + 1) };
			NSDictionary *byCF = @{ cfKey: @(i + 1) };
			if (![byObjC[cfKey] isEqualToNumber:@(i + 1)] || ![byCF[objcKey] isEqualToNumber:@(i + 1)]) {
				fprintf(stderr, "FAIL: %s dictionary lookup mismatch\n", keyPairs[i].name);
				failures++;
			}
		}

		if (failures != 0) {
			fprintf(stderr, "FAIL: %d/%zu IOSurfacePropertyKey constants failed\n", failures, count);
			return 1;
		}

		// Single-plane surface via ObjC IOSurfacePropertyKey* keys.
		const OSType bgraFormat = 0x42475241; // 'BGRA'
		NSDictionary *singleProps = @{
			IOSurfacePropertyKeyWidth: @64,
			IOSurfacePropertyKeyHeight: @32,
			IOSurfacePropertyKeyBytesPerElement: @2,
			IOSurfacePropertyKeyBytesPerRow: @256,
			IOSurfacePropertyKeyElementWidth: @1,
			IOSurfacePropertyKeyElementHeight: @1,
			IOSurfacePropertyKeyOffset: @4096,
			IOSurfacePropertyKeyAllocSize: @65536,
			IOSurfacePropertyKeyPixelFormat: @(bgraFormat),
			IOSurfacePropertyKeyPixelSizeCastingAllowed: @NO,
		};
		IOSurface *single = [[IOSurface alloc] initWithProperties:singleProps];
		CHECK(single != nil);
		CHECK(single.planeCount == 0);
		CHECK(single.width == 64);
		CHECK(single.height == 32);
		CHECK(single.bytesPerElement == 2);
		CHECK(single.bytesPerRow == 256);
		CHECK(single.elementWidth == 1);
		CHECK(single.elementHeight == 1);
		CHECK(single.pixelFormat == bgraFormat);
		CHECK(single.allowsPixelSizeCasting == NO);
		CHECK(single.allocationSize == 65536);
		CHECK(single.baseAddress != NULL);
		[single release];

		// Verify IOSurfacePropertyKeyOffset expands allocation size when AllocSize is omitted.
		IOSurface *singleOffset = [[IOSurface alloc] initWithProperties:@{
			IOSurfacePropertyKeyWidth: @64,
			IOSurfacePropertyKeyHeight: @32,
			IOSurfacePropertyKeyBytesPerElement: @2,
			IOSurfacePropertyKeyBytesPerRow: @256,
			IOSurfacePropertyKeyOffset: @32768,
		}];
		CHECK(singleOffset != nil);
		CHECK(singleOffset.allocationSize >= 32768 + 32 * 256);
		[singleOffset release];

		// Multi-plane surface via ObjC IOSurfacePropertyKeyPlaneInfo and per-plane keys.
		const OSType nv12Format = 0x34323076; // '420v'
		NSDictionary *planarProps = @{
			IOSurfacePropertyKeyWidth: @32,
			IOSurfacePropertyKeyHeight: @24,
			IOSurfacePropertyKeyPixelFormat: @(nv12Format),
			IOSurfacePropertyKeyPlaneInfo: @[
				@{
					IOSurfacePropertyKeyPlaneWidth: @32,
					IOSurfacePropertyKeyPlaneHeight: @24,
					IOSurfacePropertyKeyPlaneBytesPerElement: @1,
					IOSurfacePropertyKeyPlaneBytesPerRow: @64,
					IOSurfacePropertyKeyPlaneElementWidth: @1,
					IOSurfacePropertyKeyPlaneElementHeight: @1,
					IOSurfacePropertyKeyPlaneSize: @32768,
				},
				@{
					IOSurfacePropertyKeyPlaneWidth: @16,
					IOSurfacePropertyKeyPlaneHeight: @12,
					IOSurfacePropertyKeyPlaneBytesPerElement: @2,
					IOSurfacePropertyKeyPlaneBytesPerRow: @64,
					IOSurfacePropertyKeyPlaneElementWidth: @1,
					IOSurfacePropertyKeyPlaneElementHeight: @1,
					IOSurfacePropertyKeyPlaneOffset: @49152,
					IOSurfacePropertyKeyPlaneSize: @32768,
				},
			],
		};
		IOSurface *planar = [[IOSurface alloc] initWithProperties:planarProps];
		CHECK(planar != nil);
		CHECK(planar.planeCount == 2);
		CHECK(planar.pixelFormat == nv12Format);
		CHECK([planar widthOfPlaneAtIndex:0] == 32);
		CHECK([planar heightOfPlaneAtIndex:0] == 24);
		CHECK([planar bytesPerElementOfPlaneAtIndex:0] == 1);
		CHECK([planar bytesPerRowOfPlaneAtIndex:0] == 64);
		CHECK([planar elementWidthOfPlaneAtIndex:0] == 1);
		CHECK([planar elementHeightOfPlaneAtIndex:0] == 1);
		CHECK([planar widthOfPlaneAtIndex:1] == 16);
		CHECK([planar heightOfPlaneAtIndex:1] == 12);
		CHECK([planar bytesPerElementOfPlaneAtIndex:1] == 2);
		CHECK([planar bytesPerRowOfPlaneAtIndex:1] == 64);
		CHECK([planar elementWidthOfPlaneAtIndex:1] == 1);
		CHECK([planar elementHeightOfPlaneAtIndex:1] == 1);
		CHECK((uintptr_t)[planar baseAddressOfPlaneAtIndex:1] - (uintptr_t)[planar baseAddressOfPlaneAtIndex:0] == 49152);
		CHECK(planar.allocationSize == 81920);
		[planar release];

		// Verify PlaneSize on plane 0 advances the default offset of plane 1.
		IOSurface *planarAutoOffset = [[IOSurface alloc] initWithProperties:@{
			IOSurfacePropertyKeyWidth: @32,
			IOSurfacePropertyKeyHeight: @24,
			IOSurfacePropertyKeyPixelFormat: @(nv12Format),
			IOSurfacePropertyKeyPlaneInfo: @[
				@{
					IOSurfacePropertyKeyPlaneWidth: @32,
					IOSurfacePropertyKeyPlaneHeight: @24,
					IOSurfacePropertyKeyPlaneBytesPerElement: @1,
					IOSurfacePropertyKeyPlaneBytesPerRow: @64,
					IOSurfacePropertyKeyPlaneSize: @32768,
				},
				@{
					IOSurfacePropertyKeyPlaneWidth: @16,
					IOSurfacePropertyKeyPlaneHeight: @12,
					IOSurfacePropertyKeyPlaneBytesPerElement: @2,
					IOSurfacePropertyKeyPlaneBytesPerRow: @64,
				},
			],
		}];
		CHECK(planarAutoOffset != nil);
		CHECK((uintptr_t)[planarAutoOffset baseAddressOfPlaneAtIndex:1] - (uintptr_t)[planarAutoOffset baseAddressOfPlaneAtIndex:0] == 32768);
		[planarAutoOffset release];

		// Negative control: invalid zero width must return nil.
		IOSurface *invalid = [[IOSurface alloc] initWithProperties:@{
			IOSurfacePropertyKeyWidth: @0,
			IOSurfacePropertyKeyHeight: @16,
			IOSurfacePropertyKeyBytesPerElement: @4,
		}];
		CHECK(invalid == nil);

		printf("PASS: %zu IOSurfacePropertyKey constants and IOSurface initWithProperties verified\n", count);
		return 0;
	}
}
