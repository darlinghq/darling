// CFLAGS: -fobjc-arc -Isrc/frameworks/UIKit/include -F/System/iOSSupport/System/Library/Frameworks -framework Foundation -framework UIKit
// Copyright (C) 2026 Lubos Dolezel
/* +[UIImage systemImageNamed:] gives a symbol image with a picture for each of these names, and nil for a name that
 * is not a symbol. The pictures are those of AppKit, whose tests check their shapes. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

/* The number of pixels with alpha above 100 when image is drawn into 32 x 32 pixels. */
static int ink(UIImage *image)
{
	static unsigned char pixels[32 * 32 * 4];
	memset(pixels, 0, sizeof(pixels));
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, 32, 32, 8, 32 * 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CGContextDrawImage(context, CGRectMake(0, 0, 32, 32), [image CGImage]);
	CGContextRelease(context);
	int count = 0;
	for (int i = 0; i < 32 * 32; i++)
		count += pixels[i * 4 + 3] > 100;
	return count;
}

static void check(void)
{
	NSArray<NSString *> *names = @[
	@"alarm", @"arrow.down", @"arrow.left", @"arrow.right", @"arrow.up", @"arrowshape.down",
	@"arrowshape.down.circle", @"arrowshape.down.circle.fill", @"arrowshape.down.fill", @"arrowshape.up",
	@"arrowshape.up.circle", @"arrowshape.up.circle.fill", @"arrowshape.up.fill", @"at", @"at.circle",
	@"at.circle.fill", @"backward.fill", @"bag", @"battery.0", @"battery.100", @"bell", @"bell.circle",
	@"bell.circle.fill", @"bell.fill", @"bell.slash", @"bell.slash.fill", @"bolt.fill", @"camera.fill", @"cart",
	@"cart.fill", @"checkmark.circle.fill", @"checkmark.square.fill", @"cloud", @"cloud.fill", @"desktopcomputer",
	@"display", @"envelope.fill", @"exclamationmark.circle", @"face.smiling", @"flag.fill", @"flame",
	@"flame.fill", @"forward.fill", @"gamecontroller", @"gear.badge", @"gift", @"gift.fill", @"hand.raised",
	@"hand.raised.circle", @"hand.raised.circle.fill", @"hand.raised.fill", @"hand.thumbsdown",
	@"hand.thumbsdown.fill", @"hand.thumbsup", @"hand.thumbsup.fill", @"heart", @"heart.circle",
	@"heart.circle.fill", @"house.fill", @"ipad", @"iphone", @"keyboard", @"leaf", @"lightbulb", @"location.fill",
	@"map", @"map.fill", @"mappin", @"mic", @"mic.circle", @"mic.circle.fill", @"mic.fill", @"mic.slash",
	@"mic.slash.fill", @"microphone", @"microphone.circle", @"microphone.circle.fill", @"microphone.fill",
	@"microphone.slash", @"microphone.slash.fill", @"minus.circle.fill", @"moon", @"moon.fill", @"paperplane",
	@"paperplane.fill", @"person", @"person.2", @"person.2.fill", @"person.3", @"person.3.fill",
	@"person.badge.plus", @"person.circle", @"person.circle.fill", @"person.fill", @"phone", @"phone.circle",
	@"phone.circle.fill", @"phone.down", @"phone.down.circle", @"phone.down.circle.fill", @"phone.down.fill",
	@"phone.fill", @"photo.fill", @"photo.stack", @"photo.stack.fill", @"pin.fill", @"pin.slash",
	@"plus.circle.fill", @"power", @"qrcode", @"questionmark", @"repeat", @"repeat.1", @"scissors",
	@"speaker.slash", @"speaker.slash.fill", @"speaker.wave.1", @"speaker.wave.1.fill", @"speaker.wave.2",
	@"speaker.wave.2.circle", @"speaker.wave.2.circle.fill", @"speaker.wave.2.fill", @"speaker.wave.3",
	@"speaker.wave.3.fill", @"sun.max", @"sun.max.fill", @"trash.slash", @"tv", @"video", @"video.circle",
	@"video.circle.fill", @"video.fill", @"video.slash", @"video.slash.fill", @"wifi", @"wifi.slash"
	];
	for (NSString *name in names) {
		UIImage *image = [UIImage systemImageNamed:name];
		int count = image != nil ? ink(image) : 0;
		/* Neither empty nor a filled square. */
		if (!image.isSymbolImage || count < 20 || count > 900) {
			printf("FAIL %s: %d inked pixels\n", name.UTF8String, count);
			failures++;
		}
	}
	if ([UIImage systemImageNamed:@"no.such.symbol"] != nil || [UIImage systemImageNamed:@""] != nil) {
		printf("FAIL an unknown name gives an image\n");
		failures++;
	}
	printf("%d names, %d failures\n", (int)names.count, failures);
}

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation AppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	check();
	fflush(stdout);
	exit(failures != 0);
}
@end

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"AppDelegate");
	}
}
