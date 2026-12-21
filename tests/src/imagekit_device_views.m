// CFLAGS: -framework AppKit -framework ImageKit -fno-objc-arc
#import <ImageKit/ImageKit.h>
#import <Foundation/NSKeyedArchiver.h>
#include <stdio.h>
#include <objc/message.h>
#include <objc/runtime.h>

static BOOL delegateReleased;

@interface TestDelegate : NSObject
@end
@implementation TestDelegate
- (void)dealloc
{
    delegateReleased = YES;
    [super dealloc];
}
@end

static int checkView(Class cls)
{
    if (![cls isSubclassOfClass:[NSView class]]) {
        fprintf(stderr, "FAIL %s must inherit NSView\n", class_getName(cls));
        return 1;
    }
    id view = [[cls alloc] initWithFrame:NSMakeRect(1, 2, 30, 40)];
    delegateReleased = NO;
    TestDelegate *delegate = [[TestDelegate alloc] init];
    [view setDelegate:delegate];
    BOOL ok = [view delegate] == delegate && NSEqualRects([view frame], NSMakeRect(1, 2, 30, 40));
    [delegate release];
    ok = ok && delegateReleased;
    [view setDelegate:nil];
    ok = ok && [view delegate] == nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:view];
    id decoded = [NSKeyedUnarchiver unarchiveObjectWithData:data];
    ok = ok && [decoded isKindOfClass:cls] && NSEqualRects([decoded frame], [view frame]);
    [view release];
    printf("%s %s frame, delegate ownership and archive\n", ok ? "PASS" : "FAIL", class_getName(cls));
    return !ok;
}

static int checkScannerCommonInit(void)
{
    Class cls = [IKScannerDeviceView class];
    Method method = class_getInstanceMethod(cls, @selector(commonInit));
    if (method == NULL) {
        fprintf(stderr, "FAIL -[IKScannerDeviceView commonInit] missing\n");
        return 1;
    }
    const char *encoding = method_getTypeEncoding(method);
    if (encoding == NULL || encoding[0] != 'v') {
        fprintf(stderr, "FAIL unexpected commonInit type encoding: %s\n",
                encoding ? encoding : "(null)");
        return 1;
    }
    IKScannerDeviceView *view = [[IKScannerDeviceView alloc] initWithFrame:NSMakeRect(0, 0, 120, 80)];
    if (view == nil) {
        fprintf(stderr, "FAIL -[IKScannerDeviceView initWithFrame:] returned nil\n");
        return 1;
    }
    @try {
        ((void (*)(id, SEL))objc_msgSend)(view, @selector(commonInit));
    } @catch (NSException *exception) {
        fprintf(stderr, "FAIL -[IKScannerDeviceView commonInit] raised %s: %s\n",
                [[exception name] UTF8String], [[exception reason] UTF8String]);
        [view release];
        return 1;
    }
    [view release];
    printf("PASS IKScannerDeviceView -commonInit present (encoding=%s)\n", encoding);
    return 0;
}

int main(void)
{
    @autoreleasepool {
        return checkView([IKCameraDeviceView class]) |
               checkView([IKScannerDeviceView class]) |
               checkView([IKDeviceBrowserView class]) |
               checkScannerCommonInit();
    }
}
