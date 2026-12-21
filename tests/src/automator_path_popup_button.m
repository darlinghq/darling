// CFLAGS: -framework AppKit -framework Automator -fno-objc-arc
#import <Automator/AMPathPopUpButton.h>
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>

static int checkPathPopUpButton(void)
{
    Class cls = [AMPathPopUpButton class];
    if (![cls isSubclassOfClass:[NSPopUpButton class]] || ![cls isSubclassOfClass:[NSView class]]) {
        fprintf(stderr, "FAIL: AMPathPopUpButton superclass is %s, expected NSPopUpButton\n",
                class_getName(class_getSuperclass(cls)));
        return 1;
    }

    Method encodeMethod = class_getInstanceMethod(cls, @selector(encodeWithCoder:));
    Method decodeMethod = class_getInstanceMethod(cls, @selector(initWithCoder:));
    if (encodeMethod == NULL || decodeMethod == NULL) {
        fprintf(stderr, "FAIL: missing coding methods encodeWithCoder=%p initWithCoder=%p\n",
                (void *)encodeMethod, (void *)decodeMethod);
        return 1;
    }

    const char *encodeType = method_getTypeEncoding(encodeMethod);
    if (encodeType == NULL || encodeType[0] != 'v') {
        fprintf(stderr, "FAIL: unexpected encodeWithCoder: type encoding %s\n",
                encodeType ? encodeType : "(null)");
        return 1;
    }

    NSRect frame = NSMakeRect(4, 8, 160, 26);
    AMPathPopUpButton *button = [[AMPathPopUpButton alloc] initWithFrame:frame];
    if (button == nil || ![button isKindOfClass:[NSPopUpButton class]] ||
        !NSEqualRects([button frame], frame)) {
        fprintf(stderr, "FAIL: initWithFrame: returned %p\n", (void *)button);
        [button release];
        return 1;
    }

    [button addItemWithTitle:@"Applications"];
    if ([button numberOfItems] != 1 || ![[button titleOfSelectedItem] isEqualToString:@"Applications"]) {
        fprintf(stderr, "FAIL: unexpected item count=%ld selected='%s'\n",
                (long)[button numberOfItems],
                [button titleOfSelectedItem] ? [[button titleOfSelectedItem] UTF8String] : "(nil)");
        [button release];
        return 1;
    }

    NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:button];
    [button release];
    if (archive == nil) {
        fprintf(stderr, "FAIL: NSKeyedArchiver returned nil for AMPathPopUpButton\n");
        return 1;
    }

    id decoded = [NSKeyedUnarchiver unarchiveObjectWithData:archive];
    if (![decoded isKindOfClass:cls] || !NSEqualRects([decoded frame], frame)) {
        fprintf(stderr, "FAIL: decoded object=%p class=%s\n",
                (void *)decoded, decoded ? class_getName([decoded class]) : "(nil)");
        return 1;
    }

    printf("PASS: AMPathPopUpButton inherits NSPopUpButton, supports encodeWithCoder:/initWithCoder:\n");
    return 0;
}

int main(void)
{
    @autoreleasepool {
        return checkPathPopUpButton();
    }
}
