// Screen, device, feedback generator, collation and PDF renderer of UIKit,
// from the documented contracts and values observed on macOS 27.3 under Mac
// Catalyst.  Needs a display.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Named : NSObject
@property (nonatomic, copy) NSString *name;
@end
@implementation Named
@end

static Named *named(NSString *name)
{
	Named *n = [[Named alloc] init];
	n.name = name;
	return n;
}

int main(void)
{
	@autoreleasepool {
		UIScreen *screen = [UIScreen mainScreen];
		CHECK(screen.currentMode != nil && screen.availableModes.count >= 1);
		CHECK(CGSizeEqualToSize(screen.currentMode.size, screen.nativeBounds.size));
		CHECK(screen.currentMode.pixelAspectRatio == 1);
		CHECK(screen.brightness == -1 && !screen.captured && screen.mirroredScreen == nil);
		CHECK(CGRectEqualToRect(screen.coordinateSpace.bounds, screen.bounds));
		CHECK(screen.coordinateSpace == screen.coordinateSpace);

		UIDevice *device = [UIDevice currentDevice];
		NSUUID *vendor = device.identifierForVendor;
		CHECK(vendor != nil && [vendor isEqual:device.identifierForVendor]);
		CHECK(device.batteryState == UIDeviceBatteryStateUnknown && device.batteryLevel == -1);
		device.proximityMonitoringEnabled = YES;
		CHECK(!device.proximityMonitoringEnabled && !device.proximityState);
		device.batteryMonitoringEnabled = YES;
		CHECK(device.batteryMonitoringEnabled);
		CHECK(device.batteryLevel >= -1 && device.batteryLevel <= 1);

		UIImpactFeedbackGenerator *impact = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleMedium];
		[impact prepare];
		[impact impactOccurred];
		[[[UINotificationFeedbackGenerator alloc] init] notificationOccurred:UINotificationFeedbackTypeError];
		[[[UISelectionFeedbackGenerator alloc] init] selectionChanged];

		UILocalizedIndexedCollation *collation = [UILocalizedIndexedCollation currentCollation];
		CHECK(collation.sectionTitles.count == 27 && [collation.sectionTitles[26] isEqual:@"#"]);
		CHECK([collation sectionForObject:named(@"apple") collationStringSelector:@selector(name)] == 0);
		CHECK([collation sectionForObject:named(@"Zed") collationStringSelector:@selector(name)] == 25);
		CHECK([collation sectionForObject:named(@"\u00e9clair") collationStringSelector:@selector(name)] == 4);
		CHECK([collation sectionForObject:named(@"9lives") collationStringSelector:@selector(name)] == 26);
		CHECK([collation sectionForObject:named(@"  b") collationStringSelector:@selector(name)] == 26);
		NSArray *sorted = [collation sortedArrayFromArray:@[named(@"b"), named(@"A"), named(@"10"), named(@"9"), named(@"a")]
		                          collationStringSelector:@selector(name)];
		CHECK([[[sorted valueForKey:@"name"] componentsJoinedByString:@"|"] isEqual:@"9|10|a|A|b"]);

		UIGraphicsPDFRenderer *pdf = [[UIGraphicsPDFRenderer alloc] initWithBounds:CGRectMake(0, 0, 100, 100)];
		NSData *data = [pdf PDFDataWithActions:^(UIGraphicsPDFRendererContext *context) {
			[context beginPage];
			[context fillRect:CGRectMake(10, 10, 20, 20)];
			[context beginPage];
		}];
		CHECK(data.length > 4 && memcmp(data.bytes, "%PDF", 4) == 0);
		puts("PASS UIKit app services: device and screen");
	}
	return 0;
}
